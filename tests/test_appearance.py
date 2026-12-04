#!/usr/bin/env python3
"""Tests for apps/aurora-appearance. Runnable directly or via unittest."""
import io
import os
import stat
import subprocess
import sys
import tarfile
import tempfile
import unittest
import zipfile
from pathlib import Path

CLI = Path(__file__).resolve().parent.parent / "apps" / "aurora-appearance"


class AppearanceTest(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        root = Path(self.tmp.name)
        self.home = root / "home"
        self.data = root / "data"
        self.config = root / "config"
        self.system = root / "system"
        self.src = root / "src"
        for d in (self.home, self.data, self.config, self.system, self.src):
            d.mkdir(parents=True)
        self.env = dict(
            os.environ,
            HOME=str(self.home),
            XDG_DATA_HOME=str(self.data),
            XDG_CONFIG_HOME=str(self.config),
            AURORA_SYSTEM_DATA_DIR=str(self.system),
        )

    def tearDown(self):
        self.tmp.cleanup()

    def run_cli(self, *args, expect=0):
        result = subprocess.run(
            [sys.executable, str(CLI), *args],
            env=self.env, capture_output=True, text=True, timeout=60)
        if expect is not None:
            self.assertEqual(
                result.returncode, expect,
                "args=%r stdout=%r stderr=%r"
                % (args, result.stdout, result.stderr))
        return result

    def write(self, path, content=b"x"):
        path.parent.mkdir(parents=True, exist_ok=True)
        if isinstance(content, str):
            content = content.encode()
        path.write_bytes(content)
        return path

    def setting(self, key):
        return (self.config / "aurora-native" / key).read_text().strip()

    # ---------------------------------------------------------- fixtures

    def make_icon_theme(self, name="MyIcons"):
        theme = self.src / name
        self.write(theme / "index.theme",
                   "[Icon Theme]\nName=%s\nDirectories=48x48/apps\n" % name)
        self.write(theme / "48x48" / "apps" / "app.png", b"png")
        return theme

    def make_gtk_tarball(self, name="MyGtk"):
        staging = self.src / "gtk-staging"
        self.write(staging / name / "index.theme",
                   "[Desktop Entry]\nType=X-GNOME-Metatheme\n")
        self.write(staging / name / "gtk-3.0" / "gtk.css", "window {}")
        archive = self.src / (name + ".tar.gz")
        with tarfile.open(archive, "w:gz") as tar:
            tar.add(staging / name, arcname=name)
        return archive

    def make_cursor_zip(self, name="MyCursor"):
        archive = self.src / (name + ".zip")
        with zipfile.ZipFile(archive, "w") as bundle:
            bundle.writestr(name + "/index.theme",
                            "[Icon Theme]\nName=%s\n" % name)
            bundle.writestr(name + "/cursors/left_ptr", b"cursor")
        return archive

    # ------------------------------------------------------------- tests

    def test_install_list_use_current_remove_all_kinds(self):
        self.run_cli("install", str(self.make_icon_theme()))
        self.run_cli("install", str(self.make_gtk_tarball()))
        self.run_cli("install", str(self.make_cursor_zip()))
        font = self.write(self.src / "TestFont.ttf", b"font")
        self.run_cli("install", str(font))
        wallpaper = self.write(self.src / "lake.jpg", b"jpeg")
        self.run_cli("install", str(wallpaper))

        self.assertTrue((self.data / "icons" / "MyIcons"
                         / "index.theme").is_file())
        self.assertTrue((self.data / "themes" / "MyGtk"
                         / "gtk-3.0" / "gtk.css").is_file())
        self.assertTrue((self.data / "themes" / "MyCursor"
                         / "cursors" / "left_ptr").is_file())
        self.assertTrue((self.data / "fonts" / "TestFont.ttf").is_file())
        installed_wp = (self.data / "backgrounds" / "aurora" / "lake.jpg")
        self.assertTrue(installed_wp.is_file())

        listing = self.run_cli("list", "all").stdout
        for expected in ("MyIcons (user)", "MyGtk (user)",
                         "MyCursor (user)", "TestFont.ttf (user)",
                         "lake.jpg (user)"):
            self.assertIn(expected, listing)

        self.run_cli("use", "icons", "MyIcons")
        self.run_cli("use", "gtk", "MyGtk")
        self.run_cli("use", "cursor", "MyCursor")
        self.run_cli("use", "fonts", "TestFont")
        self.run_cli("use", "wallpapers", "lake.jpg")

        self.assertEqual(self.setting("icon-theme"), "MyIcons")
        self.assertEqual(self.setting("gtk-theme"), "MyGtk")
        self.assertEqual(self.setting("cursor-theme"), "MyCursor")
        self.assertEqual(self.setting("font"), "TestFont")
        self.assertEqual(self.setting("wallpaper-path"), str(installed_wp))
        self.assertEqual(self.setting("toolkit-integration"), "on")
        settings_dir = self.config / "aurora-native"
        self.assertEqual(stat.S_IMODE(settings_dir.stat().st_mode), 0o700)
        self.assertEqual(
            stat.S_IMODE((settings_dir / "icon-theme").stat().st_mode),
            0o600)

        current = self.run_cli("current").stdout
        self.assertIn("icons: MyIcons", current)
        self.assertIn("wallpapers: %s" % installed_wp, current)
        listing = self.run_cli("list", "icons").stdout
        self.assertIn("* MyIcons (user)", listing)

        # Selected items cannot be removed.
        self.run_cli("remove", "icons", "MyIcons", "--yes", expect=1)
        # Removal requires --yes.
        self.run_cli("remove", "fonts", "TestFont.ttf", expect=1)

        # Switch wallpaper to an absolute path, then removal works.
        other = self.write(self.src / "other.png", b"png")
        self.run_cli("use", "wallpapers", str(other))
        self.assertEqual(self.setting("wallpaper-path"), str(other))
        self.run_cli("remove", "wallpapers", "lake.jpg", "--yes")
        self.assertFalse(installed_wp.exists())

    def test_system_entries_listed_and_not_removable(self):
        theme = self.system / "icons" / "SysIcons"
        self.write(theme / "index.theme", "[Icon Theme]\nName=SysIcons\n")
        self.write(theme / "48x48" / "apps" / "app.png", b"png")
        listing = self.run_cli("list", "icons").stdout
        self.assertIn("SysIcons (system)", listing)
        self.run_cli("remove", "icons", "SysIcons", "--yes", expect=1)
        self.assertTrue(theme.exists())
        # System themes may still be selected.
        self.run_cli("use", "icons", "SysIcons")
        self.assertEqual(self.setting("icon-theme"), "SysIcons")

    def test_traversal_archive_rejected(self):
        archive = self.src / "evil.tar.gz"
        with tarfile.open(archive, "w:gz") as tar:
            info = tarfile.TarInfo("../escape.txt")
            data = b"evil"
            info.size = len(data)
            tar.addfile(info, io.BytesIO(data))
        self.run_cli("install", str(archive), expect=1)
        self.assertFalse((Path(self.tmp.name) / "escape.txt").exists())

        archive = self.src / "evil.zip"
        with zipfile.ZipFile(archive, "w") as bundle:
            bundle.writestr("../../escape.txt", "evil")
        self.run_cli("install", str(archive), expect=1)

    def test_symlink_rejected(self):
        archive = self.src / "link.tar"
        with tarfile.open(archive, "w") as tar:
            info = tarfile.TarInfo("LinkTheme/index.theme")
            data = b"[Icon Theme]\n"
            info.size = len(data)
            tar.addfile(info, io.BytesIO(data))
            link = tarfile.TarInfo("LinkTheme/48x48")
            link.type = tarfile.SYMTYPE
            link.linkname = "/etc"
            tar.addfile(link)
        self.run_cli("install", str(archive), expect=1)
        self.assertFalse((self.data / "icons" / "LinkTheme").exists())

        theme = self.make_icon_theme("DirIcons")
        os.symlink("/etc", theme / "48x48" / "evil")
        self.run_cli("install", str(theme), expect=1)
        self.assertFalse((self.data / "icons" / "DirIcons").exists())

    def test_overwrite_refused_and_replace_works(self):
        theme = self.make_icon_theme()
        self.run_cli("install", str(theme))
        self.run_cli("install", str(theme), expect=1)
        self.write(theme / "48x48" / "apps" / "new.png", b"png")
        self.run_cli("install", str(theme), "--replace")
        self.assertTrue((self.data / "icons" / "MyIcons" / "48x48"
                         / "apps" / "new.png").is_file())

        font = self.write(self.src / "Dup.otf", b"one")
        self.run_cli("install", str(font))
        self.run_cli("install", str(font), expect=1)
        font.write_bytes(b"two")
        self.run_cli("install", str(font), "--replace")
        self.assertEqual(
            (self.data / "fonts" / "Dup.otf").read_bytes(), b"two")

    def test_unsupported_and_mismatched_types(self):
        webp = self.write(self.src / "pic.webp", b"webp")
        self.run_cli("install", str(webp), expect=1)
        self.run_cli("use", "wallpapers", str(webp), expect=1)
        woff = self.write(self.src / "font.woff2", b"font")
        self.run_cli("install", str(woff), expect=1)
        png = self.write(self.src / "pic.png", b"png")
        self.run_cli("install", str(png), "--type", "fonts", expect=1)
        self.run_cli("use", "icons", "NoSuchTheme", expect=1)
        self.run_cli("use", "icons", "../escape", expect=1)

    def test_archive_with_files_at_root(self):
        archive = self.src / "RootGtk.tar.xz"
        with tarfile.open(archive, "w:xz") as tar:
            for arcname, data in (("index.theme", b"[Desktop Entry]\n"),
                                  ("gtk-4.0/gtk.css", b"window {}")):
                info = tarfile.TarInfo(arcname)
                info.size = len(data)
                tar.addfile(info, io.BytesIO(data))
        self.run_cli("install", str(archive))
        self.assertTrue((self.data / "themes" / "RootGtk"
                         / "gtk-4.0" / "gtk.css").is_file())

    def test_font_and_wallpaper_archives(self):
        archive = self.src / "fonts.zip"
        with zipfile.ZipFile(archive, "w") as bundle:
            bundle.writestr("pack/Alpha.ttf", b"font")
            bundle.writestr("pack/Beta.otf", b"font")
        self.run_cli("install", str(archive))
        self.assertTrue((self.data / "fonts" / "Alpha.ttf").is_file())
        self.assertTrue((self.data / "fonts" / "Beta.otf").is_file())
        self.run_cli("remove", "fonts", "Alpha.ttf", "--yes")
        self.assertFalse((self.data / "fonts" / "Alpha.ttf").exists())


if __name__ == "__main__":
    unittest.main()
