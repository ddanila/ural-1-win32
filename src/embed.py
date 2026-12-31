"""Generate C byte arrays. Keep resource text independent of DOS line endings."""
from pathlib import Path
with Path("build/decks.c").open("w") as out:
    for i, name in enumerate(("visitor","guide-add","guide-loop","film","roundtrip","playback")):
        data = Path(f"decks/{name}.upt").read_text(encoding="ascii").encode("ascii")
        print(f"static char tape{i}[] = {{",file=out)
        for start in range(0,len(data),32):
            print(",".join(map(str,data[start:start+32]))+",",file=out)
        print("0};",file=out)
    print("char *programs[] = {tape0,tape1,tape2,tape3,tape4,tape5};",file=out)
