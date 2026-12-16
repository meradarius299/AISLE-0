"""Package a trusted AISLE 0 Linux build for portable and desktop use."""
import argparse
import fcntl
import json
import os
from pathlib import Path
import shutil
import subprocess
import tempfile
from build_linux import compile_game
from linux_feed import MANIFEST, archive, digest, prepare


ROOT = Path(__file__).resolve().parents[1]


def build(image, version, output, history, compile_sources, full):
    offset = int(subprocess.check_output([image, "--appimage-offset"], timeout=10))
    if not 0 < offset < image.stat().st_size:
        raise ValueError("Invalid AppImage runtime size")
    output.mkdir(exist_ok=True, parents=True)
    with tempfile.TemporaryDirectory() as work:
        work = Path(work)
        package = work / "package"
        game = package / "opt/aisle0"
        game.parent.mkdir(parents=True)
        subprocess.run(["unsquashfs", "-no-progress", "-offset", str(offset),
                        "-dest", game, image], check=True)
        if compile_sources:
            print("Building the Linux game from source...", flush=True)
            compile_game(game, work)
        for path in game.rglob("*"):
            if path.name.lower().endswith((".sav", ".cfg", ".tmp", ".bak")):
                raise ValueError(f"Unwanted player data or temporary file: {path.name}")
            if path.is_symlink() and not path.resolve().is_relative_to(game):
                raise ValueError(f"External symlink: {path.name}")
        if not (game / "usr/bin/aisle0").is_file():
            raise ValueError("Missing Linux executable")

        shutil.copyfile(ROOT / "Installer/AppRun", game / "AppRun")
        (game / "AppRun").chmod(0o755)
        credits = Path("models/traffic/Surse.txt")
        shutil.copyfile(ROOT / credits, game / credits)
        shutil.copyfile(ROOT / "Installer/linux_update.py", game / "linux_update.py")
        previous = dict(version=3)
        if (history / MANIFEST).exists():
            previous = json.loads((history / MANIFEST).read_bytes())
        else:
            for path in (game / "linux-version.txt", output / "linux-version.txt"):
                if path.exists():
                    previous["version"] = max(previous["version"], int(path.read_text()))
        manifest = prepare(game, previous, version, full)
        if manifest is None:
            print(f"Linux v{previous['version']:04d} is up to date.")
            return
        version = manifest["version"]
        for path in game.rglob("*"):
            if path.is_dir() and not path.is_symlink():
                path.chmod(0o755)
            if path.is_file() and not path.is_symlink():
                path.chmod(0o755 if path in (game / "AppRun", game / "usr/bin/aisle0") else 0o644)

        print(f"Checking Linux v{version:04d} and the cinematic tour...", flush=True)
        subprocess.run([game / "AppRun", "--smoke-test"], cwd=game, check=True, timeout=240,
                       env=dict(os.environ, XDG_DATA_HOME=str(work / "test-profile")),
                       stdout=subprocess.DEVNULL)
        catalog = archive(game, manifest, work, history)
        portable = work / "AISLE_0-x86_64.AppImage"
        subprocess.run(["mksquashfs", game, portable, "-offset", str(offset), "-noappend",
                        "-no-progress", "-all-root", "-no-xattrs", "-b", "1M",
                        "-comp", "zstd", "-processors", "4"], check=True)
        # -noappend truncates the file, so fill the reserved prefix last.
        with image.open("rb") as source, portable.open("r+b") as target:
            target.write(source.read(offset))
        portable.chmod(0o755)
        if int(subprocess.check_output([portable, "--appimage-offset"], timeout=10)) != offset:
            raise RuntimeError("The rebuilt AppImage has an invalid runtime")

        desktop = package / "usr/share/applications/aisle0.desktop"
        icon = package / "usr/share/icons/hicolor/scalable/apps/aisle0.svg"
        for dest in (desktop, icon):
            dest.parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(game / dest.name, dest)
        (package / "usr/bin").mkdir()
        (package / "usr/bin/aisle0").symlink_to("../../opt/aisle0/AppRun")
        size = int(subprocess.check_output(["du", "-sk", package]).split()[0])
        (package / "DEBIAN").mkdir()
        (package / "DEBIAN/control").write_text(f"""Package: aisle0
Version: 0.{version}~alpha-1
Architecture: amd64
Section: games
Priority: optional
Maintainer: meradarius299 <120124905+meradarius299@users.noreply.github.com>
Homepage: https://github.com/meradarius299/AISLE-0
Installed-Size: {size}
Depends: libc6 (>= 2.38), libgl1, libx11-6, libx11-xcb1, libxfixes3, libxrender1, libxcb1, libapparmor1, libdbus-1-3, libdrm2, libgbm1, libsystemd0, libwayland-client0, libwayland-cursor0, libwayland-egl1,
 python3 (>= 3.11), python3-tk, ca-certificates
Description: AISLE 0 - Night Shift (Alpha Demo)
 A first-person horror game set in a convenience store after dark.
 Requires an OpenGL 4.1 desktop.
""")
        deb = work / "AISLE_0_Setup_amd64.deb"
        subprocess.run(["dpkg-deb", "--root-owner-group", "-Zzstd", "-z10",
                        "--build", package, deb], check=True)
        files = [portable, deb, game / "linux-version.txt", work / "linux-updates.json"]
        files += [work / catalog[k]["name"] for k in ("full", "patch") if k in catalog]
        checks = work / "SHA256SUMS-Linux.txt"
        checks.write_text("".join(f"{digest(f)}  {f.name}\n" for f in files))
        for file in [*files, checks]:
            temp = output / (file.name + ".tmp")
            shutil.copy2(file, temp)
            temp.replace(output / file.name)
            if file.suffix == ".zip" and not (history / file.name).exists():
                shutil.copyfile(file, history / file.name)
        for stale in output.glob("AISLE_0-linux-v*-from-v*.zip"):
            if stale.name not in {f.name for f in files} and (history / stale.name).exists():
                stale.unlink()
        shutil.copyfile(work / "linux-updates.json", history / "linux-updates.json")
        shutil.copyfile(game / MANIFEST, history / (MANIFEST + ".tmp"))
        (history / (MANIFEST + ".tmp")).replace(history / MANIFEST)
        print(f"Linux v{version:04d} ready. Publish the files listed in {output / checks.name} and the checksum file.")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("appimage", type=Path, nargs="?")
    parser.add_argument("--version", type=int)
    parser.add_argument("--compile", action="store_true", help="Build current C++ sources and refresh assets")
    parser.add_argument("--full", action="store_true", help="Start a new full Linux base")
    parser.add_argument("--history", type=Path, default=ROOT / "Actualizari/Linux")
    parser.add_argument("--output", type=Path, default=ROOT / "Distribuire/Linux")
    args = parser.parse_args()
    if args.version is not None and args.version < 1:
        parser.error("Build number must be positive")
    image = args.appimage or ROOT / "Distribuire/AISLE_0-x86_64.AppImage"
    if not args.appimage and not image.exists():
        image = args.output / image.name
    args.history.mkdir(exist_ok=True, parents=True)
    with (args.history / ".lock").open("a") as lock:
        fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
        build(image.resolve(strict=True), args.version, args.output, args.history, args.compile, args.full)
