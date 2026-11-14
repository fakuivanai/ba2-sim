# SPDX-License-Identifier: GPL-3.0-or-later
"""Check recovery without changing completed execution outcomes."""
import json
from pathlib import Path
import tempfile
import unittest

from run import read_journal


class JournalChecks(unittest.TestCase):
    def setUp(self):
        self.directory = tempfile.TemporaryDirectory()
        self.addCleanup(self.directory.cleanup)
        self.path = Path(self.directory.name) / 'results.jsonl'
        self.record = {'id': 'case', 'runtime': None, 'passed': False}
        self.line = (json.dumps(self.record) + '\n').encode()
        self.planned = {('case', None)}

    def test_preserves_a_failed_completed_execution(self):
        self.path.write_bytes(self.line)
        self.assertEqual(read_journal(self.path, self.planned), [self.record])
        self.assertEqual(self.path.read_bytes(), self.line)

    def test_preserves_and_removes_only_an_incomplete_final_write(self):
        tail = b'{"id":"interrupted'
        self.path.write_bytes(self.line + tail)
        self.assertEqual(read_journal(self.path, self.planned), [self.record])
        self.assertEqual(self.path.read_bytes(), self.line)
        saved = list(self.path.parent.glob('interrupted-journal-tail-*.bin'))
        self.assertEqual(len(saved), 1)
        self.assertEqual(saved[0].read_bytes(), tail)

    def test_rejects_corruption_in_a_completed_line(self):
        data = self.line + b'broken\n'
        self.path.write_bytes(data)
        with self.assertRaises(ValueError):
            read_journal(self.path, self.planned)
        self.assertEqual(self.path.read_bytes(), data)

    def test_rejects_a_duplicate_execution(self):
        self.path.write_bytes(self.line * 2)
        with self.assertRaises(ValueError):
            read_journal(self.path, self.planned)

    def test_rejects_an_execution_outside_the_population(self):
        self.path.write_bytes(self.line)
        with self.assertRaises(ValueError):
            read_journal(self.path, {('different', None)})

    def test_accepts_a_complete_last_record_without_a_newline(self):
        self.path.write_bytes(self.line.rstrip(b'\n'))
        self.assertEqual(read_journal(self.path, self.planned), [self.record])
        self.assertEqual(self.path.read_bytes(), self.line)


if __name__ == '__main__':
    unittest.main()
