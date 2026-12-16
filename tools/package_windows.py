"""Publish the Windows build and cumulative updates from the last full ZIP."""
import hashlib
import json
import msvcrt
import os
import re
import shutil
import subprocess
import sys
import tempfile
import zipfile
from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]
OUTPUT = ROOT / "Distribuire"
HISTORY = ROOT / "Actualizari" / "Windows"
BUILD = ROOT / "cmake-build-distribution"
GAME = "AISLE_0.exe"
VERSION = "versiune.json"
CATALOG = "updates.json"
PACKAGE = re.compile(r"AISLE_0-v([0-9]{4,})-(?:complet|update-de-la-v[0-9]{4,})\.zip")


def release_archives(folder):
    for path in folder.glob("AISLE_0-v*.zip"):
        match = PACKAGE.fullmatch(path.name)
        if match and path.is_file() and not path.is_symlink():
            yield int(match[1]), path


def archive_previous(folder, catalog):
    """Keep only the full package and current patch in the live feed."""
    active = {catalog[key]["name"] for key in ("full", "patch") if key in catalog}
    archive = folder.parent / "Arhiva" / "Windows"
    for version, path in release_archives(folder):
        if version >= catalog["version"] or path.name in active:
            continue
        target = archive / path.name
        try:
            archive.mkdir(parents=True, exist_ok=True)
            if archive.resolve() != folder.parent.resolve() / "Arhiva" / "Windows":
                raise OSError("Destinatia arhivei a fost redirectionata.")
            if target.exists():
                raise FileExistsError(f"Exista deja {target}")
            path.rename(target)
        except OSError as exc:
            print(f"Am pastrat {path.name} in Windows. Arhivare nereusita: {exc}")


def digest(path):
    with path.open("rb") as stream:
        return hashlib.file_digest(stream, "sha256").hexdigest()


def release_files(executable):
    files = {GAME: executable}
    for folder in ("models", "shaders", "skybox"):
        for path in sorted((ROOT / folder).rglob("*")):
            if path.is_file() and path.suffix.lower() not in {".sav", ".cfg", ".tmp"}:
                files[path.relative_to(ROOT).as_posix()] = path
    return files


def next_release(previous, hashes):
    number = previous["version"] + 1
    old = previous["files"]
    # An overlay ZIP cannot remove obsolete resources. Start a fresh base
    # when a file disappears, including when it has been renamed.
    if not old or old.keys() - hashes.keys():
        return dict(version=number, base=number, changed=[], files=hashes)
    # Include files reverted since the base, so any intermediate version
    # can also upgrade directly to the latest one.
    changed = set(previous["changed"])
    changed.update(name for name, value in hashes.items() if old.get(name) != value)
    return dict(version=number, base=previous["base"], changed=sorted(changed), files=hashes)


def write_catalog(history, release, latest):
    """Keep the original base ZIP and the latest cumulative update together."""
    def describe(path):
        with zipfile.ZipFile(path) as archive:
            size = sum(item.file_size for item in archive.infolist())
        return dict(name=path.name, bytes=path.stat().st_size, extracted=size, sha256=digest(path))

    base = release["base"]
    catalog = dict(version=release["version"], base=base,
                   full=describe(history / f"AISLE_0-v{base:04d}-complet.zip"))
    if release["version"] != base:
        catalog["patch"] = describe(history / latest)
    temp = history / (CATALOG + ".tmp")
    temp.write_text(json.dumps(catalog, indent=2), encoding="utf-8")
    temp.replace(history / CATALOG)
    archive_previous(history, catalog)


def build_setup():
    framework = Path(os.environ["SystemRoot"]) / "Microsoft.NET/Framework64/v4.0.30319"
    compiler = [framework / "csc.exe", "/nologo", "/target:winexe", "/platform:x64",
                "/optimize+", "/codepage:65001", "/reference:System.Xaml.dll,System.Windows.Forms.dll,"
                "System.Net.Http.dll,System.IO.Compression.dll,System.IO.Compression.FileSystem.dll,"
                "System.Web.Extensions.dll,Microsoft.CSharp.dll"]
    for lib in ("PresentationCore", "PresentationFramework", "WindowsBase"):
        compiler.append(f"/reference:{framework / 'WPF' / (lib + '.dll')}")
    compiler += [r"/resource:Installer\Window.xaml,Window.xaml", r"/resource:Installer\Night.jpg,Night.jpg"]
    sources = [ROOT / "Installer" / "Setup.cs", ROOT / "Installer" / "Packages.cs"]
    helper = BUILD / "Maintenance.exe"
    subprocess.run([*compiler, f"/out:{helper}", *sources], cwd=ROOT, check=True)
    catalog = HISTORY / CATALOG
    meta = json.loads(catalog.read_text(encoding="utf-8"))
    resources = [helper, catalog] + [HISTORY / meta[k]["name"] for k in ("full", "patch") if k in meta]
    feed = ROOT / "Installer" / "updates.txt"
    if feed.is_file():
        if not feed.read_text(encoding="utf-8-sig").strip().startswith("https://"):
            raise ValueError("Installer/updates.txt trebuie sa contina adresa HTTPS a catalogului.")
        resources.append(feed)
    setup = BUILD / "AISLE_0_Setup.exe"
    subprocess.run([*compiler, f"/out:{setup}", *[f"/resource:{p},{p.name}" for p in resources],
                    *sources], cwd=ROOT, check=True)
    setup.replace(OUTPUT / setup.name)
    print(f"Installer Windows: {OUTPUT / setup.name}")
    print(f"Actualizari Windows v{meta['version']:04d}: {HISTORY}")


def publish(executable, *, full_build=False):
    history = HISTORY
    OUTPUT.mkdir(exist_ok=True)
    history.mkdir(parents=True, exist_ok=True)
    archives = sorted(release_archives(history))
    previous = dict(version=0, files={})
    if archives:
        with zipfile.ZipFile(archives[-1][1]) as archive:
            previous = json.loads(archive.read(VERSION))
    sources = release_files(executable)
    hashes = {name: digest(path) for name, path in sources.items()}
    current = BUILD / "Windows"
    unchanged = not full_build and previous["files"] == hashes
    baseline = dict(version=previous["version"], files={}) if full_build else previous
    release = previous if unchanged else next_release(baseline, hashes)
    version, base = release["version"], release["base"]
    full = version == base
    kind = "complet" if full else f"update-de-la-v{base:04d}"
    filename = f"AISLE_0-v{version:04d}-{kind}.zip"
    if unchanged and (current / VERSION).is_file() and all(
        (current / name).is_file() and digest(current / name) == value
        for name, value in hashes.items()
    ):
        write_catalog(history, release, filename)
        print(f"Jocul este deja la zi. Ultima arhiva: {history / filename}")
        return

    with tempfile.TemporaryDirectory(dir=BUILD) as tmp:
        stage = Path(tmp)
        for name, source in sources.items():
            path = stage / name
            path.parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(source, path)
            if digest(path) != hashes[name]:
                raise RuntimeError(f"Fisier modificat in timpul copierii: {name}")
        (stage / VERSION).write_text(json.dumps(release, indent=2), encoding="utf-8")
        print("Verific pornirea jocului si cadrele turului...", flush=True)
        subprocess.run([stage / GAME, "--smoke-test"], cwd=stage, check=True,
                       stdout=subprocess.DEVNULL, timeout=180)
        if not unchanged:
            paths = sorted(sources) if full else release["changed"]
            with zipfile.ZipFile(stage / filename, "w", zipfile.ZIP_DEFLATED) as archive:
                for name in [*paths, VERSION]:
                    archive.write(stage / name, name)
            with zipfile.ZipFile(stage / filename) as archive:
                if archive.testzip() is not None:
                    raise RuntimeError("Verificarea arhivei a esuat.")

        # Publish only after the staging build passed. Keep the last ZIP
        # authoritative until all local files have been refreshed.
        current.mkdir(exist_ok=True)
        for name, value in hashes.items():
            target = current / name
            if target.is_file() and digest(target) == value:
                continue
            target.parent.mkdir(parents=True, exist_ok=True)
            (stage / name).replace(target)
        for name in previous["files"].keys() - hashes.keys():
            target = current / name
            if (target.resolve().is_relative_to(current.resolve()) and target.is_file()
                    and digest(target) == previous["files"][name]):
                target.unlink()
        (stage / VERSION).replace(current / VERSION)
        if not unchanged:
            (stage / filename).rename(history / filename)
        write_catalog(history, release, filename)
    print(f"Ultima arhiva: {history / filename}")


if __name__ == "__main__":
    executable = Path(sys.argv[1]).resolve(strict=True)
    with (executable.parent / "publish.lock").open("w+b") as lock:
        try:
            msvcrt.locking(lock.fileno(), msvcrt.LK_NBLCK, 1)
        except OSError:
            sys.exit("Alta actualizare este deja in curs.")
        publish(executable, full_build="--full" in sys.argv[2:])
        build_setup()
