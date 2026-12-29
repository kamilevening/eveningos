"""Linux console framing, argument rejection and command isolation."""
import os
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

    def test_argument_errors_preserve_service_state(self):
        lines = self.session(b"service disable telemetry extra\nservice stop sensor extra\n"
                             b"service disable absent\nservice restart absent\nservice list\n")
        self.assertTrue(all(line.startswith(b"Usage: service ") for line in lines[:2]))
        self.assertEqual(lines[2:], [b"Unknown service: absent"]*2 +
                         [b"sensor healthy autostart=on", b"telemetry healthy autostart=on"])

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
