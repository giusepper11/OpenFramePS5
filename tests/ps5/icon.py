"""Write the OpenFrame launcher mark as an RGB PNG with no external assets."""
import struct
import sys
import zlib
from pathlib import Path


def chunk(tag, data):
    crc = zlib.crc32(tag + data)
    return struct.pack(">I", len(data)) + tag + data + struct.pack(">I", crc)


def pixel(x, y):
    if sys.argv[2:] == ["hangar"]:
        d = abs(x-256)
        if 108 < y < 330 and d < (y-108)*.24 or 206+d*.45 < y < 328+d*.12 and d < 178:
            return (224, 246, 255) if y < 292 else (63, 177, 221)
        if abs(d-23) < 10 and 332 < y < 420-d:
            return (255, 165, 60)
        return (10, 19+y//14, 41+y//9)
    if sys.argv[2:] == ["sponza"]:
        # A sunlit Renaissance arcade on a warm stone background.
        d = abs(x - 256)
        for center, radius in ((256, 87), (56, 65), (456, 65)):
            if y < 387 and (x - center)**2 + min(y - 220, 0)**2 < radius**2:
                if (x - 270)**2 + (y - 237)**2 < 42**2:
                    return (255, 238, 172)
                return (29 + y // 6, 40 + y // 4, 88 + y // 5)
        if 90 < y < 103 or 379 < y < 400 or (d > 82 and 205 < y < 224):
            return (255, 214, 143)
        return (225 - y // 5, 148 - y // 5, 80 - y // 8)
    # A split frame around three staggered scan lines.
    dx, dy = abs(x - 255.5), abs(y - 255.5)
    if 140 < max(dx, dy) < 164 and min(dx, dy) > 42:
        return (67, 236, 202) if x < 256 else (87, 168, 255)
    for row, length in ((188, 176), (240, 132), (292, 88)):
        if row <= y < row + 32 and 167 <= x + (y - row) // 2 < 167 + length:
            return (240, 249, 255)
    light = int(22 * (1 - (dx + dy) / 512))
    return (5 + light // 3, 13 + light, 31 + 2 * light)


rows = bytearray()
for y in range(512):
    rows.append(0)
    for x in range(512):
        rows.extend(pixel(x, y))
header = struct.pack(">2I5B", 512, 512, 8, 2, 0, 0, 0)
Path(sys.argv[1]).write_bytes(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", header)
                              + chunk(b"IDAT", zlib.compress(rows, 9)) + chunk(b"IEND", b""))
