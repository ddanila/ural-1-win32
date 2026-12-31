"""Audit the cross-built application without loading it."""
from pathlib import Path
import re
import subprocess
import sys

exe = Path(sys.argv[1])
def dump(option):
    return subprocess.check_output(["objdump", option, exe], text=True)

headers = dump("-p")
assert exe.stat().st_size < 512*1024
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
for obj in ("draw", "main", "cpu", "printer", "media", "session", "example", "library", "debug", "inspector", "snapshot"):
    listing = exe.parent / (obj + ".asm")
    subprocess.run(["wdis", "-a", f"-l={listing}", listing.with_suffix(".obj")],
                   check=True)
    code = listing.read_bytes().decode("latin1").split("_TEXT")[1]
    assert "USE32" in code
    for line in code.splitlines():
        assert not re.search(r"^\s+(cmov|f[a-z]|bswap|cpuid|xadd|cmpxchg)|\b[xyz]?mm\d",
                             line), line
print(f"{exe.stat().st_size} bytes, i386 GUI 4.0, {len(imports)} imports")
