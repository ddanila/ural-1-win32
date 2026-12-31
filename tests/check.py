"""Audit the cross-built application without loading it."""
from pathlib import Path
from struct import unpack_from
import re
import subprocess
import sys

exe = Path(sys.argv[1])
def dump(option):
    return subprocess.check_output(["objdump", option, exe], text=True)

headers = dump("-p")
assert "file format pei-i386" in headers
assert "Windows GUI" in headers
assert re.search(r"MajorSubsystemVersion\s+4\b", headers)
assert re.search(r"MinorSubsystemVersion\s+0\b", headers)
libraries = set(re.findall(r"DLL Name: (\S+)", headers))
assert libraries == {"KERNEL32.DLL", "USER32.DLL", "GDI32.DLL", "COMDLG32.DLL"}, libraries
imports = set(re.findall(r"<none>\s+\w+\s+(\w+)", headers))
expected = set(Path("tests/imports.txt").read_text().split())
assert imports == expected, imports ^ expected
# Inspect the object code before linking. Linear disassembly of a whole
# PE misreads padding between runtime functions as instructions.
for obj in ("sound", "reference", "views", "draw", "main", "cpu", "printer", "media", "session", "example", "library", "debug", "inspector", "snapshot"):
    listing = exe.parent / (obj + ".asm")
    subprocess.run(["wdis", "-a", f"-l={listing}", listing.with_suffix(".obj")],
                   check=True)
    code = listing.read_bytes().decode("latin1").split("_TEXT")[1]
    assert "USE32" in code
    for line in code.splitlines():
        assert not re.search(r"^\s+(cmov|f[a-z]|bswap|cpuid|xadd|cmpxchg)|\b[xyz]?mm\d",
                             line), line
print(f"{exe.stat().st_size} bytes, i386 GUI 4.0, {len(imports)} imports")

# Classic Explorer and taskbar variants with an AND mask for each DIB.
for name in ("lamp", "drive", "paper", "books", "debug", "guide"):
    icon = Path(f"build/{name}.ico").read_bytes()
    assert unpack_from("<HHH", icon) == (0, 1, 4)
    variants = set()
    for i in range(4):
        w, h, _, _, planes, bits, size, offset = unpack_from("<4BHHII", icon, 6 + 16*i)
        assert w == h and planes == 1
        assert unpack_from("<IiiHH", icon, offset) == (40, w, h*2, 1, bits)
        assert size == 40 + 4*(1 << bits) + w*h*bits//8 + 4*h
        assert icon[offset:offset+size] in exe.read_bytes()
        variants.add((w, bits))
    assert variants == {(16, 4), (32, 4), (16, 8), (32, 8)}
