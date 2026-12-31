"""Pack an original 16-colour hexagonal indicator as a Windows 3.x icon."""
import struct
from pathlib import Path

pack = struct.pack
rows = [
    "................", "....00000000....", "...0777777770...",
    "...0700000080...", "..070666666080..", "..0706eeeee080..",
    ".0706effeee6080.", ".0706efeeee6080.", ".0706eeeeee6080.",
    ".0706eeeee66080.", "..0806eee66080..", "..080666666080..",
    "...0800000080...", "...0888888880...", "....00000000....",
    "................",
]
palette = bytearray(64)
for n, rgb in {6: 0x806000, 7: 0xC0C0C0, 8: 0x808080,
               14: 0xFFCC00, 15: 0xFFFFFF}.items():
    struct.pack_into("<I", palette, n*4, rgb)
def icon(k):
    size = 16*k
    data = bytearray(pack("<IiiHH6I",40,size,size*2,1,4,0,0,0,0,0,0)+palette)
    for row in reversed(rows):
        data += bytes.fromhex("".join(c*k for c in row.replace(".", "0")))*k
    for row in reversed(rows):
        bits = "".join(("1" if c=="." else "0")*k for c in row)
        data += int(bits.ljust(32,"0"),2).to_bytes(4,"big")*k
    return data
small, large = icon(1), icon(2)
Path("build/lamp.ico").write_bytes(pack("<HHH",0,1,2) +
    pack("<4BHHII",16,16,16,0,1,4,len(small),38) +
    pack("<4BHHII",32,32,16,0,1,4,len(large),38+len(small)) + small + large)
