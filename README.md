<p align="center">
  <img src="docs/media/cover.png" width="100%" alt="AISLE 0 · Night Shift · Alpha Demo for Windows and Linux">
</p>

<h3 align="center">Register 02 is closed. Why is the phone still ringing downstairs?</h3>

<p align="center">
  <a href="https://github.com/meradarius299/AISLE-0/releases/latest/download/AISLE_0_Setup.exe"><img src="docs/media/download.svg" width="43%" alt="Download the Windows x64 installer"></a>
  &nbsp;
  <a href="https://github.com/meradarius299/AISLE-0/releases/latest/download/AISLE_0_Setup_amd64.deb"><img src="docs/media/linux.svg" width="43%" alt="Download the Linux x86-64 installer for Ubuntu"></a>
</p>

<p align="center">
  <b>Alpha Demo · Linux v0004 · Windows v0003</b>　/　OpenGL 4.1　/　<a href="https://github.com/meradarius299/AISLE-0/releases/latest/download/AISLE_0-x86_64.AppImage"><b>Portable Linux AppImage ↓</b></a><br><br>
  <a href="#cinematic-tour">Video</a>　·　<a href="#screenshots">Screenshots</a>　·　<a href="#installation">Installation</a>　·　<a href="#controls">Controls</a>　·　<a href="https://github.com/meradarius299/AISLE-0/releases/latest">Release notes</a>
</p>

## Night shift

**AISLE 0** is a first-person horror game. Your shift starts across the road from a 24-hour convenience store. Close register 02, find keycard 013 and head through the staff door. A freight elevator is waiting on the other side.

Downstairs, you’ll need your flashlight to find the breaker panel. Batteries run out. Footsteps carry through the halls. Keep the torn receipts, and if you find Mara Vale’s badge, check your shift log before you clock out. **There are two ways to end the night.**

## Cinematic tour

<p align="center">
  <a href="https://github.com/meradarius299/AISLE-0/releases/download/v0003-alpha-demo/AISLE-0.mp4"><img src="docs/media/preview.webp" width="82%" alt="Animated in-game footage of the store entrance, freight elevator and basement phone"></a><br>
  <a href="https://github.com/meradarius299/AISLE-0/releases/download/v0003-alpha-demo/AISLE-0.mp4"><b>▶ Download the full video with sound</b></a>　·　00:32　·　720p　·　MP4
</p>

All eight shots were captured in the game engine. The music and sound effects come from AISLE 0. Press **F1** on the main menu to explore the tour yourself. Use **← / →** to switch scenes, **Space** to pause and **H** to hide the technical notes.

## Screenshots

| 01  ·  The crossing | 02  ·  Open all night |
|:---:|:---:|
| [![Cars at the crosswalk under streetlights](docs/media/crossing.jpg)](docs/media/crossing.jpg) | [![Store entrance at night](docs/media/store.jpg)](docs/media/store.jpg) |
| **03  ·  Aisle zero** | **04  ·  Freight 013** |
| [![A row of stocked shelves](docs/media/aisle.jpg)](docs/media/aisle.jpg) | [![The freight elevator past the staff door](docs/media/freight.jpg)](docs/media/freight.jpg) |
| **05  ·  The call** | **06  ·  The last record** |
| [![A wall phone caught in the flashlight beam](docs/media/call.jpg)](docs/media/call.jpg) | [![Gramophone next to a digital clock](docs/media/gramophone.jpg)](docs/media/gramophone.jpg) |
| **07  ·  Below the surface** | **08  ·  The landing** |
| [![A flooded brick chamber](docs/media/pool.jpg)](docs/media/pool.jpg) | [![Twin staircases in the mansion](docs/media/landing.jpg)](docs/media/landing.jpg) |

## Installation

Choose one download. Each includes the game and its assets. You’ll need an x86-64 computer and a graphics driver with OpenGL 4.1 support.

| Platform | Download | Size |
|---|---|---:|
| Windows x64 | [Windows installer · EXE](https://github.com/meradarius299/AISLE-0/releases/latest/download/AISLE_0_Setup.exe) | 197 MiB |
| Ubuntu 24.04 x86-64 | [Linux installer · DEB](https://github.com/meradarius299/AISLE-0/releases/latest/download/AISLE_0_Setup_amd64.deb) | 187 MiB |
| Linux x86-64 · glibc 2.38+ | [Portable AppImage](https://github.com/meradarius299/AISLE-0/releases/latest/download/AISLE_0-x86_64.AppImage) | 189 MiB |

### Windows

Open **AISLE_0_Setup.exe**, choose an empty folder and click **Install**. Allow about 670 MiB of free space in addition to the download. You can create a desktop shortcut and launch the game when you click **Finish**. The Alpha Demo installer is unsigned.

<p align="center"><img src="docs/media/setup.png" width="690" alt="Windows installer with destination folder and desktop shortcut options"></p>

### Ubuntu

Open **AISLE_0_Setup_amd64.deb** with your software installer or run this command from the download folder.

```bash
sudo apt install ./AISLE_0_Setup_amd64.deb
```

Find **AISLE 0** in the applications menu or run `aisle0` in a terminal. To uninstall, run `sudo apt remove aisle0`.

### Portable Linux

From the download folder, make the AppImage executable and launch it.

```bash
chmod +x AISLE_0-x86_64.AppImage
./AISLE_0-x86_64.AppImage
```

If FUSE is unavailable, run `./AISLE_0-x86_64.AppImage --appimage-extract-and-run`. Use a graphical desktop with X11 or XWayland.

## Updates

**Windows and Linux** check for updates when the game starts. If a newer build is available, the **Update available** window shows its version and download size.

- **Update** downloads the files, verifies their SHA-256 checksums, installs the update and starts the game.
- **Play current version** starts the installed build immediately. You can decide again next time.

<p align="center"><img src="docs/media/update.png" width="460" alt="Windows update prompt showing the new version, download size and option to keep playing"></p>

**Moving from Linux v0003?** Install the [v0004 or later DEB](https://github.com/meradarius299/AISLE-0/releases/latest/download/AISLE_0_Setup_amd64.deb) once, or replace your old [AppImage](https://github.com/meradarius299/AISLE-0/releases/latest/download/AISLE_0-x86_64.AppImage). The old launcher can only open the download page.

Linux updates work for both formats. They install per user in `$XDG_DATA_HOME/aisle0/builds` (normally `~/.local/share/aisle0/builds`). The original DEB or AppImage remains in place. Both launchers use the updated build without an administrator password. For the portable version, use Python 3.11 or newer with Tk or Zenity and trusted CA certificates. On Ubuntu, the DEB installs the required dependencies.

Both versions start offline if the check fails. For GitHub notifications, select **Watch → Custom → Releases** at the top of this repository.

## Controls

| Input | Action | Input | Action |
|---|---|---|---|
| **W A S D** · Mouse | Move and look | **E** · Left click | Interact or collect |
| **Shift** · **Ctrl** | Sprint or crouch | **F** · **R** | Toggle flashlight or replace batteries |
| **Space** | Jump | **Tab** · **J** | Inventory or shift log |
| **H** | Take medicine | **G** · Right click | Drop an item from inventory |
| **Esc** | Pause and settings | **F11** | Toggle fullscreen |

Save via **Esc → Settings**. Windows keeps player data in `%LOCALAPPDATA%\AISLE 0`. Linux uses `$XDG_DATA_HOME/aisle0`, which defaults to `~/.local/share/aisle0`.

---

**Alpha Demo** · Found a bug? [Open an issue](https://github.com/meradarius299/AISLE-0/issues/new) with your game version, operating system, graphics card and steps to reproduce it.

[Build and packaging guide](docs/BUILD.md) · [Audio credits](models/audio/sources.txt) · [Props and models](models/shift07/CREDITS_07.txt) · [Vehicles](models/traffic/Surse.txt) · [CC0 assets](models/convenience/License_Rgsdev.txt)
