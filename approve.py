#!/usr/bin/env python3
# approve.py <mod.zip> <your name> <page or source link>: adds a mod to trusted-mods.toml
import datetime, json, pathlib, re, sys, tempfile, tomllib, zipfile
from trusted import digest

CODE = (".so", ".dll", ".dylib", ".exe")
LIST = pathlib.Path(__file__).parent / "trusted-mods.toml"

if len(sys.argv) != 4:
    sys.exit("usage: ./approve.py <mod.zip> <your name> <page or source link>")
with tempfile.TemporaryDirectory() as tmp:
    with zipfile.ZipFile(sys.argv[1]) as z:
        if sum(i.file_size for i in z.infolist()) > 64 << 20:
            sys.exit("over 64 MB, netplay won't send it")
        z.extractall(tmp)
    found = sorted(pathlib.Path(tmp).rglob("mod.toml"), key=lambda p: len(p.parts))
    if not found:
        sys.exit("no mod.toml in there")
    folder = found[0].parent
    mod = tomllib.loads((folder / "mod.toml").read_text())
    sha, files, keep = digest(folder)
mid, version = mod["id"], mod["version"]
if not re.fullmatch(r"[A-Za-z0-9._-]+", mid) or not re.fullmatch(r"\S+", version):
    sys.exit("bad id or version")
if pathlib.Path(LIST.parent / mid / "mod.toml").exists():
    sys.exit(f"{mid} is one of our own mods, someone is posing as us")
code = [v for v in mod.get("code", {}).values() if isinstance(v, str)] + [f for f in files if f.lower().endswith(CODE)]
hidden = sorted({k for k in keep if k in code or k.lower().endswith(CODE)})
if hidden:
    sys.exit(f"REFUSED: hides its code from the checksum: {', '.join(hidden)}")
before = [m for m in tomllib.loads(LIST.read_text()).get("mod", []) if m["id"] == mid]
if any(m["sha256"] == sha for m in before):
    sys.exit("already on the list")
if any(m["version"] == version for m in before):
    sys.exit(f"REFUSED: {version} was approved with different files, an update needs a new version number")

print(f"{mod.get('name', mid)} {version} ({mid})")
for f in files:
    print("  " + f + ("   <- CODE" if f in code else "   (settings, not in the checksum)" if f in keep else ""))
if before:
    last = before[-1]
    print(f"\nUPDATE: {last['version']} was approved by {last['approved_by']} on {last['date']}, that does NOT cover this one.")
    print("Read what changed, updates are how a good mod turns bad.")
    if last["page"] != sys.argv[3]:
        print(f"The page is different too, it was {last['page']}")
print("\nEveryone online will run this without a warning.")
print("Only say yes if you read its source AND built this code from that source yourself.")
if input("type the mod's id and version to approve it: ").strip() != f"{mid} {version}":
    sys.exit("not approved")
with LIST.open("a") as f:
    f.write("\n[[mod]]\n")
    for k, v in (("id", mid), ("version", version), ("page", sys.argv[3]), ("approved_by", sys.argv[2]), ("date", datetime.date.today().isoformat()), ("sha256", sha)):
        f.write(f"{k} = {json.dumps(v)}\n")
print("added")
