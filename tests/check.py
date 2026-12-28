import subprocess
import unittest


def run(commands, name='eveningos'):
    return subprocess.run(['./' + name], input=commands, capture_output=True,
                          text=True, check=True, timeout=4).stdout


class Host(unittest.TestCase):
    def test_services(self):
        out = run("service stop\nservice start\nservice restart\nservice list\n")
        self.assertEqual(out.count("[demo] stopped"), 2)
        self.assertEqual(out.count("sensor [demo] healthy\ntelemetry [demo] healthy"), 3)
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
        self.assertEqual(out.count('0.3.0-dev'), 1)

    def test_diagnostics(self):
        out = run('ps\nfree\nuptime')
        self.assertIn('Linux PID', out)
        self.assertIn('peak RSS', out)
        self.assertRegex(out, r'\d+ ms')

    def test_unknown(self):
        self.assertIn('Unknown', run('reboot now\n'))


if __name__ == '__main__':
    unittest.main(verbosity=2)
