"""Turn headless PPM frames into one contact-sheet PNG: shot.py OUT.png COLS SCALE frames..."""
import sys, zlib, struct
out, cols, scale, files = sys.argv[1], int(sys.argv[2]), float(sys.argv[3]), sys.argv[4:]
W, H = 640, 360
w, h = int(W * scale), int(H * scale)
rows = (len(files) + cols - 1) // cols
buf = bytearray(w * cols * h * rows * 3)
for n, f in enumerate(files):
    d = open(f, "rb").read()[-W * H * 3:]
    ox, oy = (n % cols) * w, (n // cols) * h
    for y in range(h):
        sy = int(y / scale)
        row = bytearray()
        for x in range(w):
            p = (sy * W + int(x / scale)) * 3
            row += d[p:p + 3]
        o = ((oy + y) * w * cols + ox) * 3
        buf[o:o + len(row)] = row
raw = b"".join(b"\0" + bytes(buf[y * w * cols * 3:(y + 1) * w * cols * 3]) for y in range(h * rows))
def ch(t, d): return struct.pack(">I", len(d)) + t + d + struct.pack(">I", zlib.crc32(t + d))
open(out, "wb").write(b"\x89PNG\r\n\x1a\n" + ch(b"IHDR", struct.pack(">IIBBBBB", w * cols, h * rows, 8, 2, 0, 0, 0)) + ch(b"IDAT", zlib.compress(raw)) + ch(b"IEND", b""))
