import os
import subprocess
import sys
import unittest
from pathlib import Path


def run(commands, name='eveningos'):
    return subprocess.run(['./' + name], input=commands, capture_output=True,
                          text=True, check=True, timeout=4).stdout


class Summary(unittest.TestCase):
    def simulate(self, log, code):
        script = Path(__file__).with_name("summary.py")
        result = subprocess.run([sys.executable, script, sys.executable, "-c",
                                 f"print({log!r}); raise SystemExit({code})"],
                                capture_output=True, text=True, timeout=5)
        self.assertEqual(result.returncode, code)
        self.assertTrue(result.stdout.startswith(log + "\n"))
        return result.stdout.split("EveningOS test summary")[-1]

    def test_profiles(self):
        out = self.simulate("=== Linux (LUA=ON) ===\n0 tests failed out of 17\n"
                            "=== ESP32-C3 common (LUA=ON) ===\nPASS 9 common checks\n"
                            "=== Linux (LUA=OFF) ===\n0 tests failed out of 16\n"
                            "=== Branding ===", 0)
        self.assertRegex(out, r"Linux +17/17 +16/16")
        self.assertRegex(out, r"ESP32-C3 common +9/9 +not run")
        self.assertRegex(out, r"Branding +PASS")

    def test_failure(self):
        out = self.simulate("=== Linux (LUA=ON) ===\n0 tests failed out of 5\n"
                            "=== FreeRTOS simulator (LUA=ON) ===\nbuild error", 2)
        self.assertRegex(out, r"Linux +5/5 +not run")
        self.assertRegex(out, r"FreeRTOS simulator +FAIL +not run")
        self.assertRegex(out, r"Branding +not run")


class Host(unittest.TestCase):
    def test_command_help(self):
        for binary in ("eveningos", "minimal"):
            names = [line.split(" - ")[0] for line in run("help\n", binary).splitlines()[1:]]
            for name in names:
                with self.subTest(binary=binary, command=name):
                    detail = run(f"help {name}\n", binary).splitlines()[1:]
                    self.assertTrue(any(s.startswith("Usage: " + name) for s in detail))
                    self.assertIn("-h, --help", "\n".join(detail))
                    if name == "vi":
                        self.assertIn(":wq", "\n".join(detail))
                    if name == "echo":
                        self.assertIn("-n, --no-newline", "\n".join(detail))
                    actual = run(f"{name} -h\n{name} --help\necho alive\n", binary)
                    self.assertEqual(actual.splitlines()[1:], detail * 2 + ["alive"])
        self.assertEqual(run("help missing\nhelp vi extra\n").splitlines()[1:],
                         ["Unknown command. Try help.", "Usage: help [COMMAND]"])

    def test_echo_options(self):
        for binary in ("eveningos", "minimal"):
            self.assertEqual(run('echo -n "a  "\necho --no-newline b\necho c\n'
                                 'echo "-h"\necho -- --help\necho \'\'\necho -z\n', binary)
                             .splitlines()[1:], ["a  bc", "-h", "--help", "",
                                                 "Unknown option. Try echo -h."])

    def test_echo(self):
        for binary in ["eveningos", "minimal"]:
            out = run("echo\necho   hi   there  \necho > file\n", binary)
            self.assertEqual(out.splitlines()[1:], ["", "hi   there", "> file"])

    def test_minimal_command_set(self):
        names = [s.split(" - ")[0] for s in run("help\n", "minimal").splitlines()[1:]]
        self.assertCountEqual(names, "help version uptime echo reboot exit ps free".split())

    def test_exit_reboot_guard(self):
        out = run("exit now\nreboot now\necho alive\nexit\necho after\n")
        self.assertEqual(out.count("Unexpected arguments"), 2)
        self.assertEqual(out.count("Linux host"), 1)
        self.assertTrue(out.endswith("alive\n"))

    def test_input_limit(self):
        out = run("echo " + "x"*90 + "\necho " + "y"*91 + "\necho ok\n")
        self.assertEqual(out.splitlines()[1:], ["x"*90, "Invalid line (95 printable ASCII bytes max)", "ok"])

    def test_registered_commands(self):
        commands = [line.partition(" - ")[0] for line in run("help\n").splitlines()[1:]]
        expected = "help version uptime echo reboot exit ps free".split()
        if "pwd" in commands:
            expected.extend("pwd cd ls mkdir cat write touch mv cp rm".split())
        if os.getenv("EVENINGOS_VI") == "ON": expected.append("vi")
        if os.getenv("EVENINGOS_SCRIPTING") == "ON": expected.append("run")
        if os.getenv("EVENINGOS_LUA") == "ON": expected.append("lua")
        self.assertCountEqual(commands, expected)

    def test_reboot_starts_a_clean_session(self):
        for exe in ("eveningos", "minimal"):
            banner = run("", exe).splitlines()[0]
            lines = run("echo first\nreboot\nreboot\necho last\nexit\necho ignored\n", exe)
            self.assertEqual(lines.splitlines(), [banner, "first", banner, banner, "last"])

    def test_input(self):
        out = run(' '*96 + 'reboot\nexit\0\n  version \r\n\t\nexit\nversion\n')
        self.assertEqual(out.count('Invalid line'), 2)
        self.assertEqual(out.count('Linux host'), 1)
        self.assertEqual(out.count('0.5.23-dev'), 1)

    def test_diagnostics(self):
        out = run('ps\nfree\nuptime')
        self.assertIn('Linux PID', out)
        self.assertIn('peak RSS', out)
        self.assertRegex(out, r'\d+ ms')

    def test_unknown(self):
        self.assertIn('Unexpected arguments', run('reboot now\n'))


if __name__ == '__main__':
    unittest.main(verbosity=2)
