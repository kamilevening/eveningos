"""Exercise the real Linux executable with separate process lifetimes."""
import os
from pathlib import Path
import subprocess
import tempfile
import unittest


class Persistence(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.image = Path(tmp.name) / "disk.img"

    def invoke(self, option, commands="", expected=0):
        result = subprocess.run(["./eveningos", option, self.image], input=commands,
                                capture_output=True, text=True, timeout=5)
        self.assertEqual(result.returncode, expected, result.stderr)
        if expected:
            self.assertEqual(result.stdout, "")  # No console after failed preparation.
        return result.stdout.splitlines()[1:]

    def test_restart(self):
        self.invoke("--format-flash")
        volatile = "write /data/test volatile\n" if "data/" in self.invoke("--flash", "ls\n") else ""
        self.assertEqual(self.invoke("--flash", "mkdir /flash/log\nwrite /flash/log/test saved\n"
                                     + volatile + "exit\n"), [])
        before = self.image.read_bytes()
        self.invoke("--format-flash", expected=3)
        self.assertEqual(self.image.read_bytes(), before)
        self.assertEqual(self.invoke("--flash", "cat /data/test\ncd /flash/log\ncat test\n"
                                     "touch test\nmv test renamed\nls\n"),
                         ["vfs: not found", "saved", "renamed"])
        self.assertEqual(self.invoke("--flash", "cat /flash/log/renamed\nrm /flash/log/renamed\n"
                                     "rm /flash/log\n"), ["saved"])
        self.assertEqual(self.invoke("--flash", "ls /flash\n"), [])

    def test_logical_reboot(self):
        self.invoke("--format-flash")
        out = self.invoke("--flash", "cd /flash\nwrite log first\nreboot\npwd\ncat /flash/log\n"
                          "write /flash/log second\nreboot\ncat /flash/log\nexit\n")
        self.assertEqual([line for line in out if not line.startswith("model ") and
                          "Linux host" not in line], ["/", "first", "second"])
        self.assertEqual(self.invoke("--flash", "cat /flash/log\n"), ["second"])

    def test_links_are_rejected_without_changing_target(self):
        self.invoke("--format-flash")
        target = self.image.with_name("target.img")
        self.image.rename(target)
        before = target.read_bytes()
        self.image.symlink_to(target)
        self.invoke("--flash", expected=3)
        self.invoke("--format-flash", expected=3)
        self.image.unlink()
        os.link(target, self.image)
        self.invoke("--flash", expected=3)
        self.assertEqual(target.read_bytes(), before)

    def test_no_implicit_format(self):
        self.invoke("--flash", expected=3)
        self.assertFalse(self.image.exists())
        self.invoke("--format-flash")
        for content in (bytes(self.image.stat().st_size), b"wrong size"):
            self.image.write_bytes(content)
            self.invoke("--flash", expected=3)
            self.assertEqual(self.image.read_bytes(), content)


if __name__ == "__main__":
    unittest.main()
