"""Package a trusted AISLE 0 Linux build for portable and desktop use."""
import argparse
from pathlib import Path
import shutil
import subprocess
import tempfile


ROOT = Path(__file__).resolve().parents[1]


def build(image, version, output):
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
        (game / "linux-version.txt").write_text(f"{version:04d}\n")
        for path in game.rglob("*"):
            if path.is_file() and not path.is_symlink():
                path.chmod(0o755 if path in (game / "AppRun", game / "usr/bin/aisle0") else 0o644)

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
Depends: libc6 (>= 2.38), libgl1, libx11-6, libx11-xcb1, libxfixes3, libxrender1, libxcb1, libapparmor1, libdbus-1-3, libdrm2, libgbm1, libsystemd0, libwayland-client0, libwayland-cursor0, libwayland-egl1
Recommends: curl, zenity, xdg-utils, ca-certificates
Description: AISLE 0 - Night Shift (Alpha Demo)
 A first-person horror game set in a convenience store after dark.
 Requires an OpenGL 4.1 desktop.
""")
        deb = work / "AISLE_0_Setup_amd64.deb"
        subprocess.run(["dpkg-deb", "--root-owner-group", "-Zzstd", "-z10",
                        "--build", package, deb], check=True)
        for file in (portable, deb, game / "linux-version.txt"):
            shutil.copy2(file, output / file.name)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("appimage", type=Path)
    parser.add_argument("--version", type=int, required=True)
    parser.add_argument("--output", type=Path, default=ROOT / "Distribuire/Linux")
    args = parser.parse_args()
    if args.version < 1:
        parser.error("Build number must be positive")
    build(args.appimage.resolve(strict=True), args.version, args.output)
