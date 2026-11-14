#!/usr/bin/env python3
"""Check continuation guards without executing compilers or test programs."""
import json
from pathlib import Path
from tempfile import TemporaryDirectory
from types import SimpleNamespace
import unittest
from unittest.mock import patch

from campaign import Campaign
from common import digest


class CampaignGuards(unittest.TestCase):
    def test_portable_campaign_requires_host_contract(self):
        with self.assertRaisesRegex(ValueError, 'require --host-manifest'):
            Campaign(SimpleNamespace(profile=['portable-aligned'], host_manifest=None))

    def test_duplicate_profile_cannot_inflate_counts(self):
        with self.assertRaisesRegex(ValueError, 'only once'):
            Campaign(SimpleNamespace(profile=['ba-abi', 'ba-abi']))

    def test_target_only_rejects_modified_source(self):
        with TemporaryDirectory() as name:
            directory = Path(name)
            source = directory / 'program.c'
            source.write_text('int main(void) { return 0; }\n')
            receipt = dict(source_sha256=digest(source))
            (directory / 'input.json').write_text(json.dumps(receipt))
            source.write_text('int main(void) { return 1; }\n')
            campaign = Campaign.__new__(Campaign)
            campaign.args = SimpleNamespace(stage='target', wait_inputs=False, pause_file=None)
            campaign.profiles = ['portable-aligned']
            campaign.seeds = [1]
            campaign.directory = lambda profile, seed: directory
            with self.assertRaisesRegex(ValueError, 'recorded program changed'):
                campaign.run()

    def replay_fixture(self, directory):
        config = directory / 'old-native' / 'O0'
        config.mkdir(parents=True)
        elf = config / 'program.elf'
        elf.write_bytes(b'original executable placeholder')
        previous = dict(status='passed', elf_sha256=digest(elf))
        (config / 'result.json').write_text(json.dumps(previous))
        (config / 'stdout.log').write_text('checksum = 1234\n')
        campaign = Campaign.__new__(Campaign)
        campaign.args = SimpleNamespace(replay=True)
        campaign.directory = lambda profile, seed: directory
        receipt = dict(status='generated', source_sha256='source identity',
            oracle=dict(checksum=0x1234))
        return campaign, config, receipt

    def test_replay_rejects_modified_elf_before_archiving(self):
        with TemporaryDirectory() as name:
            campaign, config, receipt = self.replay_fixture(Path(name))
            (config / 'program.elf').write_bytes(b'changed executable')
            with self.assertRaisesRegex(ValueError, 'recorded ELF changed'):
                campaign.target('portable-aligned', 1, receipt)
            self.assertTrue((config / 'result.json').is_file())
            self.assertFalse((config / 'history').exists())
            self.assertEqual((config / 'stdout.log').read_text(), 'checksum = 1234\n')

    def test_interrupted_replay_cannot_reuse_old_pass(self):
        with TemporaryDirectory() as name:
            campaign, config, receipt = self.replay_fixture(Path(name))
            def interrupted(directory, result, reference_probe):
                (directory / 'stdout.log').write_text('partial new output')
                raise RuntimeError('simulated interruption')
            campaign.execute = interrupted
            with self.assertRaisesRegex(RuntimeError, 'simulated interruption'):
                campaign.target('portable-aligned', 1, receipt)
            self.assertFalse((config / 'result.json').exists())
            archived = list((config / 'history').glob('*/result.json'))
            self.assertEqual(len(archived), 1)
            self.assertEqual(json.loads(archived[0].read_text())['status'], 'passed')
            self.assertEqual((archived[0].parent / 'stdout.log').read_text(), 'checksum = 1234\n')
            self.assertEqual(digest(archived[0].parent / 'program.elf'),
                json.loads(archived[0].read_text())['elf_sha256'])
            class RebuildFailure:
                def __init__(self):
                    self.commands = []
                def run(self, command, *args, **kwargs):
                    self.commands.append(command)
                    return dict(exit_code=99)
            campaign.args.replay = False
            campaign.args.timeout = 1
            campaign.leaves = RebuildFailure()
            campaign.runtime_files = lambda label: dict(crt0='crt0', init='init')
            campaign.compilers = dict(old='old-gcc', new='new-gcc')
            campaign.runtime = Path('runtime')
            results = campaign.target('portable-aligned', 1, receipt)
            self.assertEqual(len(campaign.leaves.commands), 12)
            self.assertTrue(all(result['status'] == 'compile_error' for result in results))

    def test_interrupted_archive_is_not_a_completed_history_receipt(self):
        with TemporaryDirectory() as name:
            campaign, config, receipt = self.replay_fixture(Path(name))
            def interrupted_copy(source, target):
                target.write_bytes(b'partial archive')
                raise RuntimeError('simulated archive interruption')
            with patch('campaign.shutil.copy2', side_effect=interrupted_copy):
                with self.assertRaisesRegex(RuntimeError, 'archive interruption'):
                    campaign.target('portable-aligned', 1, receipt)
            self.assertTrue((config / 'result.json').is_file())
            self.assertEqual((config / 'stdout.log').read_text(), 'checksum = 1234\n')
            self.assertFalse(list((config / 'history').glob('*/result.json')))


if __name__ == '__main__':
    unittest.main()
