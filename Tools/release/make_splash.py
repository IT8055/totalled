"""Draws the start-up splash (Content/Splash/Splash.bmp): the picture Windows shows while the engine starts,
before the game has a window of its own. Run it again if the logo or the colours change.

    python Tools/release/make_splash.py
"""
import os
from PIL import Image, ImageDraw, ImageFont

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
FONT = os.path.join(ROOT, "Content", "TotalledData", "Fonts", "Display.ttf")
OUT = os.path.join(ROOT, "Content", "Splash", "Splash.bmp")

W, H = 960, 540
INK = (16, 8, 44)
PURPLE = (120, 60, 230)
COLOURS = [(255, 214, 20), (255, 122, 20), (255, 64, 176), (30, 222, 255), (72, 236, 104), (255, 214, 20), (255, 122, 20), (255, 64, 176)]


def background():
    im = Image.new("RGB", (W, H), INK)
    px = im.load()
    for y in range(H):
        k = 0.5 * (1.0 - y / (H - 1))
        row = tuple(int(INK[c] + (PURPLE[c] - INK[c]) * k) for c in range(3))
        for x in range(W):
            px[x, y] = row
    return im


def layer_text(text, size, colours, tracking=0, outline=10, shadow=(8, 10)):
    """One line with a colour per letter, a black outline and a drop shadow, on its own transparent layer."""
    font = ImageFont.truetype(FONT, size)
    widths = [font.getlength(ch) + tracking for ch in text]
    total = int(sum(widths)) + outline * 4 + shadow[0]
    height = int(size * 1.5) + outline * 4 + shadow[1]
    layer = Image.new("RGBA", (total, height), (0, 0, 0, 0))
    draw = ImageDraw.Draw(layer)
    for pass_ in ("shadow", "face"):
        x = outline * 2
        for i, ch in enumerate(text):
            if pass_ == "shadow":
                draw.text((x + shadow[0], outline * 2 + shadow[1]), ch, font=font, fill=(0, 0, 0, 255), stroke_width=outline, stroke_fill=(0, 0, 0, 255))
            else:
                draw.text((x, outline * 2), ch, font=font, fill=colours[i % len(colours)] + (255,), stroke_width=outline, stroke_fill=(0, 0, 0, 255))
            x += widths[i]
    return layer.crop(layer.getbbox())


def paste_centred(base, layer, centre, angle=0.0):
    if angle:
        layer = layer.rotate(angle, expand=True, resample=Image.BICUBIC)
    base.paste(layer, (int(centre[0] - layer.width / 2), int(centre[1] - layer.height / 2)), layer)


def pill(size, fill, border=INK, pad=5):
    w, h = size
    layer = Image.new("RGBA", (w + pad * 2, h + pad * 2), (0, 0, 0, 0))
    draw = ImageDraw.Draw(layer)
    draw.rounded_rectangle((0, 0, w + pad * 2 - 1, h + pad * 2 - 1), radius=(h + pad * 2) // 2, fill=border + (240,))
    draw.rounded_rectangle((pad, pad, w + pad - 1, h + pad - 1), radius=h // 2, fill=fill + (255,))
    return layer


def main():
    # Drawn at twice the size and scaled down, for clean edges.
    scale = 2
    global W, H
    W, H = W * scale, H * scale
    im = background().convert("RGBA")

    paste_centred(im, layer_text("TOTALLED", 150 * scale, COLOURS, outline=9 * scale, shadow=(7 * scale, 9 * scale)), (W / 2, H * 0.34), angle=3.0)

    ribbon = pill((430 * scale, 44 * scale), (255, 64, 176), pad=3 * scale)
    tag = layer_text("CRASH. CHAIN. CASH IN.", 25 * scale, [(255, 255, 255)], tracking=1 * scale, outline=3 * scale, shadow=(2 * scale, 3 * scale))
    ribbon.paste(tag, (int(ribbon.width / 2 - tag.width / 2), int(ribbon.height / 2 - tag.height / 2)), tag)
    paste_centred(im, ribbon, (W / 2, H * 0.34 + 118 * scale), angle=3.0)

    load = pill((300 * scale, 60 * scale), (255, 214, 20), pad=4 * scale)
    font = ImageFont.truetype(FONT, 34 * scale)
    draw = ImageDraw.Draw(load)
    text = "LOADING..."
    box = draw.textbbox((0, 0), text, font=font)
    draw.text((load.width / 2 - (box[0] + box[2]) / 2, load.height / 2 - (box[1] + box[3]) / 2), text, font=font, fill=INK + (255,))
    paste_centred(im, load, (W / 2, H - 110 * scale))

    out = im.convert("RGB").resize((W // scale, H // scale), Image.LANCZOS)
    os.makedirs(os.path.dirname(OUT), exist_ok=True)
    out.save(OUT, "BMP")
    print(OUT, out.size)


if __name__ == "__main__":
    main()
