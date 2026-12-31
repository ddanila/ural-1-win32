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
print("Seven fixed-clock console states passed")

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
