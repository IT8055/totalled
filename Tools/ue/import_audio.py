"""Import the game's WAV files as SoundWaves.

  Tools/audio/out    ->  /Game/Totalled/Audio      (the original set, style 0)
  Tools/audio/out_b  ->  /Game/Totalled/Audio/B    (style 1: its music and its sound set)
  Tools/audio/out_c  ->  /Game/Totalled/Audio/C    (style 2)

Run headless:
  UnrealEditor-Cmd.exe <project>.uproject -run=pythonscript -script="<this file>" -unattended -nosplash
Asset name = file name without extension. Files whose name ends in _loop get SoundWave.looping = True.
Safe to re-run: existing assets are replaced. One log line per asset starts with TOTALLED_AUDIO.

Two environment variables narrow a run, so files that have not changed are not imported again:
  TOTALLED_AUDIO_SETS=a,b,c    which folders (default all three)
  TOTALLED_AUDIO_ONLY=text     only files whose name contains this text (several, separated by commas)
  TOTALLED_AUDIO_SKIP=text     leave out files whose name contains this text
"""
import glob
import os

import unreal

SETS = {
    "a": ("out", "/Game/Totalled/Audio"),
    "b": ("out_b", "/Game/Totalled/Audio/B"),
    "c": ("out_c", "/Game/Totalled/Audio/C"),
}

eal = unreal.EditorAssetLibrary
asset_tools = unreal.AssetToolsHelpers.get_asset_tools()


def audio_dir():
    try:
        here = os.path.dirname(os.path.abspath(__file__))
        cand = os.path.normpath(os.path.join(here, "..", "audio"))
        if os.path.isdir(cand):
            return cand
    except NameError:
        pass
    return os.path.normpath(os.path.join(unreal.Paths.project_dir(), "Tools", "audio"))


def make_task(path, dest_dir):
    task = unreal.AssetImportTask()
    task.automated = True
    task.replace_existing = True
    task.replace_existing_settings = True
    task.save = True
    task.filename = path
    task.destination_path = dest_dir
    task.destination_name = os.path.splitext(os.path.basename(path))[0]
    task.factory = unreal.SoundFactory()
    return task


def import_set(key, only):
    folder, dest_dir = SETS[key]
    src = os.path.join(audio_dir(), folder)
    files = sorted(glob.glob(os.path.join(src, "*.wav")))
    if only:
        files = [f for f in files if any(text in os.path.basename(f) for text in only)]
    skip = [t.strip() for t in os.environ.get("TOTALLED_AUDIO_SKIP", "").split(",") if t.strip()]
    if skip:
        files = [f for f in files if not any(text in os.path.basename(f) for text in skip)]
    unreal.log(f"TOTALLED_AUDIO set {key}: {src} ({len(files)} wav files) -> {dest_dir}")
    if not files:
        return 0, 0
    eal.make_directory(dest_dir)

    tasks = [make_task(f, dest_dir) for f in files]
    asset_tools.import_asset_tasks(tasks)

    ok = failed = 0
    for task in tasks:
        name = task.destination_name
        path = f"{dest_dir}/{name}"
        asset = eal.load_asset(path) if eal.does_asset_exist(path) else None
        if asset is None:
            unreal.log_error(f"TOTALLED_AUDIO FAILED {path} from {task.filename}")
            failed += 1
            continue
        loop = name.endswith("_loop")
        asset.set_editor_property("looping", loop)
        eal.save_asset(path, only_if_is_dirty=False)
        unreal.log(f"TOTALLED_AUDIO imported {path} looping={loop} duration={asset.get_editor_property('duration'):.2f}s")
        ok += 1
    return ok, failed


def main():
    sets = [k.strip().lower() for k in os.environ.get("TOTALLED_AUDIO_SETS", "a,b,c").split(",") if k.strip()]
    only = [t.strip() for t in os.environ.get("TOTALLED_AUDIO_ONLY", "").split(",") if t.strip()]
    ok = failed = 0
    for key in sets:
        if key not in SETS:
            unreal.log_error(f"TOTALLED_AUDIO unknown set {key}")
            continue
        a, b = import_set(key, only)
        ok += a
        failed += b
    if ok + failed == 0:
        unreal.log_error("TOTALLED_AUDIO no wav files found, run Tools/audio/build_audio.py (and build_sets.py) first")
    unreal.log(f"TOTALLED_AUDIO import complete: {ok} ok, {failed} failed")


main()
