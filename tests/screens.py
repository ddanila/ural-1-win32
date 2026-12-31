"""Check actual Wine desktop captures, including restoration of cached pixels."""
from PIL import Image, ImageChops
import sys

res = sys.argv[1]
def frame(name):
    image = Image.open(f"build/{res}-{name}.png").convert("RGB")
    assert image.size == tuple(map(int, res.split("x")))
    return image.crop((0, 52, image.width, image.height))

off = frame("off")
demo = frame("demo")
assert dict((color, n) for n, color in off.getcolors(10000))[(252, 249, 235)] > off.width * off.height // 2
assert off.getcolors(10000) is not None
def change(a, b):
    return ImageChops.difference(a, b).getbbox()
assert change(off, demo)
assert (246, 164, 50) in dict((color, n) for n, color in demo.getcolors(10000))
assert change(demo, frame("zoom"))
assert change(frame("zoom"), frame("pan"))
assert change(off, frame("about"))
assert change(frame("restored"), frame("resized"))
assert not change(off, frame("fit")), "fit failed to reproduce the panel"
assert not change(off, frame("maximize")), "stale pixels after resizing"
print(res, "preview, zoom, scroll, about, resize, repaint and exit passed")
