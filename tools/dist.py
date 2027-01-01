"""Build the two portable archives from the linked binary and published files."""
from hashlib import sha256
from pathlib import Path
import re
from zipfile import ZIP_DEFLATED, ZipFile, ZipInfo

version = Path("VERSION").read_text("ascii").strip()
out = Path("build/dist")
out.mkdir(parents=True, exist_ok=True)
repo = "https://github.com/ddanila/ural-1-win32"

def dos(text):
    return text.replace("\n", "\r\n").encode("ascii")

def credits():
    # Keep every reference and license exclusion readable in English Win95 Notepad.
    text = Path("NOTICE.md").read_text("utf-8")
    for original, ascii_name in [
        ("Панель сигнализации", "Panel signalizatsii"), ("Пульт управления", "Pult upravleniya"),
        ("Урал", "Ural"), ("САМ", "SAM"), ("ПФК", "PFK"), ("Эра", "Era"),
        ("©", "(c)"), ("№", "No."), ("’", "'"), ("–", "-"), ("«", '"'), ("»", '"'),
    ]:
        text = text.replace(original, ascii_name)
    return dos(text)

def guide(path):
    text = path.read_text("utf-8")
    # Keep the illustrated pages local. Link source material to this release.
    def source(match):
        name = match[1]
        kind = "tree" if name in ("third_party/dac-emulation", "decks") else "blob"
        return f"]({repo}/{kind}/v{version}/{name})"
    text = re.sub(r"\]\((?:\.\./)?(third_party/dac-emulation|decks|(?:tools|src)/[^)]+)\)", source, text)
    return text.encode("utf-8")

def archive(name, files):
    path = out / name
    with ZipFile(path, "w", allowZip64=False) as z:
        for filename, data in sorted(files.items()):
            # Fixed ZIP timestamps and DOS attributes, independent of the build host.
            entry = ZipInfo(filename)
            entry.create_system = 0
            entry.external_attr = 0x20
            z.writestr(entry, data, compress_type=ZIP_DEFLATED, compresslevel=9)
    return f"{sha256(path.read_bytes()).hexdigest()}  {name}\n"

app = {
    "URAL1.EXE": Path("build/URAL1.EXE").read_bytes(),
    "README.TXT": dos(Path("README.TXT").read_text("ascii").replace("@VERSION@", version)),
    "LICENSE.TXT": dos(Path("LICENSE").read_text("ascii")),
    "NOTICE.TXT": credits(),
}
docs = {name: guide(Path(name)) for name in
        ("README.md", "NOTICE.md", "LICENSE", "CHANGELOG.md", "docs/design.md", "docs/gallery.md")}
docs.update({path.as_posix(): path.read_bytes() for path in Path("docs").glob("*.png")})
sums = archive("URAL1.ZIP", app) + archive("URAL1-DOCS.ZIP", docs)
(out / "SHA256SUMS").write_text(sums, "ascii")
