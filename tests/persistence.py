"""Exercise the real Linux executable with separate process lifetimes."""
import os
import select
import time
from pathlib import Path
import subprocess
import tempfile
import unittest


class Persistence(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.image = Path(tmp.name) / "disk.img"


    @unittest.skipUnless(os.getenv("TEST_SCRIPTING"), "Scripting disabled")
    def test_script_lifecycle(self):
        self.invoke("--format-flash")

        def session(commands):
            return subprocess.run(["./eveningos", "--flash", self.image], input=commands,
                                  capture_output=True, text=True, timeout=5, check=True).stdout.splitlines()

        banner = session("exit\n")[0]
        self.assertEqual(session("""write /etc/rc.eos echo ready
write /bin/demo.eos echo 42
reboot
cd /bin
run demo.eos
run nope.eos
exit
"""), [banner, "ready", banner, "42", "nope.eos: not found"])
        self.assertEqual(session("write /etc/rc.eos reboot\nreboot\nexit\n"),
                         ["ready", banner, "Interactive command only.", "/etc/rc.eos:1: command failed", banner])
        self.assertEqual(session("rm /etc/rc.eos\nreboot\nexit\n"),
                         ["Interactive command only.", "/etc/rc.eos:1: command failed", banner, banner])

    @unittest.skipUnless(os.getenv("TEST_LUA"), "Lua disabled")
    def test_lua_application(self):
        self.invoke("--format-flash")
        self.assertEqual(self.invoke("--flash", "write /bin/math.lua 'print(6*7)'\nlua /bin/math.lua\n"
                                     "lua /bin/math.eos\n"), ["42", "/bin/math.eos: expected .lua"])
        if os.getenv("TEST_SCRIPTING"):
            lines = self.invoke("--flash", "write /etc/rc.eos lua /bin/math.lua\nreboot\n")
            self.assertEqual(lines[0], "42")
            self.assertEqual(self.invoke("--flash", "write /bin/math.lua bad()\nreboot\nexit\n")[1:3],
                             ["/bin/math.lua: runtime error", "/etc/rc.eos:1: command failed"])

    def test_layout_is_lazy_and_persistent(self):
        self.invoke("--format-flash")
        before = self.image.read_bytes()
        self.assertEqual(self.invoke("--flash", "ls /bin\nls /etc\nls /var\ncd /etc\npwd\n"),
                         ["/etc"])
        self.assertEqual(before, self.image.read_bytes())
        self.assertEqual(self.invoke("--flash", "write /var/log first\ncp /var/log /bin\n"
                                     "write /etc/name board\ncd /var\npwd\nrm -r /var\n"),
                         ["/var", "vfs: read only"])
        self.assertEqual(self.invoke("--flash", "cat /bin/log\ncat /var/log\ncat /etc/name\n"
                                     "ls /dev\nwrite /dev/null ignored\n"),
                         ["first", "first", "board", "null"])


    def invoke(self, option, commands="", expected=0):
        result = subprocess.run(["./eveningos", option, self.image], input=commands,
                                capture_output=True, text=True, timeout=5)
        self.assertEqual(result.returncode, expected, result.stderr)
        if expected:
            self.assertEqual(result.stdout, "")  # No console after failed preparation.
        return result.stdout.splitlines()[1:]

    @unittest.skipUnless(os.getenv("TEST_CONFIG"), "Persistent settings disabled")
    def test_config(self):
        self.invoke("--format-flash")
        master, slave = os.openpty()
        self.addCleanup(os.close, master)
        self.addCleanup(os.close, slave)

        def session(commands):
            os.write(master, commands + b"exit\n")
            return subprocess.run(["./eveningos", "--flash", self.image], stdin=slave,
                                  capture_output=True, check=True, timeout=6)

        original = session(b"").stdout.splitlines()[-1]
        changed = session(b"write /etc/eveningos.conf prompt=lab>\nreboot\n")
        self.assertTrue(changed.stdout.endswith(b"lab> "))
        self.assertTrue(session(b"").stdout.endswith(b"lab> "))
        # A malformed dedicated file must suppress its own legacy fallback.
        self.assertTrue(session(b"write /etc/shell.config prompt=current>\nreboot\n").stdout.endswith(b"current> "))
        self.assertTrue(session(b"write /etc/vi.config rows=999\nreboot\n").stdout.endswith(b"current> "))
        self.assertTrue(session(b"").stdout.endswith(b"current> "))
        self.assertTrue(session(b"write /etc/shell.config prompt=\nreboot\n").stdout.endswith(original))
        self.assertTrue(session(b"rm /etc/shell.config\nrm /etc/vi.config\nreboot\n").stdout.endswith(b"lab> "))
        invalid = session(b"write /etc/eveningos.conf prompt=\nreboot\n")
        self.assertTrue(invalid.stdout.endswith(original))
        self.assertIn(b"Ignoring invalid boot configuration", invalid.stderr)
        self.assertEqual(self.invoke("--flash", "cat /etc/eveningos.conf\n"), ["prompt="])

    @unittest.skipUnless(os.getenv("TEST_CONFIG_VI"), "Requires vi and persistent settings")
    def test_edit_boot_settings(self):
        self.invoke("--format-flash")
        legacy = [f"/var/.eos-save-{i}" for i in range(10)]
        self.assertEqual(self.invoke("--flash", "".join(f"write {name} kept\n" for name in legacy)), [])
        original = subprocess.check_output(["./eveningos"], input=b"exit\n").splitlines()[0]
        master, slave = os.openpty()
        self.addCleanup(os.close, master)
        self.addCleanup(os.close, slave)

        def until(marker):
            data = b""
            deadline = time.monotonic() + 5
            while marker not in data:
                left = deadline - time.monotonic()
                self.assertTrue(left > 0 and select.select([master], [], [], left)[0], data[-120:])
                data += os.read(master, 4096)
            return data

        with subprocess.Popen(["./eveningos", "--flash", self.image], stdin=slave, stdout=slave) as proc:
            try:
                until(original)
                os.write(master, b"vi /etc/eveningos.conf\ri# test\rprompt=bench>\rvi.rows=4\x1b:wq\rreboot\r")
                until(b"\nbench> ")
                os.write(master, b"vi /var/test\r")
                self.assertEqual(until(b"New file").count(b"~"), 3)
                os.write(master, b":q\r")
                until(b"bench> ")
                os.write(master, b"rm /etc/eveningos.conf\rreboot\r")
                until(original)
                os.write(master, b"echo ready\rexit\r")
                self.assertNotIn(b"bench> ", until(b"\nready\r\n"))
                self.assertEqual(proc.wait(timeout=5), 0)
            finally:
                if proc.poll() is None:
                    proc.kill()

        self.assertEqual(self.invoke("--flash", "".join(f"cat {name}\n" for name in legacy)), ["kept"] * 10)

    def test_restart(self):
        self.invoke("--format-flash")
        volatile = "write /data/test volatile\n" if "tmp/" in self.invoke("--flash", "ls\n") else ""
        self.assertEqual(self.invoke("--flash", "mkdir /var/log\nwrite /var/log/test saved\n"
                                     + volatile + "exit\n"), [])
        before = self.image.read_bytes()
        self.invoke("--format-flash", expected=3)
        self.assertEqual(self.image.read_bytes(), before)
        self.assertEqual(self.invoke("--flash", "cat /data/test\ncd /var/log\ncat test\n"
                                     "touch test\nmv test renamed\nls\n"),
                         ["vfs: not found", "saved", "renamed"])
        self.assertEqual(self.invoke("--flash", "cat /var/log/renamed\nrm /var/log/renamed\n"
                                     "rm /var/log\n"), ["saved"])
        self.assertEqual(self.invoke("--flash", "ls /var\n"), [])

    def test_logical_reboot(self):
        self.invoke("--format-flash")
        out = self.invoke("--flash", "cd /var\nwrite log first\nreboot\npwd\ncat /var/log\n"
                          "write /var/log second\nreboot\ncat /var/log\nexit\n")
        self.assertEqual(out[1:3], ["/", "first"])
        self.assertEqual(out[3:], [out[0], "second"])
        self.assertEqual(self.invoke("--flash", "cat /var/log\n"), ["second"])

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
