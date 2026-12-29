import subprocess
import unittest


def run(commands, name='eveningos'):
    return subprocess.run(['./' + name], input=commands, capture_output=True,
                          text=True, check=True, timeout=4).stdout


class Host(unittest.TestCase):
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

    def test_invalid_service_and_demo_actions(self):
        out = run("service disable telemetry\nservice start telemetry\nservice status telemetry\n"
                  "service no-such-action\ndemo unknown\ndemo status\n")
        self.assertEqual(out.count("telemetry healthy autostart=off"), 3)
        self.assertEqual(out.count("Usage:"), 2)
        self.assertIn("running=A confirmed=A stable", out)

    def test_individual(self):
        out = run('service stop sensor\nservice restart sensor\nservice stop telemetry\n'
                  'service stop sensor\nservice start telemetry\nservice status sensor\n')
        self.assertEqual(out.count('In use by telemetry'), 2)
        self.assertTrue(out.endswith('telemetry healthy autostart=on\nsensor healthy autostart=on\n'))

    def test_autostart(self):
        out = run('service disable telemetry\nreboot\nservice list\nservice enable telemetry\n'
                  'service start telemetry\n')
        self.assertIn('telemetry healthy autostart=off', out)
        self.assertTrue(out.endswith('telemetry stopped autostart=off\n'
                                     'telemetry stopped autostart=on\ntelemetry healthy autostart=on\n'))

    def test_required_service(self):
        out = run('service disable sensor\nservice restart\nservice status sensor\n')
        self.assertTrue(out.endswith('sensor healthy autostart=off\n'))

    def test_bad_service(self):
        out = run('service disable\nservice status absent\nservice stop sensor extra\n'
                  'service stop absent\nservice list\n')
        self.assertEqual(out.count('Unknown service: absent'), 2)
        self.assertEqual(out.count('Usage:'), 2)
        self.assertEqual(out.count('healthy autostart=on'), 2)

    def test_help(self):
        full = run("help\n")
        minimal = run("help\n", "minimal")
        for name in ["ps", "free", "help", "exit", "uptime", "version", "reboot"]:
            self.assertIn("\n" + name + " - ", minimal)
        for name in ["service", "demo"]:
            self.assertIn("\n" + name + " - ", full)
            self.assertNotIn("\n" + name + " - ", minimal)

    def test_bad_arguments(self):
        out = run("demo stage now\nservice stop now extra\nservice\t  list\nreboot now\ndemo status\n")
        self.assertEqual(out.count("Usage:"), 2)
        self.assertIn("sensor healthy autostart=on", out)
        self.assertIn("confirmed=A stable", out)
        self.assertEqual(out.count("Linux host"), 1)

    def test_services(self):
        out = run("service stop\nservice start\nservice restart\nservice list\n")
        self.assertEqual(out.count("stopped autostart=on"), 2)
        self.assertEqual(out.count("sensor healthy autostart=on\ntelemetry healthy autostart=on"), 3)
        self.assertIn("Unknown", run("service list\n", "minimal"))

    def test_rollback(self):
        out = run('demo stage\nreboot\nreboot\n')
        self.assertEqual([s for s in out.splitlines() if s.startswith('model')], [
            'model running=A confirmed=A staged',
            'model running=B confirmed=A trial',
            'model running=A confirmed=A stable'])

    def test_confirm_and_reverse(self):
        out = run('demo stage\nreboot\ndemo confirm\nreboot\ndemo stage\nreboot\nreboot\n')
        self.assertIn('running=A confirmed=B trial', out)
        self.assertEqual(out.count('running=B confirmed=B stable'), 3)

    def test_invalid_transitions(self):
        out = run('demo confirm\ndemo stage\ndemo confirm\ndemo stage\nreboot\ndemo stage\n')
        self.assertEqual(out.count('No running trial'), 2)
        self.assertEqual(out.count('Busy:'), 2)

    def test_minimal(self):
        out = run('help\ndemo stage\nreboot\n', 'minimal')
        self.assertNotIn('demo', out)
        self.assertNotIn('model', out)
        self.assertIn('Unknown', out)

    def test_input(self):
        out = run(' '*96 + 'reboot\nexit\0\n  version \r\n\t\nexit\nversion\n')
        self.assertEqual(out.count('Invalid line'), 2)
        self.assertEqual(out.count('Linux host'), 1)
        self.assertEqual(out.count('0.5.1-dev'), 1)

    def test_diagnostics(self):
        out = run('ps\nfree\nuptime')
        self.assertIn('Linux PID', out)
        self.assertIn('peak RSS', out)
        self.assertRegex(out, r'\d+ ms')

    def test_unknown(self):
        self.assertIn('Unexpected arguments', run('reboot now\n'))


if __name__ == '__main__':
    unittest.main(verbosity=2)
