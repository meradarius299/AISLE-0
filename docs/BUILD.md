# AISLE 0 · Build and packaging guide


To play, download the [Alpha Demo installer](https://github.com/meradarius299/AISLE-0/releases/latest/download/AISLE_0_Setup.exe). The steps below are for game development.

## Windows x64 - Local Build

Use Visual Studio with **Desktop development with C++**, Windows SDK, CMake 3.20 or newer, and Ninja. The project includes the GLFW, GLEW, and GLM libraries in `OpenGL_dev_libs`. You need a graphics driver supporting OpenGL 4.1.

Run from the **x64 Native Tools Command Prompt for VS**, in the project root directory.

~~~bat
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
build\OpenGL_Project_Core.exe --smoke-test
build\OpenGL_Project_Core.exe
~~~

The test starts the engine in a hidden window and renders the menu and frames from the eight tour scenes. The local build reads assets from the project directory.

## Windows Installer and New Releases

The distribution script uses Python 3.11 or newer, the CMake and Ninja tools from Visual Studio, and the C# compiler from .NET Framework 4.x.

1. For an update, keep the base archive and the latest cumulative patch (if any) in `Actualizari\Windows`. On a new machine, download these archives from the [latest release](https://github.com/meradarius299/AISLE-0/releases/latest) before building. Without local history, versioning restarts from v0001.
2. Run `Creeaza-update.cmd`. The script builds the game, checks for changes, and generates `Distribuire\AISLE_0_Setup.exe` and the `Actualizari\Windows\updates.json` catalog. For a new full base, run `python tools\package_windows.py cmake-build-distribution\AISLE_0.exe --full` after building.
3. Test the installer in an empty folder. Verify the version number in the catalog and the files listed under `full` and, if present, under `patch`.
4. Upload the installer, the catalog, and **all** archives referenced by the catalog (including the base used by the patch) to a GitHub Releases draft. Keep the original filenames. Publish the release as **Latest** after all uploads are complete.

On startup, `Maintenance.exe` reads the [public catalog](https://github.com/meradarius299/AISLE-0/releases/latest/download/updates.json) configured in [Installer/updates.txt](../Installer/updates.txt). A higher version triggers the update notification. A cumulative patch is sufficient for an installation on the same base. Changing the base requires downloading the full archive. The installer verifies SHA-256 checksums before installation.

If you distribute a derived version (fork), configure the URL of your own catalog in `Installer/updates.txt` before creating the installer.

## Linux x86-64

### Build a Linux update

On Windows, run **`Creeaza-update-linux.cmd`** with Ubuntu 24.04 installed in WSL 2. On Ubuntu, run **`./Creeaza-update-linux.sh`** from the project root. Both commands recompile the C++ game and package the current assets. They keep the AppImage runtime, libraries and notices from the supplied Linux build.

Use Ubuntu 24.04 x86-64 with a graphical session or WSLg and OpenGL 4.1. Install the build tools once.

```bash
sudo apt install g++ python3 python3-tk squashfs-tools dpkg libfaudio-dev libglew-dev libglfw3-dev
```

If development headers are missing, the builder uses `apt-get download` to unpack headers privately for the duration of the build.

1. On a fresh checkout, place a trusted [Linux AppImage](https://github.com/meradarius299/AISLE-0/releases/latest/download/AISLE_0-x86_64.AppImage) at `Distribuire/AISLE_0-x86_64.AppImage` and give it execute permission. An existing `Distribuire/Linux/AISLE_0-x86_64.AppImage` also works. To use a different template, pass its path to the script.
2. Keep `Actualizari/Linux` between builds. It stores the manifest, catalog and ZIP history. With no history, the builder starts a new base above the template version. Use the latest template when starting fresh. Use `--full` to force a new base or `--version N` to choose a higher version.
3. Run the script. It compares SHA-256 hashes, skips unchanged builds, and tests startup and the cinematic tour before writing packages. Deleting a file creates a new base. Other updates accumulate changes since the base, including files reverted after an earlier patch.
4. Run `python3 tests/test_linux_updates.py -v` and `(cd Distribuire/Linux && sha256sum -c SHA256SUMS-Linux.txt)`. Test both the AppImage and the DEB before publishing.
5. Upload **`SHA256SUMS-Linux.txt` and each file it lists** from `Distribuire/Linux`. Include the DEB, AppImage, `linux-version.txt` for older launchers, `linux-updates.json`, the full Linux ZIP and the cumulative patch when present.

### How Linux updates work

The DEB installs under `/opt/aisle0` with a launcher in `/usr/bin` and an applications menu entry. The portable AppImage uses the same [launcher](../Installer/AppRun). Both read the [Linux catalog](https://github.com/meradarius299/AISLE-0/releases/latest/download/linux-updates.json) at normal startup. The updater uses Python 3.11+ with Tk or Zenity. It skips checks for `--smoke-test`.

**Update** fetches a cumulative patch on the same base or the full base plus any patch when the base changes. It verifies the downloads, stages files separately, checks each file and atomically switches the active build. **Play current version** skips the download. Player profiles stay separate from the updates in `~/.local/share/aisle0/builds` or the equivalent XDG data directory. Each user updates independently. The DEB package version and original AppImage remain unchanged.

## Publishing updates

Publish as **Latest** only after testing downloads for both platforms. Keep both sets of assets in the new release even if only one platform changes. The launchers use stable URLs under `releases/latest/download/`.

For a fork, point [Installer/updates.txt](../Installer/updates.txt) and [Installer/linux_update.py](../Installer/linux_update.py) at your own release before packaging.
