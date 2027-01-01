"""Audit the customer-facing files, including all offline Markdown links."""
from hashlib import sha256
from pathlib import Path
import posixpath
import re
from struct import unpack_from
from zipfile import ZipFile

out = Path("build/dist")
version = Path("VERSION").read_text("ascii").strip()
numbers = tuple(map(int, version.split(".")))
exe = Path("build/URAL1.EXE").read_bytes()
def wide(s):
    return (s + "\0").encode("utf-16le")

sig = exe.index(wide("VS_VERSION_INFO"))
fixed = unpack_from("<6I", exe, (sig + len(wide("VS_VERSION_INFO")) + 3) & ~3)
ms, ls = numbers[0] << 16 | numbers[1], numbers[2] << 16
assert fixed == (0xfeef04bd, 0x10000, ms, ls, ms, ls)
for key in ("FileVersion", "ProductVersion"):
    pos = exe.index(wide(key)) + len(wide(key))
    assert exe.startswith(wide(version + ".0"), (pos + 3) & ~3)
assert wide("URAL1.EXE") in exe
assert f"Ural-1 for Windows {version}    /    Operator console".encode("utf-16le") in exe

archives = ("URAL1.ZIP", "URAL1-DOCS.ZIP")
expected = ""
for name in archives:
    path = out / name
    expected += f"{sha256(path.read_bytes()).hexdigest()}  {name}\n"
    with ZipFile(path) as z:
        assert not z.testzip()
        assert len(set(z.namelist())) == len(z.namelist())
        assert all(i.extract_version <= 20 and i.compress_type == 8 for i in z.infolist())
assert (out / "SHA256SUMS").read_text("ascii") == expected

with ZipFile(out / archives[0]) as z:
    assert set(z.namelist()) == {"URAL1.EXE", "README.TXT", "LICENSE.TXT", "NOTICE.TXT"}
    assert z.read("URAL1.EXE") == exe
    assert sum(i.file_size for i in z.infolist()) < 1440000
    for name in z.namelist():
        if name.endswith(".TXT"):
            text = z.read(name).decode("ascii")
            assert text.endswith("\r\n") and not re.search(r"(?<!\r)\n|\r(?!\n)", text)
            assert len(text) < 64000
    assert z.read("README.TXT").startswith(f"URAL-1 FOR WINDOWS  {version}\r\n".encode())
    assert z.read("LICENSE.TXT").decode().splitlines() == Path("LICENSE").read_text().splitlines()
    assert b"outside the MIT license" in z.read("NOTICE.TXT")

with ZipFile(out / archives[1]) as z:
    assert {"README.md", "LICENSE", "NOTICE.md", "CHANGELOG.md", "docs/design.md",
            "docs/gallery.md"} <= set(z.namelist())
    for name in z.namelist():
        if name.endswith(".md"):
            for url in re.findall(r"\]\(([^)]+)\)", z.read(name).decode()):
                if url.startswith("https://"):
                    continue
                target, _, anchor = url.partition("#")
                dest = posixpath.normpath(posixpath.join(posixpath.dirname(name), target)) if target else name
                assert dest in z.namelist(), (name, url)
                if anchor:
                    headings = re.findall(r"^#+ (.+)$", z.read(dest).decode(), re.M)
                    assert anchor in [s.lower().replace(" ", "-") for s in headings], url
        else:
            assert name == "LICENSE" or re.fullmatch(r"docs/[\w-]+\.png", name), name
print(f"Ural-1 {version} version resources, archives, offline links and checksums passed")
