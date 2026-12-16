"""Produce a complete Linux base and a cumulative patch for that base."""
import hashlib
import json
from pathlib import Path
import shutil
import sys
import zipfile

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "Installer"))
from linux_update import MANIFEST, safe_name


def digest(path):
    with path.open("rb") as stream:
        return hashlib.file_digest(stream, "sha256").hexdigest()


def prepare(game, previous, version=None, full=False):
    files = {}
    for path in sorted(game.rglob("*")):
        if path.is_symlink() or not path.is_file():
            continue
        name = path.relative_to(game).as_posix()
        if name in ("AppRun", "aisle0.desktop", "aisle0.svg", MANIFEST, "linux-version.txt"):
            continue
        if not safe_name(name):
            raise ValueError(f"Unexpected game file: {name}")
        files[name] = digest(path)
    old = previous.get("files", {})
    if not version and not full and files == old:
        return None
    version = version or previous["version"] + 1
    if version <= previous["version"]:
        raise ValueError("The Linux build number must increase.")
    reset = full or not old or old.keys() - files.keys()
    base = version if reset else previous["base"]
    # Keep reverted files too, so any intermediate build can apply this patch.
    changed = set() if reset else set(previous["changed"])
    if not reset:
        changed.update(name for name, value in files.items() if old.get(name) != value)
    manifest = dict(version=version, base=base, files=files, changed=sorted(changed))
    (game / "linux-version.txt").write_text(f"{version:04d}\n")
    (game / MANIFEST).write_text(json.dumps(manifest))
    return manifest


def archive(game, manifest, work, history):
    number, base = manifest["version"], manifest["base"]
    kind = "full" if number == base else f"from-v{base:04d}"
    path = work / f"AISLE_0-linux-v{number:04d}-{kind}.zip"
    names = manifest["files"] if number == base else manifest["changed"]
    with zipfile.ZipFile(path, "w", zipfile.ZIP_DEFLATED) as out:
        for name in [*names, "linux-version.txt", MANIFEST]:
            out.write(game / name, name)
    with zipfile.ZipFile(path) as check:
        if check.testzip():
            raise ValueError("Linux archive verification failed")
    info = dict(name=path.name, bytes=path.stat().st_size, sha256=digest(path))
    size = sum((game / name).stat().st_size for name in manifest["files"])
    catalog = dict(version=number, base=base, installed_bytes=size)
    if number == base:
        catalog["full"] = info
    else:
        catalog["full"] = json.loads((history / "linux-updates.json").read_bytes())["full"]
        catalog["patch"] = info
        original = history / catalog["full"]["name"]
        if digest(original) != catalog["full"]["sha256"]:
            raise ValueError("Wrong Linux base archive. Restore it or use --full.")
        shutil.copyfile(original, work / original.name)
    (work / "linux-updates.json").write_text(json.dumps(catalog, indent=2))
    return catalog
