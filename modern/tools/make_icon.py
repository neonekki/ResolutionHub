"""Draws the ResolutionHub icon (black tile, nested white resolutions) into a multi-size .ico.

Needs Pillow. Usage: python make_icon.py out.ico [preview.png]
"""
import sys

from PIL import Image, ImageDraw

SIZES = [16, 20, 24, 32, 40, 48, 64, 128, 256]
SS = 8  # supersampling per axis
WHITE = (255, 255, 255, 255)


def render(size):
    n = size * SS
    im = Image.new("RGBA", (n, n), (0, 0, 0, 0))
    d = ImageDraw.Draw(im)
    pad = 0 if size <= 24 else n * 0.03
    r = n * 0.225
    rim = max(SS * (1.0 if size <= 48 else size / 64), n * 0.012)
    d.rounded_rectangle([pad, pad, n - 1 - pad, n - 1 - pad], r, fill=(58, 58, 58, 255))
    d.rounded_rectangle([pad + rim, pad + rim, n - 1 - pad - rim, n - 1 - pad - rim], r - rim, fill=(0, 0, 0, 255))

    # The symbol sits on a 24-unit grid and fills more of the tile at small sizes.
    u = n * (0.74 if size <= 24 else 0.66) / 24
    o = (n - 24 * u) / 2
    w = {16: 2.5, 20: 2.3, 24: 2.1, 32: 1.9}.get(size, 1.7) * u

    def line(*points):
        q = [(o + x * u, o + y * u) for x, y in points]
        d.line(q, fill=WHITE, width=round(w))
        for x, y in q:
            d.ellipse([x - w / 2, y - w / 2, x + w / 2, y + w / 2], fill=WHITE)

    d.rounded_rectangle([o + 2 * u - w / 2, o + 3 * u - w / 2, o + 22 * u + w / 2, o + 21 * u + w / 2], 2 * u + w / 2, outline=WHITE, width=round(w))
    line((2, 10), (14.5, 10), (14.5, 21))
    if size > 24:
        line((18, 7), (18, 7))
    return im.resize((size, size), Image.LANCZOS)


def main():
    images = [render(s) for s in SIZES]
    images[-1].save(sys.argv[1], format="ICO", sizes=[(s, s) for s in SIZES], append_images=images[:-1])
    if len(sys.argv) > 2:
        images[-1].save(sys.argv[2])


if __name__ == "__main__":
    main()
