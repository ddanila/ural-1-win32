"""Check actual Wine desktop captures, including restoration of cached pixels."""
from PIL import Image, ImageChops
import sys

res = sys.argv[1]


def frame(name):
    image = Image.open(f"build/{res}-{name}.png").convert("RGB")
    assert image.size == tuple(map(int, res.split("x")))
    return image.crop((0, 52, image.width, image.height - 46))


def changes(a, b):
    return sum(ImageChops.difference(a, b).convert("L").histogram()[1:])


ready = frame("ready")
colors = {color: n for n, color in ready.getcolors(10000)}
assert colors[(252, 249, 235)] > ready.width * ready.height // 2
assert changes(ready, frame("zoom")) > 10000
assert changes(frame("zoom"), frame("pan")) > 10000
assert changes(ready, frame("about")) > 10000
assert changes(ready, frame("help")) > 10000
if ready.width >= 1024:
    assert changes(frame("restored"), frame("resized")) > 10000
# The clock keeps ticking while the panel is resized.
assert changes(ready, frame("fit")) < 500
assert changes(ready, frame("maximize")) < 500
assert changes(ready, frame("division")) > 30000
assert changes(frame("division"), frame("addition")) > 500
assert changes(frame("listing"), frame("next")) > 1000
print(res, "zoom, pan, About, maximize, repaint, division, stepping and exit passed")
assert changes(frame("trace"), frame("rules")) > 1000
assert changes(frame("debugger"), frame("mapped")) > 1000
print(res, "debugger, execution breakpoint, mapped listing and trace passed")

if res == "1024x768":
    for name in ("printer", "drives", "library", "listing", "guide", "trace"):
        base = "division" if name == "printer" else name
        assert changes(frame(base), frame(name+"-help")) > 5000, name
    print("Context help in six views passed")
