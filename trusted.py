#!/usr/bin/env python3
# "id version sha256" per packaged mod folder, for netplay
# --approved: trusted-mods.toml for index.toml, the launcher hands it to netplay
# same digest as netplay/code/mods.cpp
import hashlib, json, pathlib, re, sys, tomllib


def digest(folder):
    keep = {".source.toml"}
    for line in (folder / "mod.toml").read_text().splitlines():
        if line.startswith("keep") and "=" in line:
            keep |= set(re.findall(r'"([^"]*)"', line))
    sha = hashlib.sha256()
    files = {p.relative_to(folder).as_posix(): p for p in folder.rglob("*") if p.is_file()}
    for path in sorted(files, key=lambda p: p.encode()):
        if path in keep:
            continue
        data = files[path].read_bytes()
        sha.update(path.encode() + b"\0" + len(data).to_bytes(8, "little") + data)
    return sha.hexdigest(), sorted(files), keep


def approved():
    listed = tomllib.loads((pathlib.Path(__file__).parent / "trusted-mods.toml").read_text())
    for m in listed.get("mod", []):
        if not re.fullmatch(r"[A-Za-z0-9._-]+", m["id"]) or not re.fullmatch(r"\S+", m["version"]) or not re.fullmatch(r"[0-9a-f]{64}", m["sha256"]):
            sys.exit(f"bad entry in trusted-mods.toml: {m}")
        print("[[trusted]]")
        for k in ("id", "version", "sha256"):
            print(f"{k} = {json.dumps(m[k])}")
        print()


def main():
    if sys.argv[1] == "--approved":
        return approved()
    for folder in sorted(pathlib.Path(sys.argv[1]).iterdir()):
        if folder.name != "netplay":
            print(folder.name, tomllib.loads((folder / "mod.toml").read_text())["version"], digest(folder)[0])


if __name__ == "__main__":
    main()
