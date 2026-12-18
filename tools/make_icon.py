"""Build assets/lumel.ico, assets/lumel-256.png and assets/lumel.svg.

The icon is a dark blue rounded tile with a white L and a cyan dot.
Run from the repo root: python tools/make_icon.py
"""
from io import BytesIO
from pathlib import Path
import struct
from PIL import Image, ImageDraw

ROOT = Path(__file__).resolve().parent.parent
ASSETS = ROOT / "assets"
SIZES = [16, 20, 24, 32, 40, 48, 64, 128, 256]
SCALE = 1024


def lerp(a, b, t):
    return tuple(round(a[i] + (b[i] - a[i]) * t) for i in range(3))


def render_master():
    img = Image.new("RGBA", (SCALE, SCALE), (0, 0, 0, 0))
    draw = ImageDraw.Draw(img)

    # Rounded tile with a diagonal dark-blue gradient.
    mask = Image.new("L", (SCALE, SCALE), 0)
    ImageDraw.Draw(mask).rounded_rectangle((48, 48, 976, 976), radius=198, fill=255)
    grad = Image.new("RGBA", (SCALE, SCALE))
    px = grad.load()
    c1 = (8, 26, 54)
    c2 = (13, 82, 132)
    for y in range(SCALE):
        for x in range(0, SCALE, 4):
            t = (x + y) / (2.0 * (SCALE - 1))
            c = lerp(c1, c2, t)
            for dx in range(4):
                if x + dx < SCALE:
                    px[x + dx, y] = c + (255,)
    img.paste(grad, (0, 0), mask)

    # Thin bright rim for contrast on light and dark backgrounds.
    draw.rounded_rectangle((48, 48, 976, 976), radius=198, outline=(63, 216, 255, 235), width=14)

    # White L with soft rounded ends.
    white = (245, 251, 255, 255)
    draw.rounded_rectangle((268, 232, 424, 772), radius=46, fill=white)
    draw.rounded_rectangle((268, 616, 700, 772), radius=46, fill=white)

    # Cyan dot: the "spark" of Lumel.
    draw.ellipse((632, 238, 858, 464), fill=(63, 216, 255, 255))
    return img


def bmp_frame(img):
    w, h = img.size
    rgba = img.convert("RGBA")
    header = struct.pack(
        "<IiiHHIIiiII", 40, w, h * 2, 1, 32, 0, w * h * 4, 0, 0, 0, 0
    )
    pixels = bytearray()
    for y in range(h - 1, -1, -1):
        for x in range(w):
            r, g, b, a = rgba.getpixel((x, y))
            pixels += bytes((b, g, r, a))
    mask_stride = ((w + 31) // 32) * 4
    mask = bytes(mask_stride * h)
    return header + bytes(pixels) + mask


def png_bytes(img):
    buf = BytesIO()
    img.save(buf, format="PNG", optimize=True)
    return buf.getvalue()


def write_ico(master, path):
    frames = []
    for size in SIZES:
        img = master.resize((size, size), Image.LANCZOS)
        data = png_bytes(img) if size == 256 else bmp_frame(img)
        frames.append((size, data))
    offset = 6 + 16 * len(frames)
    out = bytearray(struct.pack("<HHH", 0, 1, len(frames)))
    for size, data in frames:
        w = 0 if size == 256 else size
        h = 0 if size == 256 else size
        out += struct.pack("<BBBBHHII", w, h, 0, 0, 1, 32, len(data), offset)
        offset += len(data)
    for _, data in frames:
        out += data
    path.write_bytes(out)


SVG = """<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 256 256" role="img" aria-label="Lumel icon">
  <defs>
    <linearGradient id="tile" x1="0" y1="0" x2="1" y2="1">
      <stop offset="0" stop-color="#081a36"/>
      <stop offset="1" stop-color="#0d5284"/>
    </linearGradient>
  </defs>
  <rect x="12" y="12" width="232" height="232" rx="50" fill="url(#tile)" stroke="#3fd8ff" stroke-width="4"/>
  <rect x="67" y="58" width="39" height="135" rx="11" fill="#f5fbff"/>
  <rect x="67" y="154" width="108" height="39" rx="11" fill="#f5fbff"/>
  <circle cx="186" cy="88" r="28" fill="#3fd8ff"/>
</svg>
"""


def main():
    ASSETS.mkdir(exist_ok=True)
    master = render_master()
    master.resize((256, 256), Image.LANCZOS).save(ASSETS / "lumel-256.png", optimize=True)
    write_ico(master, ASSETS / "lumel.ico")
    (ASSETS / "lumel.svg").write_text(SVG, encoding="utf-8")
    print("wrote assets/lumel.ico, assets/lumel-256.png and assets/lumel.svg")


if __name__ == "__main__":
    main()
