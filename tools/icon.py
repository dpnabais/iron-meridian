"""Cut the hangar's ship portrait out of a frame dump: icon.py frame.ppm out.png size"""
import sys, zlib, struct
d = open(sys.argv[1], "rb").read()[-640 * 360 * 3:]; n = int(sys.argv[3])
X, Y, K = 54, 51, 108
raw = bytearray(); r = n * 0.2
for y in range(n):
    raw.append(0)
    for x in range(n):
        p = ((Y + y * K // n) * 640 + X + x * K // n) * 3
        dx = max(r - x - .5, x + .5 - (n - r), 0); dy = max(r - y - .5, y + .5 - (n - r), 0)
        c = d[p:p + 3]
        if c[2] < 60 and c[0] < 50: c = bytes((24 + y * 30 // n, 60 + y * 60 // n, 90 + y * 70 // n))
        raw += c + bytes([255 if dx * dx + dy * dy <= r * r else 0])
def ch(t, b): return struct.pack(">I", len(b)) + t + b + struct.pack(">I", zlib.crc32(t + b))
png = b"\x89PNG\r\n\x1a\n" + ch(b"IHDR", struct.pack(">IIBBBBB", n, n, 8, 6, 0, 0, 0)) + ch(b"IDAT", zlib.compress(bytes(raw), 9)) + ch(b"IEND", b"")
if sys.argv[2].endswith(".ico"): png = struct.pack("<HHH", 0, 1, 1) + struct.pack("<BBBBHHII", n % 256, n % 256, 0, 0, 1, 32, len(png), 22) + png
open(sys.argv[2], "wb").write(png)
