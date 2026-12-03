#!/usr/bin/env python3
"""Verify metadata in a source archive without Git and stable incremental builds."""
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import unittest


class BuildInfoTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory(prefix='irc-build-info-')
        self.addCleanup(self.temp.cleanup)
        self.root = Path(self.temp.name)
        (self.root / 'scripts').mkdir()
        shutil.copy(Path(__file__).resolve().parent.parent / 'scripts/generate_build_info.py',
                    self.root / 'scripts')
        (self.root / 'VERSION').write_text('0.1.0\n')
        (self.root / 'Makefile').write_text('all:\n')
        (self.root / 'srcs').mkdir()
        (self.root / 'srcs/main.cpp').write_text('int main() {}\n')
        self.header = self.root / '.build/BuildInfo.generated.hpp'

    def generate(self, *args, epoch='0'):
        env = os.environ.copy()
        env['SOURCE_DATE_EPOCH'] = epoch
        return subprocess.run([sys.executable, str(self.root / 'scripts/generate_build_info.py'), *args],
                              cwd=self.root, env=env, capture_output=True, text=True)

    def test_archive_and_reproducible_timestamp(self):
        result = self.generate()
        self.assertEqual(result.returncode, 0, result.stderr)
        text = self.header.read_text()
        self.assertIn('"unknown"', text)
        self.assertIn('"1970-01-01T00:00:00Z"', text)
        self.assertIn('"0.1.0"', text)

    def test_archive_does_not_borrow_enclosing_repository_revision(self):
        subprocess.run(['git', 'init', '-q', str(self.root)], check=True)
        subprocess.run(['git', '-C', str(self.root), '-c', 'user.name=Test',
                        '-c', 'user.email=test@example.invalid', 'commit',
                        '--quiet', '--allow-empty', '-m', 'fixture'], check=True)
        archive = self.root / 'archive'
        archive.mkdir()
        for name in ['scripts', 'VERSION', 'Makefile', 'srcs']:
            (self.root / name).rename(archive / name)
        self.root = archive
        self.header = archive / '.build/BuildInfo.generated.hpp'
        result = self.generate()
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIn('"unknown"', self.header.read_text())

    def test_noop_preserves_header_but_source_change_updates_it(self):
        self.assertEqual(self.generate('--revision', 'abc123').returncode, 0)
        original = self.header.read_text()
        os.utime(self.header, ns=(1000000000, 1000000000))
        self.assertEqual(self.generate('--revision', 'abc123').returncode, 0)
        self.assertEqual(self.header.stat().st_mtime_ns, 1000000000)
        (self.root / 'srcs/main.cpp').write_text('int main() { return 0; }\n')
        self.assertEqual(self.generate('--revision', 'abc123').returncode, 0)
        self.assertNotEqual(self.header.read_text(), original)

    def test_overrides_and_invalid_inputs(self):
        result = self.generate('--version', '2.0.0-rc1', '--revision', 'release-2', epoch='')
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIn('"2.0.0-rc1"', self.header.read_text())
        self.assertIn('"release-2"', self.header.read_text())
        for args in [('--version', 'bad"value'), ('--revision', 'bad\nvalue')]:
            self.assertNotEqual(self.generate(*args).returncode, 0)
        self.assertNotEqual(self.generate(epoch='bad').returncode, 0)


if __name__ == '__main__':
    unittest.main()
