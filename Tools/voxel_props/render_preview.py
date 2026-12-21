"""Render previews of the props and pedestrians (category prop/ped) in Content/TotalledData/Voxels.

blender -b --python-exit-code 1 --python render_preview.py [-- name1 name2 ...]
Writes previews/<name>.png (640x480), contact_sheet.png, lineup_light.png, lineup_heavy.png.
"""
import json
import math
import os
import sys

import bpy
import numpy as np
from mathutils import Vector

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.dont_write_bytecode = True
from voxlib import read_vox, OUT_DIR  # noqa: E402

PREV = os.path.join(HERE, "previews")
os.makedirs(PREV, exist_ok=True)

EMISSIVE = {"light_head": 4.0, "light_tail": 3.0, "light_amber": 3.0, "light_sign": 3.5}
PREVIEW_TINT = {}


def load_model(name):
    with open(os.path.join(OUT_DIR, name + ".json")) as f:
        meta = json.load(f)
    arr, rgba = read_vox(os.path.join(OUT_DIR, name + ".vox"))
    return meta, arr, rgba


def model_colours(meta, rgba, name):
    cols = rgba[:, :3].astype(np.float32) / 255.0
    inst = meta.get("default_tint") or PREVIEW_TINT.get(name, (200, 200, 200))
    inst = np.array(inst, np.float32) / 255.0
    table = np.zeros((256, 3), np.float32)
    emis = np.zeros(256, np.float32)
    for i in range(1, 256):
        c = cols[i - 1]
        s = str(i)
        kind = meta["materials"].get(s)
        if s in meta.get("tint", {}):
            c = inst * meta["tint"][s]
        table[i] = c
        if kind in EMISSIVE:
            emis[i] = EMISSIVE[kind]
    return table, emis


def faces_for(arr, offset, table, emis):
    """Exposed faces of arr placed at float offset. Returns verts(N*4,3), colours(N,3), emis(N)."""
    f = arr != 0
    p = np.pad(f, 1, constant_values=False)
    verts, cols, ems = [], [], []
    base = np.array([[0, 0], [1, 0], [1, 1], [0, 1]], np.float32)
    for axis in range(3):
        b, c = (axis + 1) % 3, (axis + 2) % 3
        for sign in (1, -1):
            sh = [slice(1, -1)] * 3
            sh[axis] = slice(2, None) if sign == 1 else slice(0, -2)
            nb = p[tuple(sh)]
            idx = np.argwhere(f & ~nb)
            if not len(idx):
                continue
            v = np.zeros((len(idx), 4, 3), np.float32)
            v += idx[:, None, :].astype(np.float32)
            v[:, :, axis] += 1.0 if sign == 1 else 0.0
            order = [0, 1, 2, 3] if sign == 1 else [0, 3, 2, 1]
            for k, o in enumerate(order):
                v[:, k, b] += base[o, 0]
                v[:, k, c] += base[o, 1]
            verts.append(v.reshape(-1, 3) + np.array(offset, np.float32))
            ci = arr[idx[:, 0], idx[:, 1], idx[:, 2]]
            cols.append(table[ci])
            ems.append(emis[ci])
    return np.concatenate(verts), np.concatenate(cols), np.concatenate(ems)


def prop_faces(name, cache, shift=(0, 0, 0)):
    meta, arr, rgba = cache[name]
    table, emis = model_colours(meta, rgba, name)
    v, c, e = faces_for(arr, shift, table, emis)
    return v, c, e, meta


def make_object(name, verts, cols, ems, shift=(0, 0, 0), mats=None):
    nq = len(verts) // 4
    mesh = bpy.data.meshes.new(name)
    mesh.vertices.add(len(verts))
    mesh.vertices.foreach_set("co", (verts + np.array(shift, np.float32)).ravel())
    mesh.loops.add(nq * 4)
    mesh.loops.foreach_set("vertex_index", np.arange(nq * 4, dtype=np.int32))
    mesh.polygons.add(nq)
    mesh.polygons.foreach_set("loop_start", np.arange(nq, dtype=np.int32) * 4)
    mesh.polygons.foreach_set("loop_total", np.full(nq, 4, np.int32))
    mesh.polygons.foreach_set("use_smooth", np.zeros(nq, bool))
    mesh.polygons.foreach_set("material_index", (ems > 0).astype(np.int32))
    mesh.update()
    mesh.validate()
    attr = mesh.color_attributes.new("col", "FLOAT_COLOR", "CORNER")
    rgba = np.ones((nq * 4, 4), np.float32)
    rgba[:, :3] = np.repeat(cols, 4, axis=0)
    emi = np.repeat(ems, 4)
    rgba[:, :3] = np.clip(rgba[:, :3] * np.where(emi > 0, emi / 2.5, 1.0)[:, None], 0, 8)
    attr.data.foreach_set("color", rgba.ravel())
    obj = bpy.data.objects.new(name, mesh)
    bpy.context.scene.collection.objects.link(obj)
    for m in mats:
        mesh.materials.append(m)
    return obj


def make_materials():
    mats = []
    m = bpy.data.materials.new("matte")
    m.use_nodes = True
    nt = m.node_tree
    nt.nodes.clear()
    out = nt.nodes.new("ShaderNodeOutputMaterial")
    bsdf = nt.nodes.new("ShaderNodeBsdfPrincipled")
    att = nt.nodes.new("ShaderNodeAttribute")
    att.attribute_name = "col"
    nt.links.new(att.outputs["Color"], bsdf.inputs["Base Color"])
    bsdf.inputs["Roughness"].default_value = 0.85
    for k in ("Specular IOR Level",):
        if k in bsdf.inputs:
            bsdf.inputs[k].default_value = 0.15
    nt.links.new(bsdf.outputs["BSDF"], out.inputs["Surface"])
    mats.append(m)
    e = bpy.data.materials.new("glow")
    e.use_nodes = True
    nt = e.node_tree
    nt.nodes.clear()
    out = nt.nodes.new("ShaderNodeOutputMaterial")
    em = nt.nodes.new("ShaderNodeEmission")
    att = nt.nodes.new("ShaderNodeAttribute")
    att.attribute_name = "col"
    nt.links.new(att.outputs["Color"], em.inputs["Color"])
    em.inputs["Strength"].default_value = 1.6
    nt.links.new(em.outputs["Emission"], out.inputs["Surface"])
    mats.append(e)
    g = bpy.data.materials.new("ground")
    g.use_nodes = True
    g.node_tree.nodes["Principled BSDF"].inputs["Base Color"].default_value = (0.30, 0.30, 0.32, 1)
    g.node_tree.nodes["Principled BSDF"].inputs["Roughness"].default_value = 1.0
    mats.append(g)
    return mats


def setup_scene(w, h):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    sc = bpy.context.scene
    engine = None
    for eng in ("BLENDER_EEVEE", "BLENDER_EEVEE_NEXT", "CYCLES"):
        try:
            sc.render.engine = eng
            engine = eng
            break
        except TypeError:
            continue
    sc.render.resolution_x, sc.render.resolution_y = w, h
    sc.render.resolution_percentage = 100
    sc.render.image_settings.file_format = "PNG"
    try:
        sc.view_settings.view_transform = "Standard"
    except TypeError:
        pass
    if engine == "CYCLES":
        sc.cycles.samples = 48
        sc.cycles.device = "CPU"
    else:
        try:
            sc.eevee.taa_render_samples = 32
        except Exception:
            pass
    world = bpy.data.worlds.new("w")
    world.use_nodes = True
    bg = world.node_tree.nodes["Background"]
    bg.inputs["Color"].default_value = (0.62, 0.68, 0.78, 1)
    bg.inputs["Strength"].default_value = 0.55
    sc.world = world
    sun = bpy.data.lights.new("sun", "SUN")
    sun.energy = 2.6
    sun.angle = math.radians(6)
    so = bpy.data.objects.new("sun", sun)
    sc.collection.objects.link(so)
    p = Vector((math.cos(math.radians(55)) * math.cos(math.radians(-60)),
                math.cos(math.radians(55)) * math.sin(math.radians(-60)), math.sin(math.radians(55))))
    so.rotation_euler = (-p).to_track_quat("-Z", "Y").to_euler()
    cam = bpy.data.cameras.new("cam")
    cam.type = "ORTHO"
    co = bpy.data.objects.new("cam", cam)
    sc.collection.objects.link(co)
    sc.camera = co
    return sc, co, cam, engine


def aim_camera(co, cam, corners, w, h, az=38.0, el=27.0, margin=1.12):
    a, e = math.radians(az), math.radians(el)
    d = Vector((math.cos(e) * math.cos(a), math.cos(e) * math.sin(a), math.sin(e)))
    centre = Vector(np.mean(corners, axis=0))
    co.location = centre + d * 600
    co.rotation_euler = (-d).to_track_quat("-Z", "Y").to_euler()
    bpy.context.view_layer.update()
    inv = co.matrix_world.inverted()
    pts = [inv @ Vector(c) for c in corners]
    xs = [p.x for p in pts]
    ys = [p.y for p in pts]
    sx, sy = max(xs) - min(xs), max(ys) - min(ys)
    cam.ortho_scale = max(sx * margin, sy * margin * w / h)
    # recentre on the projected bbox
    shift = Vector(((max(xs) + min(xs)) / 2, (max(ys) + min(ys)) / 2, 0))
    co.location = co.matrix_world @ shift
    cam.clip_start, cam.clip_end = 1, 2000


def corners_of(vmin, vmax):
    return [(x, y, z) for x in (vmin[0], vmax[0]) for y in (vmin[1], vmax[1]) for z in (vmin[2], vmax[2])]


def add_ground(mats, centre, ext, z):
    verts = np.array([[centre[0] - ext, centre[1] - ext, z], [centre[0] + ext, centre[1] - ext, z],
                      [centre[0] + ext, centre[1] + ext, z], [centre[0] - ext, centre[1] + ext, z]], np.float32)
    mesh = bpy.data.meshes.new("ground")
    mesh.from_pydata(verts.tolist(), [], [[0, 1, 2, 3]])
    mesh.materials.append(mats[2])
    o = bpy.data.objects.new("ground", mesh)
    bpy.context.scene.collection.objects.link(o)
    return o


def render_to(path):
    bpy.context.scene.render.filepath = path
    bpy.ops.render.render(write_still=True)


def render_one(name, cache):
    sc, co, cam, engine = setup_scene(480, 400)
    mats = make_materials()
    verts, cols, ems, meta = prop_faces(name, cache)
    obj = make_object(name, verts, cols, ems, mats=mats)
    gz = meta["ground_z_vox"]
    vmin, vmax = verts.min(0), verts.max(0)
    add_ground(mats, (verts[:, 0].mean(), verts[:, 1].mean()), 400, gz)
    pts = corners_of(vmin, vmax)
    aim_camera(co, cam, pts, 480, 400)
    render_to(os.path.join(PREV, name + ".png"))
    return engine


def render_lineup(names, cache, out, w=2400, h=700, gap=4, az=22, el=22):
    sc, co, cam, engine = setup_scene(w, h)
    mats = make_materials()
    y = 0.0
    allv = []
    for n in names:
        verts, cols, ems, meta = prop_faces(n, cache)
        width = verts[:, 1].max() - verts[:, 1].min()
        shift = (0, y - verts[:, 1].min(), 0)
        make_object(n, verts, cols, ems, shift=shift, mats=mats)
        allv.append(verts + np.array(shift, np.float32))
        y += width + gap
    allv = np.concatenate(allv)
    add_ground(mats, (allv[:, 0].mean(), allv[:, 1].mean()), 800, -0.0)
    aim_camera(co, cam, corners_of(allv.min(0), allv.max(0)), w, h, az=az, el=el, margin=1.04)
    render_to(out)


def contact_sheet(names, out, cols=4):
    tiles = []
    for n in names:
        im = bpy.data.images.load(os.path.join(PREV, n + ".png"))
        wd, ht = im.size
        tiles.append(np.array(im.pixels[:], np.float32).reshape(ht, wd, 4))
        bpy.data.images.remove(im)
    ht, wd = tiles[0].shape[:2]
    rows = (len(tiles) + cols - 1) // cols
    sheet = np.full((rows * ht, cols * wd, 4), 0.2, np.float32)
    sheet[..., 3] = 1
    for i, t in enumerate(tiles):
        r, c = divmod(i, cols)
        r = rows - 1 - r
        sheet[r * ht:(r + 1) * ht, c * wd:(c + 1) * wd] = t
    im = bpy.data.images.new("sheet" + out, cols * wd, rows * ht, alpha=True)
    im.pixels.foreach_set(sheet.ravel())
    im.filepath_raw = out
    im.file_format = "PNG"
    im.save()


def main():
    only = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    cache = {}
    for fn in sorted(os.listdir(OUT_DIR)):
        if fn.endswith(".json"):
            meta, arr, rgba = load_model(fn[:-5])
            if meta.get("category") in ("prop", "ped"):
                cache[fn[:-5]] = (meta, arr, rgba)
    props = [n for n in cache if cache[n][0]["category"] == "prop"]
    peds = [n for n in cache if cache[n][0]["category"] == "ped"]
    todo = [n for n in cache if (not only or n in only)]
    for n in todo:
        render_one(n, cache)
        print("rendered", n)
    if only:
        return
    pp = [n for n in props]
    for i in range(0, len(pp), 16):
        contact_sheet(pp[i:i + 16], os.path.join(PREV, "contact_props_%d.png" % (i // 16 + 1)))
        print("sheet props", i // 16 + 1, pp[i:i + 16])
    stand = [n for n in peds if n.endswith("_stand")]
    order = []
    for st in stand:
        base = st[:-6]
        order += [base + s for s in ("_stand", "_walk_a", "_walk_b", "_dive") if base + s in cache]
        if base + "_sit" in cache:
            order.append(base + "_sit")
    contact_sheet(order[:20], os.path.join(PREV, "contact_peds_1.png"), cols=4)
    contact_sheet(order[20:], os.path.join(PREV, "contact_peds_2.png"), cols=4)
    print("sheet peds", order)
    # scale lineup: all standing characters and a few props at one scale
    scale_names = [n for n in stand] + [n for n in ("rider_01_sit",) if n in cache] + \
                  [n for n in ("cone", "wheelie_bin", "post_box", "phone_box", "bench", "bollard", "lamp_post",
                               "traffic_light", "street_cabinet", "bus_stop_sign", "litter_bin", "skip",
                               "bike_rack", "seagull", "deck_chair", "telescope") if n in cache]
    render_lineup(scale_names, cache, os.path.join(PREV, "lineup_scale.png"))
    render_lineup(stand + ["rider_01_sit"] if "rider_01_sit" in cache else stand, cache,
                  os.path.join(PREV, "lineup_peds.png"), w=2400, h=500, gap=3, az=25, el=12)


main()
