"""Flatten the two DAC engraving outlines at build time for GDI PolyPolygon."""
import re
from pathlib import Path


def contours(path):
    tokens = re.findall(r"[MCLZ]|\d+(?:\.\d+)?", path)
    assert "".join(tokens) == re.sub(r"[,\s]", "", path)
    it = iter(tokens)

    def point():
        return float(next(it)), float(next(it))

    for op in it:
        if op == "M":
            points = [point()]
        elif op == "L":
            points.append(point())
        elif op == "C":
            curve = points[-1], point(), point(), point()
            for step in range(1, 5):
                t = step / 4
                u = 1 - t
                weights = u**3, 3*u*u*t, 3*u*t*t, t**3
                points.append(tuple(sum(w*v for w, v in zip(weights, axis))
                                    for axis in zip(*curve)))
        elif op == "Z":
            yield points
        else:
            raise ValueError(op)


with Path("build/plate.h").open("w") as out:
    for name, path in zip(("script", "monogram"), Path("src/plate.paths").read_text().splitlines()):
        curves = list(contours(path))
        print(f"static const short {name}[][2] = {{", file=out)
        for curve in curves:
            for x, y in curve:
                print(f"    {{{round(x)}, {round(y)}}},", file=out)
        print("};", file=out)
        print(f"static const int {name}_sizes[] = {{",
              ", ".join(str(len(c)) for c in curves), "};", file=out)
