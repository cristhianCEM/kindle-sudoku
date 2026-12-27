#!/usr/bin/env python3
"""Generate a crisp 300x450 grayscale PNG library cover/icon for Kindle Sudoku
and embed it into kindle/Sudoku.sh as `# Icon: data:image/png;base64,...`.
Pure Python stdlib (zero external packages).
"""
import base64
import os
import struct
import zlib

W, H = 300, 450

FONT_5X7 = {
    " ": [0, 0, 0, 0, 0, 0, 0],
    "1": [4, 12, 4, 4, 4, 4, 14],
    "2": [14, 17, 1, 2, 4, 8, 31],
    "3": [31, 2, 4, 2, 1, 17, 14],
    "4": [2, 6, 10, 18, 31, 2, 2],
    "5": [31, 16, 30, 1, 1, 17, 14],
    "6": [6, 8, 16, 30, 17, 17, 14],
    "7": [31, 1, 2, 4, 8, 8, 8],
    "8": [14, 17, 17, 14, 17, 17, 14],
    "9": [14, 17, 17, 15, 1, 2, 12],
    "A": [14, 17, 17, 31, 17, 17, 17],
    "C": [14, 17, 16, 16, 16, 17, 14],
    "D": [28, 18, 17, 17, 17, 18, 28],
    "E": [31, 16, 16, 30, 16, 16, 31],
    "G": [14, 17, 16, 23, 17, 17, 15],
    "I": [14, 4, 4, 4, 4, 4, 14],
    "K": [17, 18, 20, 24, 20, 18, 17],
    "L": [16, 16, 16, 16, 16, 16, 31],
    "M": [17, 27, 21, 21, 17, 17, 17],
    "N": [17, 17, 25, 21, 19, 17, 17],
    "O": [14, 17, 17, 17, 17, 17, 14],
    "P": [30, 17, 17, 30, 16, 16, 16],
    "R": [30, 17, 17, 30, 20, 18, 17],
    "S": [15, 16, 16, 14, 1, 1, 30],
    "T": [31, 4, 4, 4, 4, 4, 4],
    "U": [17, 17, 17, 17, 17, 17, 14],
    "V": [17, 17, 17, 17, 17, 10, 4],
    "Z": [31, 1, 2, 4, 8, 16, 31],
    "·": [0, 0, 0, 4, 0, 0, 0],
    "-": [0, 0, 0, 31, 0, 0, 0],
}


def rect(buf: bytearray, x: int, y: int, w: int, h: int, val: int) -> None:
    x0, y0 = max(0, x), max(0, y)
    x1, y1 = min(W, x + w), min(H, y + h)
    for yy in range(y0, y1):
        row = yy * W
        for xx in range(x0, x1):
            buf[row + xx] = val


def border(buf: bytearray, x: int, y: int, w: int, h: int, t: int, val: int) -> None:
    rect(buf, x, y, w, t, val)
    rect(buf, x, y + h - t, w, t, val)
    rect(buf, x, y, t, h, val)
    rect(buf, x + w - t, y, t, h, val)


def draw_text(buf: bytearray, text: str, x: int, y: int, scale: int, val: int) -> None:
    cx = x
    for ch in text.upper():
        g = FONT_5X7.get(ch, FONT_5X7[" "])
        for ry, bits in enumerate(g):
            for rx in range(5):
                if bits & (1 << (4 - rx)):
                    rect(buf, cx + rx * scale, y + ry * scale, scale, scale, val)
        cx += 6 * scale


def text_w(text: str, scale: int) -> int:
    return (len(text) * 6 - 1) * scale if text else 0


def draw_text_center(buf: bytearray, text: str, y: int, scale: int, val: int) -> None:
    draw_text(buf, text, (W - text_w(text, scale)) // 2, y, scale, val)


def encode_gray_png(w: int, h: int, pixels: bytes) -> bytes:
    def chunk(tag: bytes, data: bytes) -> bytes:
        return (
            struct.pack(">I", len(data))
            + tag
            + data
            + struct.pack(">I", zlib.crc32(tag + data) & 0xFFFFFFFF)
        )

    raw = bytearray()
    for yy in range(h):
        raw.append(0)
        raw.extend(pixels[yy * w : (yy + 1) * w])
    ihdr = struct.pack(">IIBBBBB", w, h, 8, 0, 0, 0, 0)
    return (
        b"\x89PNG\r\n\x1a\n"
        + chunk(b"IHDR", ihdr)
        + chunk(b"IDAT", zlib.compress(bytes(raw), 9))
        + chunk(b"IEND", b"")
    )


def build_cover() -> bytes:
    # Editorial paper cover inspired by classic printed Sudoku books
    buf = bytearray([0xF8] * (W * H))

    # Crisp double outer frame
    border(buf, 12, 12, W - 24, H - 24, 4, 0x18)
    border(buf, 20, 20, W - 40, H - 40, 1, 0x66)

    # Top title band
    rect(buf, 21, 21, W - 42, 92, 0x18)
    draw_text_center(buf, "SUDOKU", 46, 6, 0xF8)
    draw_text_center(buf, "PORTRAIT EDITION", 94, 1, 0xCC)

    # Featured 9x9 decorative mini board
    cell = 24
    board = cell * 9  # 216
    bx = (W - board) // 2
    by = 140

    # Highlighted cells
    rect(buf, bx + 4 * cell, by, cell, board, 0xEC)
    rect(buf, bx, by + 4 * cell, board, cell, 0xEC)
    rect(buf, bx + 4 * cell, by + 4 * cell, cell, cell, 0xD2)

    # Sample clues
    sample = [
        "53  7    ",
        "6  195   ",
        " 98    6 ",
        "8   6   3",
        "4  8 3  1",
        "7   2   6",
        " 6    28 ",
        "   419  5",
        "    8  79",
    ]
    for r in range(9):
        for c in range(9):
            ch = sample[r][c]
            cx = bx + c * cell
            cy = by + r * cell
            if ch != " ":
                tx = cx + (cell - 5 * 2) // 2
                ty = cy + (cell - 7 * 2) // 2
                draw_text(buf, ch, tx, ty, 2, 0x11)
            elif r == 1 and c == 1:
                # Tiny corner guide marks preview
                for n, (ox, oy) in [("2", (3, 3)), ("4", (15, 3)), ("7", (3, 14)), ("8", (15, 14))]:
                    draw_text(buf, n, cx + ox, cy + oy, 1, 0x55)

    # Grid lines
    for i in range(10):
        t = 3 if (i % 3 == 0) else 1
        col = 0x11 if (i % 3 == 0) else 0x88
        rect(buf, bx + i * cell - t // 2, by, t, board, col)
        rect(buf, bx, by + i * cell - t // 2, board, t, col)
    border(buf, bx + 4 * cell, by + 4 * cell, cell, cell, 2, 0x00)

    # Footer bar
    rect(buf, 21, 382, W - 42, 47, 0xE8)
    rect(buf, 21, 382, W - 42, 2, 0x22)
    draw_text_center(buf, "KINDLE E-INK", 394, 2, 0x22)
    draw_text_center(buf, "PUZZLES · NOTAS", 414, 1, 0x55)

    return encode_gray_png(W, H, bytes(buf))


def update_scriptlet(script_path: str, png_bytes: bytes) -> None:
    if not os.path.isfile(script_path):
        return
    b64 = base64.b64encode(png_bytes).decode("ascii")
    icon_line = f"# Icon: data:image/png;base64,{b64}\n"
    with open(script_path, "r", encoding="utf-8", newline="") as f:
        lines = f.read().replace("\r\n", "\n").splitlines(keepends=True)

    lines = [ln for ln in lines if not ln.startswith("# Icon:")]
    out = []
    inserted = False
    for line in lines:
        out.append(line)
        if not inserted and line.startswith("# Author:"):
            out.append(icon_line)
            inserted = True
    if not inserted:
        out.insert(1, icon_line)

    with open(script_path, "w", encoding="utf-8", newline="\n") as f:
        f.writelines(out)


def main() -> int:
    root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    png_bytes = build_cover()
    icon_path = os.path.join(root, "kindle", "icon.png")
    with open(icon_path, "wb") as f:
        f.write(png_bytes)
    print(f"Wrote {icon_path} ({len(png_bytes)} bytes)")
    script_path = os.path.join(root, "kindle", "Sudoku.sh")
    update_scriptlet(script_path, png_bytes)
    print(f"Embedded base64 icon into {script_path}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
