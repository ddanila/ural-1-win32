"""Generate indexed Windows 3.x DIB icons with transparent corners."""
import struct
from pathlib import Path

pack = struct.pack


def lamp(size, depth, kind):
    # Hand-set radii for each size. Six flat sides surround the retaining ring.
    palette = [0x000000, 0x800000, 0x008000, 0x808000, 0x000080, 0x800080,
               0x008080, 0xC0C0C0, 0x808080, 0xFF0000, 0x00FF00, 0xFFFF00,
               0x0000FF, 0xFF00FF, 0x00FFFF, 0xFFFFFF]
    if depth == 8:
        palette.extend([0x29251D, 0xE2DFCF, 0xB55F10, 0xF5A025, 0xFFD658, 0xFFFFC9])
    values = (0, 7, 3, 11, 11, 15) if depth == 4 else range(16, 22)
    ink, steel, shadow, amber, light, shine = values
    colors = 1 << depth
    pixels, mask = bytearray(), bytearray()
    for y in reversed(range(size)):
        row, bits = [], 0
        for x in range(size):
            a, b = 2*x-size+1, 2*y-size+1
            r = a*a + b*b
            edge = max(abs(b)*8, abs(a)*7+abs(b)*4)
            u, v = x*16//size, y*16//size
            if kind != "lamp":
                if not (1 <= u <= 14 and 2 <= v <= 13):
                    bits |= 1 << (31-x)
                    color = 0
                elif u in (1, 14) or v in (2, 13):
                    color = ink
                elif kind == "paper":
                    color = (8 if u in (2, 13) and v%2 else ink
                             if v in (5, 7, 9) and 4 <= u <= 10 else 15)
                elif kind == "drive":
                    dist = min((u-5)**2, (u-10)**2) + (v-7)**2
                    color = (ink if dist in (0, 4, 5) or v == 11 else
                             amber if dist < 4 else steel)
                elif kind == "debug":
                    color = 10 if u%3 and v in (4, 5, 8, 11) and u < 13 else ink
                else:
                    color = (ink if u in (4, 5) else 15 if v in (5, 6)
                             and u in range(7, 13) else 4 if kind == "books" else 2)
            elif edge > 7*size:
                color = 0
                bits |= 1 << (31-x)
            elif edge > 7*size-15:
                color = ink
            elif r > (size*3//4)**2:
                color = steel if a+b < 0 else 8
            elif r > (size*3//4-3)**2:
                color = ink
            elif (u == 8 and 5 <= v <= 11 or v == 11 and 6 <= u <= 10
                  or (u, v) in ((6, 7), (7, 6))):
                color = ink
            elif (a+size//4)**2+(b+size//4)**2 <= (size//6)**2:
                color = shine
            elif r > (size//2)**2 and a+b > 0:
                color = shadow
            else:
                color = light if a+b < 0 else amber
            row.append(color)
        pixels.extend(row if depth == 8 else [a*16+b for a,b in zip(row[::2], row[1::2])])
        mask.extend(bits.to_bytes(4, "big"))
    return (pack("<IiiHH6I", 40, size, size*2, 1, depth, 0, len(pixels), 0, 0, 0, 0)
            + b"".join(pack("<I", c) for c in palette).ljust(colors*4, b"\0") + pixels + mask)


for kind in ("lamp", "paper", "drive", "debug", "books", "guide"):
    directory = bytearray(pack("<HHH", 0, 1, 4))
    images = bytearray()
    for bits in (4, 8):
        for width in (16, 32):
            data = lamp(width, bits, kind)
            directory.extend(pack("<4BHHII", width, width, (1 << bits) % 256, 0,
                                  1, bits, len(data), 70 + len(images)))
            images.extend(data)
    Path(f"build/{kind}.ico").write_bytes(directory + images)
