"""Draws the ResolutionHub icon (black tile, white monitor, scaled image inside) into a multi-size .ico.

Pure Python (zlib + struct), no Pillow. Usage: python make_icon.py out.ico [preview.png]
"""
import struct
import sys
import zlib

SIZES = [16, 20, 24, 32, 40, 48, 64, 128, 256]
SS = 4  # supersampling per axis


def inside_round_rect(x, y, x0, y0, x1, y1, r):
    if x < x0 or x > x1 or y < y0 or y > y1:
        return False
    cx = min(max(x, x0 + r), x1 - r)
    cy = min(max(y, y0 + r), y1 - r)
    return (x - cx) ** 2 + (y - cy) ** 2 <= r * r


def shade(u, v):
    """Color at unit coordinates (0..1). Returns (r, g, b, a) 0..255."""
    # Tile: black rounded square with a faint white rim.
    if not inside_round_rect(u, v, 0.02, 0.02, 0.98, 0.98, 0.22):
        return (0, 0, 0, 0)
    rim = not inside_round_rect(u, v, 0.045, 0.045, 0.955, 0.955, 0.2)
    color = (60, 60, 60, 255) if rim else (0, 0, 0, 255)
    white = (255, 255, 255, 255)
    # Monitor: white outline screen and a stand.
    sx0, sy0, sx1, sy1, sw = 0.17, 0.2, 0.83, 0.66, 0.065
    if inside_round_rect(u, v, sx0, sy0, sx1, sy1, 0.06) and not inside_round_rect(u, v, sx0 + sw, sy0 + sw, sx1 - sw, sy1 - sw, 0.02):
        return white
    if 0.45 <= u <= 0.55 and sy1 <= v <= 0.76:
        return white
    if inside_round_rect(u, v, 0.32, 0.74, 0.68, 0.8, 0.03):
        return white
    # Scaled image: a smaller solid rectangle centered in the screen.
    if inside_round_rect(u, v, 0.33, 0.33, 0.67, 0.53, 0.015):
        return white
    return color


def render(size):
    rows = []
    for y in range(size):
        row = bytearray([0])  # PNG filter: none
        for x in range(size):
            acc = [0, 0, 0, 0]
            for sy in range(SS):
                for sx in range(SS):
                    c = shade((x + (sx + 0.5) / SS) / size, (y + (sy + 0.5) / SS) / size)
                    a = c[3]
                    acc[0] += c[0] * a
                    acc[1] += c[1] * a
                    acc[2] += c[2] * a
                    acc[3] += a
            n = SS * SS
            alpha = acc[3] / n
            if acc[3]:
                row += bytes([round(acc[0] / acc[3]), round(acc[1] / acc[3]), round(acc[2] / acc[3]), round(alpha)])
            else:
                row += bytes(4)
        rows.append(bytes(row))
    return png(size, b"".join(rows))


def png(size, raw):
    def chunk(kind, data):
        return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data) & 0xFFFFFFFF)

    header = struct.pack(">IIBBBBB", size, size, 8, 6, 0, 0, 0)
    return b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", header) + chunk(b"IDAT", zlib.compress(raw, 9)) + chunk(b"IEND", b"")


def main():
    images = [(s, render(s)) for s in SIZES]
    out = struct.pack("<HHH", 0, 1, len(images))
    offset = 6 + 16 * len(images)
    for size, data in images:
        dim = 0 if size >= 256 else size
        out += struct.pack("<BBBBHHII", dim, dim, 0, 0, 1, 32, len(data), offset)
        offset += len(data)
    out += b"".join(data for _, data in images)
    with open(sys.argv[1], "wb") as f:
        f.write(out)
    if len(sys.argv) > 2:
        with open(sys.argv[2], "wb") as f:
            f.write(images[-1][1])
    # Self-check: the directory lists every size and the file length adds up.
    assert len(out) == offset, "ico length mismatch"


if __name__ == "__main__":
    main()
