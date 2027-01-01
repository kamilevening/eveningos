import subprocess
import unittest


def session(*commands, exe="eveningos"):
    result = subprocess.run(["./" + exe], input="\n".join(commands) + "\n",
                            capture_output=True, check=True, text=True, timeout=4)
    return result.stdout.splitlines()[1:]


class Storage(unittest.TestCase):
    def test_copy_and_remove_tree(self):
        self.assertEqual(session("cd data", "mkdir d", "mkdir d/sub", "write f hello  world",
                                 "cp 'f' d/sub/", "cat d/sub/f", "cp f d/sub", "rm d",
                                 "rm -r d", "ls", "cat f"),
                         ["hello  world", "vfs: already exists", "vfs: directory not empty",
                          "f", "hello  world"])
        self.assertEqual(session("cd data", "mkdir -- -d", "write -- -f value",
                                 "cp -- -f -d", "cat -- -d/-f", "rm --recursive -- -d",
                                 "rm -r -- -f", "ls"), ["value"])
        self.assertEqual(session("cp /proc/version /data/v", "cat /data/v",
                                 "cp /data/v /proc/other", "rm -r /proc/version"),
                         [session("version")[0], "vfs: read only", "vfs: read only"])

    def test_copy_remove_errors(self):
        self.assertEqual(session("cd data", "write x keep", "cp", "cp x", "cp x y z",
                                 "cp -r x y", "rm -r", "rm -r x y", "rm --recursive /data",
                                 "rm -r /", "cat x", "cat y"),
                         ["Usage: cp SOURCE DEST"] * 3 + ["Unknown option. Try cp -h."] +
                         ["Usage: rm [OPTIONS] PATH"] * 2 + ["vfs: read only"] * 2 +
                         ["keep", "vfs: not found"])

    def test_quoted_text_and_options(self):
        self.assertEqual(session("cd data", 'write -- -h "  hello   world  "', "cat -- -h",
                                 "mv -- -h -r", "cat '-r'", "rm -- -r", "ls"),
                         ["  hello   world  "] * 2)
        self.assertEqual(session("cd data", r'write f "a \"quote\""', "cat f",
                                 "write f -h", "cat f", 'write f ""', "cat f"),
                         ['a "quote"', "-h", ""])

    def test_rejected_input_preserves_files(self):
        self.assertEqual(session("cd data", "mkdir parent", "write parent/f keep",
                                 "rm -z parent", 'write parent/f "oops', "mv parent/f 'bad",
                                 'touch "bad path"', "cat parent/f"),
                         ["Unknown option. Try rm -h.", "Unclosed quote.", "Unclosed quote.",
                          "vfs: invalid path", "keep"])

    def test_proc_and_root(self):
        self.assertEqual(session("cd /proc", "ls", "cd", "pwd", "cat /", "cat /proc",
                                 "mkdir /outside", "rm /proc/version", "cat /proc/unknown"),
                         ["version", "uptime_ms", "/", "vfs: is a directory", "vfs: is a directory",
                          "vfs: not found", "vfs: read only", "vfs: not found"])

    def test_destination_length_after_appending_name(self):
        directory = "d"*74
        self.assertEqual(session("cd data", "mkdir "+directory, "write f abc",
                                 "mv f "+directory, "cat f", "ls "+directory),
                         ["vfs: path too long", "abc"])

    def test_empty_directory_reuse(self):
        self.assertEqual(session("cd data", "mkdir a", "mv a b", "ls", "rm b", "touch b",
                                 "ls", "rm b", "mkdir b", "ls"), ["b/", "b", "b/"])

    def test_touch_and_preserve(self):
        self.assertEqual(session("cd data", "touch .state", "cat .state", "write .state old",
                                 "touch .state", "cat .state", "ls", "rm .state", "ls"),
                         ["", "old", ".state"])

    def test_directory_lifecycle(self):
        self.assertEqual(session("cd data", "mkdir a", "mkdir a", "mkdir a/b",
                                 "touch a/b/c", "rm a", "rm a/b", "rm a/b/c", "rm a/b",
                                 "rm a", "rm a", "ls"),
                         ["vfs: already exists", "vfs: directory not empty",
                          "vfs: directory not empty", "vfs: not found"])

    def test_missing_parents(self):
        self.assertEqual(session("cd data", "mkdir a/b", "touch a/b", "write a/b c",
                                 "touch a", "mkdir a/b", "touch a/b", "write a/b c", "ls"),
                         ["vfs: not found"]*3 + ["vfs: not a directory"]*3 + ["a"])

    def test_type_errors(self):
        self.assertEqual(session("cd data", "mkdir dir", "touch dir", "write dir text",
                                 "cat dir", "touch f", "ls f", "cd f", "mkdir f", "pwd"),
                         ["vfs: is a directory"]*3 + ["vfs: not a directory"]*2 +
                         ["vfs: already exists", "/tmp"])

    def test_file_rename_into_directory(self):
        self.assertEqual(session("cd data", "write a hello", "mkdir dest", "mv a b",
                                 "cat a", "mv b dest/", "cat dest/b", "ls", "ls dest"),
                         ["vfs: not found", "hello", "dest/", "b"])

    def test_directory_tree_and_prefix_sibling(self):
        self.assertEqual(session("cd data", "mkdir a", "mkdir a/b", "write a/b/file hello",
                                 "write ab keep", "mkdir dest", "mv a dest", "cat dest/a/b/file",
                                 "mv dest/a longer-name", "ls dest", "mv longer-name z",
                                 "cat z/b/file", "cat ab", "ls a"),
                         ["hello", "hello", "keep", "vfs: not found"])

    def test_mixed_paths(self):
        self.assertEqual(session("cd data", "mkdir one", "mkdir two", "cd one", "write x X",
                                 "mv\tx\t ../two//./y", "mv /data/two/y .", "cat y",
                                 "mv y /data", "cat ../y"), ["X", "X"])

    def test_file_collision_preserves_both(self):
        self.assertEqual(session("cd data", "write a old", "write b new", "mv a b", "mv a a",
                                 "cat a", "cat b"), ["vfs: already exists"]*2 + ["old", "new"])

    def test_directory_collision_preserves_both(self):
        self.assertEqual(session("cd data", "mkdir a", "write a/f old", "mkdir d", "mkdir d/a",
                                 "write d/a/f new", "mv a d", "cat a/f", "cat d/a/f"),
                         ["vfs: already exists", "old", "new"])

    def test_invalid_moves(self):
        self.assertEqual(session("cd data", "touch a", "mv a missing/", "mv a missing/new",
                                 "mv a a/child", "mv missing a2", "mv a/ b", "ls"),
                         ["vfs: not found", "vfs: not found", "vfs: invalid path",
                          "vfs: not found", "vfs: not a directory", "a"])

    def test_descendant_move(self):
        self.assertEqual(session("cd data", "mkdir a", "mkdir a/b", "write a/b/f data",
                                 "mv a a/b", "mv a a/b/c", "cat a/b/f"),
                         ["vfs: invalid path", "vfs: invalid path", "data"])

    def test_busy_directories(self):
        self.assertEqual(session("cd data", "mkdir d", "mkdir d/sub", "cd d/sub",
                                 "mv /data/d /data/e", "mv . ../renamed", "rm /data/d", "pwd"),
                         ["vfs: path in use"]*3 + ["/tmp/d/sub"])

    def test_readonly_and_cross_mount(self):
        self.assertEqual(session("touch /proc/x", "mv /proc/version /proc/x", "touch /data/f",
                                 "mv /data/f /proc", "mv /proc/version /data", "mv /data /proc",
                                 "mv /data/f /", "ls /data"),
                         ["vfs: read only"]*2 + ["vfs: cross-volume move"]*2 +
                         ["vfs: read only"]*2 + ["f"])

    def test_tree_length_preflight(self):
        key = "x"*71
        self.assertEqual(session("cd data", "mkdir a", "write a/f good", "touch a/"+key,
                                 "mv a longer", "cat a/f", "ls a", "ls longer"),
                         ["vfs: path too long", "good", "f", key, "vfs: not found"])

    def test_exact_path_limit(self):
        key = "x"*75
        self.assertEqual(session("cd data", "touch "+key, "touch "+key+"z",
                                 "mv "+key+" ok", "ls"), ["vfs: path too long", "ok"])

    def test_full_volume_rename_and_reuse(self):
        files = ["touch f"+str(i) for i in range(12)]
        self.assertEqual(session("cd data", *files, "touch x", "mv f0 new", "write new kept",
                                 "touch new", "cat new", "rm f1", "mkdir sub", "ls sub"),
                         ["vfs: no space", "kept"])

    def test_invalid_arguments(self):
        self.assertEqual(session("mv", "mv x", "mv x y z", "touch", "touch x y",
                                 "touch /data/x/", "pwd arg", "ls /data"),
                         ["Usage: mv SOURCE DEST"]*3 + ["Usage: touch FILE"]*2 + ["vfs: invalid path"] +
                         ["Unexpected arguments. Try help."])

    def test_vfs_help(self):
        names = [line.split(" - ")[0] for line in session("help")]
        for name in "ls pwd cat cd mkdir rm write touch mv cp echo".split():
            self.assertEqual(names.count(name), 1)

    def test_paths(self):
        self.assertEqual(session("ls", "cd data", "mkdir config", "ls", "cd config",
                                 "write settings mode  2", "cat ../config/settings", "pwd",
                                 "rm settings", "cd ..", "rm config", "ls"),
                         ["bin/", "etc/", "var/", "tmp/", "dev/", "proc/", "config/", "mode  2", "/tmp/config"])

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
                          "vfs: path in use", "vfs: not a directory", "/tmp/d"])


if __name__ == "__main__":
    unittest.main()
