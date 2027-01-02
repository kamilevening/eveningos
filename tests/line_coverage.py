"""Merge GCC line counts across targets and template instantiations."""
import json
from pathlib import Path
import subprocess
import sys

root = Path(__file__).resolve().parents[1]
build = Path(sys.argv[1]).resolve()
lines = {}
for notes in sorted(build.rglob('*.gcno')):
    if "CompilerIdCXX" in notes.parts:
        continue
    report = json.loads(subprocess.check_output(['gcov', '-jt', notes]))
    for src in report['files']:
        path = (Path(report['current_working_directory']) / src['file']).resolve()
        try:
            relative = path.relative_to(root)
        except ValueError:
            continue
        if relative.parts[0] not in {'core', 'system', 'include', 'platforms', 'osal', 'hal', 'modules', 'apps'}:
            continue
        for item in src['lines']:
            counts = lines.setdefault(relative, {})
            number = item['line_number']
            counts[number] = counts.get(number, 0) + item['count']

if not lines:
    sys.exit('No project coverage data. Run make coverage with GCC and matching gcov.')
print('Executed / instrumented lines    File and uncovered lines')
total = hit = 0
for path, counts in sorted(lines.items()):
    missing = sorted(n for n, count in counts.items() if not count)
    covered = len(counts) - len(missing)
    print(f'{covered:5} / {len(counts):4}   {100*covered/len(counts):5.1f}%   {path}',
          ','.join(map(str, missing)))
    total += len(counts)
    hit += covered
print(f'{hit:5} / {total:4}   {100*hit/total:5.1f}%   Total')
