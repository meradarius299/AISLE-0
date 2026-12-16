# AISLE 0 · Building for Windows x64

To play, download the [Alpha Demo installer](https://github.com/meradarius299/AISLE-0/releases/latest/download/AISLE_0_Setup.exe). The steps below are for game development.

## Local Build

Use Visual Studio with **Desktop development with C++**, Windows SDK, CMake 3.20 or newer, and Ninja. The project includes the GLFW, GLEW, and GLM libraries in `OpenGL_dev_libs`. You need a graphics driver supporting OpenGL 4.1.

Run from the **x64 Native Tools Command Prompt for VS**, in the project root directory.

~~~bat
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
build\OpenGL_Project_Core.exe --smoke-test
build\OpenGL_Project_Core.exe
~~~

The test starts the engine in a hidden window and renders the menu and frames from the eight tour scenes. The local build reads assets from the project directory.

## Installer and New Releases

The distribution script uses Python 3.11 or newer, the CMake and Ninja tools from Visual Studio, and the C# compiler from .NET Framework 4.x.

1. For an update, keep the base archive and the latest cumulative patch (if any) in `Actualizari\Windows`. On a new machine, download these archives from the [latest release](https://github.com/meradarius299/AISLE-0/releases/latest) before building. Without local history, versioning restarts from v0001.
2. Run `Creeaza-update.cmd`. The script builds the game, checks for changes, and generates `Distribuire\AISLE_0_Setup.exe` and the `Actualizari\Windows\updates.json` catalog. For a new full base, run `python tools\package_windows.py cmake-build-distribution\AISLE_0.exe --full` after building.
3. Test the installer in an empty folder. Verify the version number in the catalog and the files listed under `full` and, if present, under `patch`.
4. Upload the installer, the catalog, and **all** archives referenced by the catalog (including the base used by the patch) to a GitHub Releases draft. Keep the original filenames. Publish the release as **Latest** after all uploads are complete.

On startup, `Maintenance.exe` reads the [public catalog](https://github.com/meradarius299/AISLE-0/releases/latest/download/updates.json) configured in [Installer/updates.txt](../Installer/updates.txt). A higher version triggers the update notification. A cumulative patch is sufficient for an installation on the same base. Changing the base requires downloading the full archive. The installer verifies SHA-256 checksums before installation.

If you distribute a derived version (fork), configure the URL of your own catalog in `Installer/updates.txt` before creating the installer.
