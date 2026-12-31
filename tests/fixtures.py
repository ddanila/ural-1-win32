"""Inspect fixed-clock Win32 frames without depending on Wine window chrome."""
from pathlib import Path
import json
from PIL import Image


def frame(state):
    path = Path(f"build/fixture-{state}.bgrx")
    image = Image.frombytes("RGB", (1004, 602), path.read_bytes(), "raw", "BGRX")
    image.save(path.with_suffix(".png"))
    return image


def count(image, rgb):
    return sum(n for n, color in image.getcolors() if color == rgb)


def lit(image, x, y):
    return image.getpixel((round(x * 1004 / 1800), round(y * 1004 / 1800))) == amber


amber = (246, 164, 50)
off = frame("off")
assert not count(off, amber)
assert count(off, (130, 131, 122)) > 5000
ready = frame("ready")
assert lit(ready, 774, 414) and not lit(ready, 369, 414)
entry = frame("entry")
assert count(entry.crop((315, 386, 438, 490)), amber) > 100
assert lit(frame("interlock"), 1192, 414)
assert lit(frame("print"), 369, 414)
assert count(frame("running"), (251, 222, 168)) > 0
halt = frame("halt")
assert lit(halt, 774, 414) and not lit(halt, 369, 414)
assert count(halt, amber) > count(ready, amber)
warm = frame("warm")
assert warm.tobytes() not in (off.tobytes(), ready.tobytes())
assert frame("controls").tobytes() != ready.tobytes()
dials = [frame(f"dial{i}") for i in range(12)]
for box in [(35, 348, 148, 424), (35, 430, 98, 486), (105, 430, 168, 486)]:
    assert len({dial.crop(box).tobytes() for dial in dials}) == 12, box
levels = frame("levels")
palette = [(240, 237, 221), (251, 222, 168), (251, 199, 112), (250, 179, 73), amber]
for i, color in enumerate(palette):
    x = 1605 - 35 * i - 13 * (i // 3)
    assert levels.getpixel((round(x * 1004 / 1800), round(91 * 1004 / 1800))) == color
for state, area in [("digit",(328,380,359,412)), ("lever",(710,343,750,390)),
                    ("selector",(35,430,98,486))]:
    assert frame(state).crop(area).tobytes() != ready.crop(area).tobytes(), state
print("25 fixed-clock console states passed")

groups = {}
for line in Path("build/captions.txt").read_text(encoding="utf-8").splitlines():
    *coords, label = line.split(" ", 5)
    width, x, y, w, h = map(int, coords)
    assert 0 <= x < x + w <= width and 0 <= y < y + h <= round(width * .6), line
    boxes = groups.setdefault(width, [])
    for left, top, right, bottom, other in boxes:
        assert x >= right or y >= bottom or x+w <= left or y+h <= top, (line, other)
    boxes.append((x, y, x + w, y + h, label))
assert len(groups) == 20 and min(map(len, groups.values())) > 300
print("Caption bounds and spacing passed at 20 widths")

# Each instrument family must render its own drawing, with a clear margin.
families = set()
for i in range(21):
    raw = Path(f"build/group-{i:02d}.bgrx").read_bytes()
    strip = Image.frombytes("RGB", (1004, 200), raw, "raw", "BGRX").crop((0, 0, 580, 200))
    assert count(strip, (252, 249, 235)) > 5000
    assert sum(n for n, rgb in strip.getcolors() if max(rgb) < 150) > 400
    assert len(strip.crop((0, 0, 580, 1)).getcolors()) == 1
    families.add(strip.tobytes())
assert len(families) == 21
print("21 instrument groups and margins passed")

for row in json.loads(Path("software/index.json").read_bytes()):
    if row["live"]:
        name = row["id"]
        job = json.loads(Path(f"software/{name}.json").read_bytes())
        assert Path(f"build/export-{name}.txt").read_bytes() == job["listing"].encode("utf-8")
print("16 original UTF-8 listings exported byte for byte")
lines = Path("build/log.txt").read_text().splitlines()
assert [int(line.split()[0]) for line in lines] == list(range(1, 4102))
drum = Path("build/drum.mem").read_text().splitlines()
assert drum[0].startswith("entry ") and len(drum) == 2049
assert [int(line.split()[0], 8) for line in drum[1:]] == list(range(2048))
