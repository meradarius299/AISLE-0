<<<<<<< HEAD
# AISLE 0 · Build and packaging guide

For ready-to-play downloads, visit [GitHub Releases](https://github.com/meradarius299/AISLE-0/releases/latest).

## Windows x64

Install Visual Studio with **Desktop development with C++**, the Windows SDK, CMake 3.20 or newer and Ninja. The project includes GLFW, GLEW and GLM in `OpenGL_dev_libs`. Use a driver with OpenGL 4.1 support.

From the project root in **x64 Native Tools Command Prompt for VS**, run the following commands.
=======
# AISLE 0 · Building for Windows x64

To play, download the [Alpha Demo installer](https://github.com/meradarius299/AISLE-0/releases/latest/download/AISLE_0_Setup.exe). The steps below are for game development.

## Local Build

Use Visual Studio with **Desktop development with C++**, Windows SDK, CMake 3.20 or newer, and Ninja. The project includes the GLFW, GLEW, and GLM libraries in `OpenGL_dev_libs`. You need a graphics driver supporting OpenGL 4.1.

Run from the **x64 Native Tools Command Prompt for VS**, in the project root directory.
>>>>>>> origin/main

~~~bat
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
build\OpenGL_Project_Core.exe --smoke-test
build\OpenGL_Project_Core.exe
~~~

<<<<<<< HEAD
The smoke test creates a hidden window and renders the menu and cinematic tour. The development build reads assets from the project directory.

### Windows installer

Packaging uses Python 3.11 or newer, Visual Studio's CMake and Ninja tools, and the .NET Framework 4.x C# compiler.

1. Keep the current base ZIP and latest cumulative patch, if any, in `Actualizari\Windows`. On a new machine, download them from the latest release before packaging. Without this history, numbering starts again at v0001.
2. Run `Creeaza-update.cmd` to build the game and generate `Distribuire\AISLE_0_Setup.exe` and `Actualizari\Windows\updates.json`. To start a new full base after compilation, run `python tools\package_windows.py cmake-build-distribution\AISLE_0.exe --full`.
3. Install into an empty folder and test the result. Check the build number and the `full` and optional `patch` entries in the catalog.
4. Include the installer, catalog and every archive referenced by it in the draft release. Keep all filenames intact.

On startup, `Maintenance.exe` reads the [public catalog](https://github.com/meradarius299/AISLE-0/releases/latest/download/updates.json) configured in [Installer/updates.txt](../Installer/updates.txt). A higher version triggers a prompt. Updates on the same base use a cumulative patch. A new base requires the full ZIP. The installer verifies SHA-256 hashes before installation.

## Linux x86-64

The CMake target in this checkout builds the Windows game. Linux packaging starts from a trusted native AISLE 0 AppImage, such as the one in [v0003](https://github.com/meradarius299/AISLE-0/releases/download/v0003-alpha-demo/AISLE_0-x86_64.AppImage). It preserves the Linux executable, bundled libraries, notices and game assets. To ship gameplay changes, supply a new native Linux build.

Run on Ubuntu 24.04 with Python 3.11 or newer, `squashfs-tools` and `dpkg`. Give the input AppImage execute permission and keep the output directory separate from the input.

```bash
chmod +x ./AISLE_0-x86_64.AppImage
python3 tools/package_linux.py ./AISLE_0-x86_64.AppImage --version 3
cd Distribuire/Linux
./AISLE_0-x86_64.AppImage --smoke-test
sudo apt install ./AISLE_0_Setup_amd64.deb
aisle0 --smoke-test
sha256sum AISLE_0-x86_64.AppImage AISLE_0_Setup_amd64.deb linux-version.txt > SHA256SUMS-Linux.txt
```

The DEB installs the game under `/opt/aisle0`, a launcher in `/usr/bin` and a desktop entry. The portable AppImage uses the same launcher. Both read [linux-version.txt](https://github.com/meradarius299/AISLE-0/releases/latest/download/linux-version.txt) on normal startup if the desktop tools are available. Increment `--version` for newer Linux builds. Include both packages, the version file and the checksums in the draft release.

## Publishing updates

Publish as **Latest** only after testing downloads for both platforms. Keep both sets of assets in the new release even if only one platform changes. The launchers use stable URLs under `releases/latest/download/`.

For a fork, point [Installer/updates.txt](../Installer/updates.txt) and [Installer/AppRun](../Installer/AppRun) at your own release before packaging.
=======
The test starts the engine in a hidden window and renders the menu and frames from the eight tour scenes. The local build reads assets from the project directory.

## Installer and New Releases

The distribution script uses Python 3.11 or newer, the CMake and Ninja tools from Visual Studio, and the C# compiler from .NET Framework 4.x.

1. For an update, keep the base archive and the latest cumulative patch (if any) in `Actualizari\Windows`. On a new machine, download these archives from the [latest release](https://github.com/meradarius299/AISLE-0/releases/latest) before building. Without local history, versioning restarts from v0001.
2. Run `Creeaza-update.cmd`. The script builds the game, checks for changes, and generates `Distribuire\AISLE_0_Setup.exe` and the `Actualizari\Windows\updates.json` catalog. For a new full base, run `python tools\package_windows.py cmake-build-distribution\AISLE_0.exe --full` after building.
3. Test the installer in an empty folder. Verify the version number in the catalog and the files listed under `full` and, if present, under `patch`.
4. Upload the installer, the catalog, and **all** archives referenced by the catalog (including the base used by the patch) to a GitHub Releases draft. Keep the original filenames. Publish the release as **Latest** after all uploads are complete.

On startup, `Maintenance.exe` reads the [public catalog](https://github.com/meradarius299/AISLE-0/releases/latest/download/updates.json) configured in [Installer/updates.txt](../Installer/updates.txt). A higher version triggers the update notification. A cumulative patch is sufficient for an installation on the same base. Changing the base requires downloading the full archive. The installer verifies SHA-256 checksums before installation.

If you distribute a derived version (fork), configure the URL of your own catalog in `Installer/updates.txt` before creating the installer.
>>>>>>> origin/main
