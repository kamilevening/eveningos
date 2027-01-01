"""Linux console framing, argument rejection and command isolation."""
import os
import select
import termios
import time
import subprocess
import unittest


class Console(unittest.TestCase):
    def session(self, payload, exe="./eveningos"):
        result = subprocess.run([exe], input=payload, capture_output=True, timeout=4, check=True)
        return result.stdout.splitlines()[1:]

    def test_invalid_cli_does_not_start_shell(self):
        for exe in ("./minimal", "./eveningos"):
            for args in (["--flash"], ["--format-flash"], ["--unknown", "disk"]):
                with self.subTest(exe=exe, args=args):
                    p = subprocess.run([exe, *args], input=b"echo started\n",
                                       capture_output=True, timeout=4)
                    self.assertEqual(p.returncode, 2)
                    self.assertEqual(p.stdout, b"")

    def test_invalid_bytes_discard_whole_command(self):
        rejected = b"Invalid line (95 printable ASCII bytes max)"
        for byte in (0, 1, 27, 31, 127, 128, 255):
            with self.subTest(byte=byte):
                data = b"exit" + bytes([byte]) + b"\necho survived\n"
                self.assertEqual(self.session(data), [rejected, b"survived"])

    def test_crlf_boundary_and_eof(self):
        data = b"echo " + b"a"*90 + b"\r\n" + b"echo " + b"b"*91 + b"\r\necho final"
        for exe in ("./minimal", "./eveningos"):
            self.assertEqual(self.session(data, exe), [
                b"a"*90, b"Invalid line (95 printable ASCII bytes max)", b"final"])

    def test_long_line_does_not_dispatch_its_suffix(self):
        lines = self.session(b" "*8192 + b"exit\necho alive\n")
        self.assertEqual(lines, [b"Invalid line (95 printable ASCII bytes max)", b"alive"])

    def test_raw_edit_and_restore(self):
        master, slave = os.openpty()
        self.addCleanup(os.close, master)
        self.addCleanup(os.close, slave)
        original = termios.tcgetattr(slave)
        with subprocess.Popen(["./eveningos"], stdin=slave, stdout=slave) as proc:
            try:
                def prompt():
                    data = b""
                    deadline = time.monotonic() + 5
                    while not data.endswith(b" ") or b"type help" not in data:
                        left = deadline - time.monotonic()
                        self.assertTrue(left > 0 and select.select([master], [], [], left)[0])
                        data += os.read(master, 4096)
                    return data
                prompt()
                self.assertFalse(termios.tcgetattr(slave)[3] & (termios.ICANON | termios.ECHO))
                if int(os.environ.get("VI_BUFFER", "0")) >= 3:
                    os.write(master, b"vi /data/f\r\niac\x1b[Db\x1b:w\r:q\rvi /data/f\r:q\rcat /data/f\rreboot\r")
                    response = prompt()
                    self.assertIn(b"\x1b[?1049h", response)
                    self.assertEqual(response.count(b"\x1b[2J\x1b[H\x1b[?25h\x1b[?1049l"), 2)
                    reopened = response.rsplit(b"\x1b[?1049h", 1)[1].split(b"\x1b[?25h", 1)[0]
                    self.assertIn(b"\x1b[2Kabc\x1b[2;1H", reopened)
                    self.assertNotIn(b":q", reopened)
                    self.assertEqual(reopened.count(b"~"), 7)
                    self.assertIn(b"\nabc\r\n", response)
                    self.assertEqual(self.session(b"vi /data/f\necho after\nexit\n"),
                                     [b"vi: interactive terminal required", b"after"])
                if int(os.environ.get("HISTORY", "5")):
                    os.write(master, b"echo last\r\x1b[A!\recho ac\x1b[D\x1b[A\x1b[Bb\rreboot\r")
                    response = prompt()
                    self.assertIn(b"\nlast!\r\n", response)
                    self.assertIn(b"\nabc\r\n", response)
                os.write(master, b"echo ac\x1b[Db\x1b[C!\rreboot\r")
                self.assertIn(b"\nabc!\r\n", prompt())
                os.write(master, b"\x1b[Aexit\x03echo alive\rexit\r")
                self.assertEqual(proc.wait(timeout=4), 0)
                self.assertIn(b"\nalive\r\n", os.read(master, 4096))
            finally:
                if proc.poll() is None:
                    proc.kill()
        self.assertEqual(termios.tcgetattr(slave), original)

    def test_tty_prompts(self):
        # Keep stdout on a pipe so the terminal's input echo cannot fake output.
        master, slave = os.openpty()
        self.addCleanup(os.close, master)
        self.addCleanup(os.close, slave)
        os.write(master, b"echo ready\nexit\n")
        p = subprocess.run(["./eveningos"], stdin=slave, capture_output=True,
                           check=True, timeout=4)
        _, response, prompt = p.stdout.splitlines()
        self.assertTrue(prompt)
        self.assertEqual(response, prompt + b"ready")


if __name__ == "__main__":
    unittest.main()
