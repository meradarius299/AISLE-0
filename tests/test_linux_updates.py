"""Run with python3 tests/test_linux_updates.py on Linux, without network access."""
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import patch
import zipfile


ROOT = Path(__file__).resolve().parents[1]
sys.path[:0] = [str(ROOT / "Installer"), str(ROOT / "tools")]
import linux_update as updater
import linux_feed as feed


class LinuxUpdates(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.work = Path(temp.name)
        self.source = self.work / "source"
        self.builds = self.work / "aisle0/builds"
        self.builds.mkdir(parents=True)
        self.archive = self.work / "archive"
        self.archive.mkdir()
        for folder in ("usr/bin", "models"):
            (self.source / folder).mkdir(parents=True)
        (self.source / "usr/bin/aisle0").write_text('#!/bin/sh\ncat "$(dirname "$0")/../../linux-version.txt"\n')
        (self.source / "usr/bin/aisle0").chmod(0o755)
        (self.source / "linux_update.py").write_text("raise SystemExit(1)")
        (self.source / "models/a").write_text("original")
        (self.source / "models/b").write_text("unchanged")
        shutil.copyfile(ROOT / "Installer/AppRun", self.source / "AppRun")
        self.previous = {"version": 3}
        self.first = self.publish()
        self.current = self.work / "installed"
        shutil.copytree(self.source, self.current)
        network = patch.object(updater, "fetch", side_effect=lambda name, timeout: (self.archive / name).open("rb"))
        network.start()
        self.addCleanup(network.stop)

    def publish(self, full=False):
        manifest = feed.prepare(self.source, self.previous, full=full)
        number = manifest["version"]
        work = self.work / str(number)
        work.mkdir()
        catalog = feed.archive(self.source, manifest, work, self.archive)
        for src in work.iterdir():
            shutil.copyfile(src, self.archive / src.name)
        self.previous = manifest
        return catalog

    def apply(self, current, catalog, progress=lambda value: None):
        installed = json.loads((current / updater.MANIFEST).read_bytes())
        updater.install(current, self.builds, catalog, updater.plan(catalog, installed), progress)
        return (self.builds / "current").resolve()

    def test_skip_and_decline(self):
        self.assertIsNone(feed.prepare(self.source, self.previous))
        with patch.dict(sys.modules, tkinter=object()), patch.object(updater, "prompt", return_value=False) as prompt:
            self.assertFalse(updater.check(self.current, self.builds))
            prompt.assert_not_called()
            (self.source / "models/a").write_text("change")
            latest = self.publish()
            self.assertFalse(updater.check(self.current, self.builds))
            self.assertEqual(prompt.call_args.args[:3], (4, 5, latest["patch"]["bytes"]))
            self.assertFalse((self.builds / "current").exists())

    def test_cumulative_patch_reverts_and_launch(self):
        saved = self.builds.parent / "aisle07.sav"
        saved.write_text("player data")
        (self.source / "models/a").write_text("intermediate")
        v5 = self.apply(self.current, self.publish())
        (self.source / "models/a").write_text("original")
        (self.source / "models/c").write_text("new")
        latest = self.publish()
        with zipfile.ZipFile(self.archive / latest["patch"]["name"]) as archive:
            self.assertNotIn("models/b", archive.namelist())
        v6 = self.apply(v5, latest)
        self.assertEqual((v6 / "models/a").read_text(), "original")
        self.assertEqual((v6 / "models/c").read_text(), "new")
        self.assertEqual(saved.read_text(), "player data")
        launched = subprocess.check_output(["sh", self.current / "AppRun"],
                                            env=dict(os.environ, XDG_DATA_HOME=str(self.work)))
        self.assertEqual(launched.strip(), b"0006")
        self.assertEqual((self.apply(self.current, latest) / "models/c").read_text(), "new")

    def test_new_base_and_patch(self):
        (self.source / "models/b").unlink()
        self.publish()
        (self.source / "models/c").write_text("new")
        latest = self.publish()
        self.assertEqual(len(updater.plan(latest, {"version": 4, "base": 4})), 2)
        updated = self.apply(self.current, latest)
        self.assertFalse((updated / "models/b").exists())
        self.assertTrue((updated / "models/c").is_file())

    def test_interruption_and_corruption_preserve_previous(self):
        (self.source / "models/a").write_text("change")
        latest = self.publish()
        def cancel(value):
            raise InterruptedError()
        with self.assertRaises(InterruptedError):
            self.apply(self.current, latest, cancel)
        (self.archive / latest["patch"]["name"]).write_bytes(b"truncated")
        with self.assertRaises(ValueError):
            self.apply(self.current, latest)
        self.assertFalse((self.builds / "current").exists())
        self.assertEqual((self.current / "models/a").read_text(), "original")

    def test_reject_unexpected_paths(self):
        for path in ("../aisle0", "/bin/test", "models/../a", "models/a.SAV", "shaders/a.cfg"):
            self.assertFalse(updater.safe_name(path))

    @unittest.skipUnless(os.environ.get("DISPLAY"), "Requires an X display")
    def test_graphical_choices(self):
        try:
            import tkinter as tk
        except ImportError:
            self.skipTest("Requires python3-tk")
        (self.source / "models/a").write_text("new")
        self.publish()
        create = tk.Tk

        def window():
            dialog = create()
            dialog.withdraw()
            def click():
                buttons = {button["text"]: button for frame in dialog.winfo_children()
                           for button in frame.winfo_children() if isinstance(button, tk.Button)}
                buttons[choice].invoke()
            dialog.after(20, click)
            dialog.after(5000, dialog.destroy)
            return dialog

        with patch.object(tk, "Tk", side_effect=window):
            choice = "Play current version"
            self.assertFalse(updater.check(self.current, self.builds))
            self.assertFalse((self.builds / "current").exists())
            choice = "Update"
            self.assertTrue(updater.check(self.current, self.builds))
            self.assertEqual((self.builds / "current/models/a").read_text(), "new")


if __name__ == "__main__":
    unittest.main()
