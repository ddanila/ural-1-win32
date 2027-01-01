"""Generate the resource compiler's version constants from VERSION."""
from pathlib import Path
import re

version = Path("VERSION").read_text("ascii").strip()
if not re.fullmatch(r"[0-9]+\.[0-9]+\.[0-9]+", version) or any(
    int(n) > 65535 or str(int(n)) != n for n in version.split(".")
):
    raise ValueError("VERSION must contain three canonical 16-bit integers")

Path("build/version.h").write_text(
    f'#define APP_NUMBERS {version.replace(".", ",")},0\n'
    f'#define APP_VERSION "{version}.0"\n'
    f'#define ABOUT_LINE "Ural-1 for Windows {version}    /    Operator console 1957, No. 009"\n',
    encoding="ascii",
)
