"""Optional AISLE 0 Linux updater. Exit 0 only after activating a new build."""
import fcntl
import hashlib
import json
import os
from pathlib import Path
import queue
import re
import shutil
import subprocess
import tempfile
import threading
import urllib.request
import zipfile


FEED = "https://github.com/meradarius299/AISLE-0/releases/latest/download/"
MANIFEST = "linux-manifest.json"
LIMIT = 8 * 1024**3


def require(condition):
    if not condition:
        raise ValueError("Invalid Linux update package")


def plan(catalog, installed):
    version, base = catalog["version"], catalog["base"]
    require(type(version) is int and type(base) is int and 0 < base <= version)
    if version <= installed["version"]:
        return []
    items = [] if installed["base"] == base else [catalog["full"]]
    if version > base:
        items.append(catalog["patch"])
    for item in items:
        require(re.fullmatch(r"AISLE_0-linux-v[0-9]+-(full|from-v[0-9]+)\.zip", item["name"])
                and re.fullmatch("[a-f0-9]{64}", item["sha256"])
                and 0 < item["bytes"] <= LIMIT)
    return items


def fetch(name, timeout):
    response = urllib.request.urlopen(FEED + name, timeout=timeout)
    require(response.url.startswith("https://"))
    return response


def download(item, path, progress):
    digest = hashlib.sha256()
    total = 0
    with fetch(item["name"], 25) as source, path.open("wb") as target:
        for data in iter(lambda: source.read(256 * 1024), b""):
            total += len(data)
            require(total <= item["bytes"])
            digest.update(data)
            target.write(data)
            progress(total)
    require(total == item["bytes"] and digest.hexdigest() == item["sha256"])


def stage_build(current, stage, packages, catalog, progress):
    # Overlay the verified base and patch in order. Never extract arbitrary paths.
    for path in packages:
        with zipfile.ZipFile(path) as archive:
            require(sum(i.file_size for i in archive.infolist()) <= LIMIT)
            require(archive.getinfo(MANIFEST).file_size <= 4 * 1024**2)
            manifest = json.loads(archive.read(MANIFEST))
            for entry in archive.infolist():
                name = entry.filename
                if name == MANIFEST:
                    continue
                require((name == "linux-version.txt" or name in manifest["files"]) and safe_name(name))
                dest = stage / name
                dest.parent.mkdir(parents=True, exist_ok=True)
                with archive.open(entry) as source, dest.open("wb") as target:
                    shutil.copyfileobj(source, target)
    require(manifest["version"] == catalog["version"] and manifest["base"] == catalog["base"])
    files = manifest["files"]
    require({"usr/bin/aisle0", "linux_update.py"} <= files.keys())
    for index, (name, expected) in enumerate(files.items()):
        require(safe_name(name))
        target = stage / name
        if not target.exists():
            target.parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(current / name, target)
        with target.open("rb") as stream:
            require(hashlib.file_digest(stream, "sha256").hexdigest() == expected)
        progress(0.75 + 0.24 * (index + 1) / len(files))
    require(int((stage / "linux-version.txt").read_text()) == manifest["version"])
    (stage / "usr/bin/aisle0").chmod(0o755)
    (stage / MANIFEST).write_text(json.dumps(manifest))


def safe_name(name):
    return (re.fullmatch(r"(linux-version\.txt|linux_update\.py|usr/bin/aisle0|"
                         r"(models|shaders|skybox|usr/lib|usr/share/doc)/[a-zA-Z0-9_+./ -]+)", name)
            and all(part not in ("", ".", "..") for part in name.split("/"))
            and not name.lower().endswith((".sav", ".cfg")))


def install(current, builds, catalog, items, progress):
    size = sum(item["bytes"] for item in items)
    if shutil.disk_usage(builds).free < size + catalog["installed_bytes"]:
        raise OSError("Not enough disk space")
    with tempfile.TemporaryDirectory(dir=builds) as work:
        work = Path(work)
        stage = work / "game"
        stage.mkdir()
        done = 0
        paths = []
        for item in items:
            paths.append(work / item["name"])
            download(item, paths[-1], lambda n: progress(.75 * (done + n) / size))
            done += item["bytes"]
        stage_build(current, stage, paths, catalog, progress)
        # Switch only once the entire new tree is present and verified.
        new = builds / ("v%04d-" % catalog["version"] + work.name)
        stage.rename(new)
        (work / "current").symlink_to(new.name)
        (work / "current").replace(builds / "current")
        # Retain the previous build for a game already running in another session.
        for old in builds.glob("v*-tmp*"):
            if old not in (current, new) and (old / MANIFEST).is_file() and not old.is_symlink():
                shutil.rmtree(old, ignore_errors=True)


def zenity_prompt(version, latest, size, action):
    """Keep the original Linux dialog available on desktops without Tk."""
    title = f"--title=AISLE 0 · v{version:04d}"
    question = (f"Update available\n\nv{latest:04d} is ready to install ({size / 1048576:.1f} MB)."
                "\nUpdate now or keep playing your current version.")
    if subprocess.run(["zenity", "--question", title, "--text=" + question,
                       "--ok-label=Update", "--cancel-label=Play current version"]).returncode:
        return False
    with subprocess.Popen(["zenity", "--progress", title, "--text=Updating AISLE 0",
                           "--auto-close", "--percentage=0"], stdin=subprocess.PIPE, text=True) as bar:
        def progress(value):
            if bar.poll() is not None:
                raise InterruptedError()
            print(int(value * 100), file=bar.stdin, flush=True)
        try:
            action(progress)
        except (BrokenPipeError, InterruptedError):
            return False
        except Exception:
            bar.terminate()
            subprocess.run(["zenity", "--error", title, "--text=Update interrupted. Starting the current version."])
            return False
        try:
            print(100, file=bar.stdin, flush=True)
        except BrokenPipeError:
            pass
        return True


def prompt(version, latest, size, action):
    import tkinter as tk

    bg, white, gold, mint = "#12191c", "#f6f4ea", "#ffba4a", "#7cdbca"
    window = tk.Tk()
    window.title("AISLE 0 Update")
    window.configure(bg=bg, padx=28, pady=25)
    window.resizable(False, False)
    messages = queue.Queue()
    cancel = threading.Event()
    busy = success = False

    def label(text, color, points, weight="normal"):
        widget = tk.Label(window, text=text, fg=color, bg=bg, anchor="w", justify="left",
                          font=("Sans", points, weight))
        widget.pack(fill="x", pady=4)
        return widget

    label(f"AISLE 0    /    v{version:04d}", mint, 10, "bold")
    title = label("Update available", white, 19, "bold")
    info = label(f"v{latest:04d} is ready to install ({size / 1048576:.1f} MB).\n"
                 "Update now or keep playing your current version.", "#bdcacd", 11)
    bar = tk.Canvas(window, bg=bg, width=450, height=6, highlightthickness=0)
    bar.pack(fill="x", pady=17)
    buttons = tk.Frame(window, bg=bg)
    buttons.pack(fill="x")

    def close(*_):
        if busy:
            cancel.set()
            info.config(text="Cancelling update…")
        else:
            window.destroy()

    def progress(value):
        if cancel.is_set():
            raise InterruptedError()
        messages.put(value)

    def worker():
        try:
            action(progress)
        except Exception as error:
            messages.put(error)
        else:
            messages.put("done")

    def poll():
        nonlocal success, busy
        last = None
        while not messages.empty():
            result = messages.get()
            if result == "done":
                success = True
                window.destroy()
                return
            if isinstance(result, Exception):
                busy = False
                if cancel.is_set():
                    window.destroy()
                    return
                title.config(text="Update interrupted")
                info.config(text="Your current version is still available.\nCheck your connection and free space, then retry.")
                accept.config(text="Retry", state="normal")
                decline.config(text="Play current version")
                return
            last = result
        if last is not None and not cancel.is_set():
            text = "Downloading update" if last < .75 else "Verifying files"
            info.config(text=f"{text}   /   {last:.0%}\nThe game will start when the update finishes.")
            bar.delete("all")
            bar.create_rectangle(0, 0, bar.winfo_width()*last, 6, fill=mint, width=0)
        window.after(50, poll)

    def update():
        nonlocal busy
        busy = True
        title.config(text="Updating AISLE 0")
        accept.config(state="disabled")
        decline.config(text="Cancel")
        threading.Thread(target=worker, daemon=True).start()
        poll()

    for text, command, background, foreground in (
            ("Update", update, gold, bg), ("Play current version", close, "#26363c", white)):
        button = tk.Button(buttons, text=text, command=command, bg=background, fg=foreground,
                           font=("Sans", 10, "bold"), relief="flat", padx=16, pady=9, cursor="hand2")
        button.pack(side="right", padx=5)
        if command == update:
            accept = button
        else:
            decline = button
    window.protocol("WM_DELETE_WINDOW", close)
    window.bind("<Escape>", close)
    window.mainloop()
    return success


def check(current, builds):
    installed = json.loads((current / MANIFEST).read_bytes())
    with fetch("linux-updates.json", 4) as stream:
        catalog = json.loads(stream.read(16384))
    items = plan(catalog, installed)
    if not items:
        return False
    builds.mkdir(mode=0o700, parents=True, exist_ok=True)
    with (builds / ".lock").open("a") as lock:
        fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
        try:
            import tkinter
            dialog = prompt
        except ImportError:
            dialog = zenity_prompt
        return dialog(installed["version"], catalog["version"], sum(i["bytes"] for i in items),
                      lambda progress: install(current, builds, catalog, items, progress))


if __name__ == "__main__":
    data = Path(os.environ.get("XDG_DATA_HOME") or Path.home() / ".local/share")
    try:
        updated = check(Path(__file__).resolve().parent, data / "aisle0/builds")
    except Exception:
        # Missing desktop tools, offline play and a busy updater must never block launch.
        updated = False
    raise SystemExit(0 if updated else 1)
