"""Import pinned exhibit inputs, then pack the checked local copies for Watcom."""
import ast
import hashlib
import itertools
import json
from pathlib import Path
import struct
import subprocess
import sys

ROOT = Path("software")
DAC = "8ff43440f5de299737735fcea556f20f6a785851"
RESEARCH = "1bc6b44c44805c9518db2eeb2fecba1b8be13da1"


def sha(data):
    return hashlib.sha256(data).hexdigest()


def read(name):
    return json.loads((ROOT / name).read_bytes())


def debug_data():
    # Use the pinned assembler only during explicit import. Ship the derived
    # address/line data so a normal build never needs the research checkout.
    import re
    sys.path.insert(0, str(Path("../ural-1/tools").resolve()))
    import ural
    result = {"ops": [op["en"] for op in ural.ISA], "maps": {}}
    result["details"] = [f'{op["operand"]} | {op["description"]}'.replace("ω", "omega")
                         for op in ural.ISA]
    for row in read("index.json"):
        if not row["live"]:
            continue
        key = row["id"]
        folder = Path("../ural-1/build/workloads") / key
        source = read(key + ".json")["listing"]
        if source.startswith(".entry"):
            lines = []
            ural.assemble(source, lines)
            addresses = iter(lines)
            for n, line in enumerate(source.splitlines(), 1):
                code = line.partition("#")[0].split(":")[-1].strip()
                if not code or code.startswith((".entry", ".org")):
                    continue
                for _ in range(2 if code.startswith(".word") else 1):
                    pc, word = next(addresses).split()[:2]
                    result["maps"].setdefault(key, []).append([int(pc, 8), n, 0, int(word, 8)])
            assert next(addresses, None) is None
            if key.startswith("lib-"):
                # Listings describe the direct run. The magnetic run adds
                # the loader at 0020 and relocates the routine to 0600.
                import standard
                name = key[4:]
                _, image, _ = standard.job(name, 0, base=0o600, magnetic=True)
                _, body, _ = standard.job(name, 0, base=0o600)
                for item in result["maps"][key]:
                    pc = item[0]
                    if pc >= 0o1200:
                        item[0] = pc - 0o1200 + 0o600
                        item[3] = body[item[0]]
                    elif 0o20 <= pc <= 0o25:
                        item[0] = pc + 0o13
                        item[3] = image[item[0]]
        else:
            manifest = folder / "manifest.json"
            modules = json.loads(manifest.read_bytes())["modules"] if manifest.exists() else {}
            for n, line in enumerate(source.splitlines(), 1):
                module, pc, word = re.match(r"^(?:(\S+)\s+)?([0-7]{4}) ([0-7]{6})\b", line).groups()
                zone = modules[module]["zones"][0] if module else 0
                result["maps"].setdefault(key, []).append([int(pc, 8), n, zone, int(word, 8)])
        if key.startswith("era-"):
            text = (folder / "translator.lst").read_text()
            assert result.setdefault("translator", text) == text
    (ROOT / "debug.json").write_text(json.dumps(result, separators=(",", ":")) + "\n")


def import_files():
    # Keep expected results independent of the executable under test.
    def original(name):
        return subprocess.check_output(["git", "-C", "../dac", "show",
                                        f"{DAC}:public/ural-1/software/{name}"])

    if subprocess.check_output(["git", "-C", "../ural-1", "rev-parse", "HEAD"],
                               text=True).strip() != RESEARCH:
        raise ValueError("Check out the pinned research revision before importing")
    ROOT.mkdir(exist_ok=True)
    (ROOT / "index.json").write_bytes(original("index.json"))
    refs = {}
    for row in read("index.json"):
        if not row["live"]:
            continue
        key = row["id"]
        name = key + ".json"
        data = original(name)
        job = json.loads(data)
        directory = Path("../ural-1/build/workloads") / key
        runs = json.loads((directory / "runs.json").read_bytes())
        check = job["check"]
        if any(runs[-1]["C"][k] != v for k, v in check.items()):
            raise ValueError(key)
        image = next(p for p in directory.glob("*.final") if sha(p.read_bytes()) == check["drum"])
        refs[key] = dict(source=image.name, cells=[line for line in
                         image.read_text().splitlines()[1:] if not line.endswith(" 000000")])
        if "translate" in job:
            tape = (directory / "native.umt").read_bytes()
            if sha(tape) != job["recording"] or job["translateTacts"] != runs[0]["C"]["tacts"]:
                raise ValueError(key)
            refs[key]["recording"] = tape.decode("ascii")
        (ROOT / name).write_bytes(data)
    (ROOT / "references.json").write_text(json.dumps(refs, indent=2) + "\n")
    debug_data()
    (ROOT / "SHA256SUMS").write_text("".join(
        f"{sha(p.read_bytes())}  {p.name}\n" for p in sorted(ROOT.glob("*.json"))))


def packed(text):
    # A run is a 16-bit count followed by the ten tracks in five bytes.
    data = bytearray()
    for line, group in itertools.groupby(text.splitlines()):
        if not line or line.startswith("#"):
            continue
        if not (len(line) == 11 and line.startswith("8")):
            raise ValueError(line)
        data += struct.pack("<H", len(list(group))) + bytes.fromhex(line[1:])
    return data + b"\0\0"


def drum(entry, ref):
    cells = dict(line.split() for line in ref["cells"])
    lines = [f"{i:04o} {cells.get(f'{i:04o}', '000000')}\n" for i in range(2048)]
    raw = ("entry " + entry["pc"] + "\n" + "".join(lines)).encode()
    if sha(raw) != entry["drum"]:
        raise ValueError("Drum digest mismatch")
    data = bytearray()
    for i, line in enumerate(lines):
        value = int(line[5:], 8)
        if value:
            data += struct.pack("<H", i) + value.to_bytes(3, "little")
    return data + b"\xff\xff"


def ascii_text(text):
    return text.replace("ПФК", "PFK").replace("Эра", "Era").replace("·", "-").replace("–", "-")


def result_text(value):
    try:
        fields = ast.literal_eval(value)
    except (SyntaxError, ValueError):
        return value
    if isinstance(fields, dict):
        return "    ".join(f"{key} = {v}" for key, v in fields.items())
    return value


def emit(out):
    def array(name, data):
        print(f"static const unsigned char {name}[]={{", file=out)
        for i in range(0, len(data), 28):
            print(",".join(map(str, data[i:i+28])) + ",", file=out)
        print("0};", file=out)
        return name

    def quote(text):
        return json.dumps(ascii_text(text).encode("ascii").decode())

    rows = read("index.json")
    refs = read("references.json")
    if len(rows) != 105 or len(refs) != 16 or len({r["id"] for r in rows}) != 105:
        raise ValueError("Unexpected catalogue")
    print('#include "../src/debug.h"', file=out)
    debug = read("debug.json")
    print("const char *const operations[32]={" + ",".join(map(quote, debug["ops"])) + "};", file=out)
    print("const char *const descriptions[32]={" + ",".join(map(quote, debug["details"])) + "};", file=out)
    text = debug["translator"]
    array("translator", text.encode("ascii"))
    print("const char *translator_text=(const char*)translator;", file=out)
    maps = []
    for i, key in enumerate([r["id"] for r in rows] + ["translator"]):
        data = debug["maps"].get(key)
        if key == "translator":
            data = [[int(line[:4], 8), n, 0, int(line[5:11], 8)]
                    for n, line in enumerate(text.splitlines(), 1)]
        if not data:
            maps.append("NULL")
            continue
        maps.append(f"map{i}")
        print(f"static const Mapping map{i}[]={{", file=out)
        for pc, line, zone, word in data:
            print(f"{{{pc},{line},{zone},{word}}},", file=out)
        print("{0,0,0,0}};", file=out)
    print("const Mapping *const maps[WORKS+1]={" + ",".join(maps) + "};", file=out)
    records = []
    letters = set()
    for i, row in enumerate(rows):
        key = row["id"]
        group = (0 if key.startswith("lib-") else 1 if key.startswith("pfk-") else
                 2 if key.startswith("era-") else 4 if key.startswith("E") else 3)
        diff = row["first_divergence"]
        detail = "C and EMURAL differ at " + " / ".join(map(str, diff)) if diff else "Compared checkpoints agree"
        fields = [quote(row[k]) for k in ("id", "title", "source", "variant", "replay")]
        fields.append(quote(result_text(row["result"])))
        if len(row["id"] + row["title"]) > 105 or sum(map(len, fields)) > 1800:
            raise ValueError(key)
        fields.extend([quote(detail), str(group)])
        if row["live"]:
            job = read(key + ".json")
            ref = refs[key]
            c = job["check"]
            listing = job["listing"]
            letters.update(x for x in listing if ord(x) > 127)
            inputs = json.dumps(job["inputs"], ensure_ascii=False)
            expected = json.dumps(job["expected"], ensure_ascii=False)
            if (not listing or "\0" in listing or len(listing.encode()) > 420000
                    or max(len(line.encode()) for line in listing.splitlines()) > 3000
                    or any(not 0x410 <= ord(x) <= 0x44f for x in letters)
                    or len(inputs + expected) > 1600):
                raise ValueError(key)
            tape = job.get("tape", ref.get("recording"))
            if "translate" in job and sha(tape.encode()) != job["recording"]:
                raise ValueError(key)
            values = [array(f"deck{i}", packed(job["deck"])),
                      array(f"trans{i}", packed(job["translate"])) if "translate" in job else "NULL",
                      array(f"image{i}", drum(c, ref)),
                      "(const char*)" + array(f"listing{i}", listing.encode()),
                      quote(tape), quote(inputs), quote(expected),
                      quote("".join(s + "\n" for s in c["printer"])),
                      quote(c["S"]), quote(c["R"]), "0" + c["pc"], str(c["tacts"]),
                      str(job.get("translateTacts", 0)), str(int(c["phi"]))]
            print(f"static const Bundle b{i}={{" + ",".join(values) + "};", file=out)
            fields.append(f"&b{i}")
        else:
            fields.append("NULL")
        records.append("{" + ",".join(fields) + "}")
    print("const Work catalog[WORKS]={\n" + ",\n".join(records) + "\n};", file=out)
    print("Listing glyphs:", "".join(sorted(letters)))


if sys.argv[1:] == ["--import"]:
    import_files()
checks = {name: digest for digest, name in (line.split() for line in (ROOT / "SHA256SUMS").read_text().splitlines())}
if checks != {p.name: sha(p.read_bytes()) for p in ROOT.glob("*.json")}:
    raise ValueError("Unexpected software input or hash")
with Path("build/catalog.c").open("w") as out:
    emit(out)
