"""Pack hand-drafted raster strikes and stroke polylines for ANSI GDI."""
from pathlib import Path

seen = set()
with Path("build/lettering.h").open("w") as out:
    print("static const Letter alphabet[] = {", file=out)
    for line in Path("src/lettering.txt").read_text(encoding="utf-8").splitlines():
        if line.startswith("#"):
            continue
        ch, tiny, condensed, narrow, wide, *paths = line.split()
        assert len(ch) == 1 and ch not in seen and paths, line
        seen.add(ch)
        strikes = []
        for width, rows in zip((3, 3, 4, 5), (tiny, condensed, narrow, wide)):
            assert len(rows) == (5 if not strikes else 7), line
            strikes.append("{" + ",".join(str(int(v, 1 << width)) for v in rows) + "}")
        for path in paths:
            assert path.isascii() and path.isdigit() and 4 <= len(path) <= 40 and len(path) % 2 == 0, line
            assert max(path[::2]) <= "6" and max(path[1::2]) <= "8", line
        print(f'{{{ord(ch)},' + ",".join(strikes) + ',"' + " ".join(paths) + '"},', file=out)
    assert set(map(chr, range(0x410, 0x430))) <= seen
    print("};", file=out)
