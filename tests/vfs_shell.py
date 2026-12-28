import subprocess
import unittest


def session(*commands, exe="eveningos"):
    result = subprocess.run(["./" + exe], input="\n".join(commands) + "\n",
                            capture_output=True, check=True, text=True, timeout=4)
    return result.stdout.splitlines()[1:]


class Storage(unittest.TestCase):
    def test_paths(self):
        self.assertEqual(session("ls", "cd data", "mkdir config", "ls", "cd config",
                                 "write settings mode  2", "cat ../config/settings", "pwd",
                                 "rm settings", "cd ..", "rm config", "ls"),
                         ["data/", "proc/", "config/", "mode  2", "/data/config"])

    def test_mounts(self):
        self.assertEqual(session("write /proc/version bad", "mkdir /proc/abc", "rm /data",
                                 "cat /etc/passwd", "cd ..", "pwd"),
                         ["vfs: read only"]*3 + ["vfs: not found", "vfs: invalid path", "/"])

    def test_proc(self):
        version, proc, ms = session("version", "cat /proc/version", "cat /proc/uptime_ms")
        self.assertEqual(version, proc)
        self.assertTrue(ms.isdecimal())

    def test_lifetime(self):
        self.assertEqual(session("cd data", "write x hello", "reboot", "pwd", "cat /data/x")[-2:],
                         ["/", "hello"])
        self.assertEqual(session("cat /data/x"), ["vfs: not found"])

    def test_minimal(self):
        self.assertEqual(session("ls", exe="minimal"), ["Unknown command. Try help."])

    def test_failed_operations(self):
        self.assertEqual(session("cd data", "mkdir d", "write d/x first", "write d/x",
                                 "cat d/x", "rm d", "cd d", "rm /data/d", "cd x", "pwd"),
                         ["Usage: write PATH TEXT", "first", "vfs: directory not empty",
                          "vfs: path in use", "vfs: not a directory", "/data/d"])


if __name__ == "__main__":
    unittest.main()
