# SPDX-License-Identifier: GPL-3.0-or-later
"""Check the oracle with arithmetic identities and independently known edges."""
import unittest
from itertools import islice

from catalogue import catalogue
from cases import MASK, PAIRS, RAM, WORDS, binary, build, division, recipes, relation, shift, signed, unary
from implementation_coverage import implementation
from run import compare


class OracleChecks(unittest.TestCase):
    def test_wrapping(self):
        self.assertEqual(binary('add', MASK, 1), 0)
        self.assertEqual(binary('sub', 0, 1), MASK)
        self.assertEqual(binary('mul', 0x80000001, 3), 0x80000003)
        self.assertEqual(binary('nand', 0xff00ff00, 0x0ff00ff0), 0xf0fff0ff)

    def test_signed_and_unsigned_are_distinct(self):
        self.assertTrue(relation('lts', MASK, 0))
        self.assertFalse(relation('ltu', MASK, 0))
        self.assertTrue(relation('ltu', 0x80000000, MASK))
        self.assertFalse(relation('ges', 0x80000000, MASK))

    def test_division_rounds_toward_zero(self):
        self.assertEqual(signed(division('sdiv', -7, 3, 32)), -2)
        self.assertEqual(signed(division('smod', -7, 3, 32)), -1)
        for left in range(-31, 32):
            for right in range(-9, 10):
                if right == 0:
                    continue
                quotient = signed(division('sdiv', left, right, 32))
                remainder = signed(division('smod', left, right, 32))
                self.assertEqual(quotient * right + remainder, left)
                self.assertLess(abs(remainder), abs(right))
                self.assertTrue(remainder == 0 or (remainder < 0) == (left < 0))

    def test_nonportable_division_is_excluded(self):
        with self.assertRaises(ValueError):
            division('udiv', 7, 0, 32)
        with self.assertRaises(ValueError):
            division('sdiv', 0x80000000, MASK, 32)

    def test_shifts_and_rotations(self):
        self.assertEqual(shift('sra', 0x80000001, 31), MASK)
        self.assertEqual(shift('srl', 0x80000001, 31), 1)
        self.assertEqual(shift('ror', 1, 1), 0x80000000)
        self.assertEqual(shift('ror', 0x12345678, 0), 0x12345678)
        for count in range(32):
            value = shift('ror', 0x89abcdef, count)
            self.assertEqual(shift('ror', value, (32 - count) & 31), 0x89abcdef)

    def test_bit_operations(self):
        self.assertEqual(unary('bitrev', 0x01234567), 0xe6a2c480)
        self.assertEqual(unary('swab', 0x01234567), 0x67452301)
        self.assertEqual(unary('ff1', 0x80000000), 32)
        self.assertEqual(unary('ff1', 0), 0)
        self.assertEqual(unary('extbs', 0x12345680), 0xffffff80)
        self.assertEqual(unary('exths', 0x12348000), 0xffff8000)

    def test_tiny_two_operand_alias(self):
        case = build({
            'kind': 'binary', 'form': 'bt.add', 'operation': 'add',
            'registers': {'D': 4, 'A': 4, 'B': 5}, 'immediates': {},
            'left': 7, 'right': 9,
        })
        self.assertEqual(case['initial']['registers']['4'], 7)
        self.assertEqual(case['expect']['registers']['4'], 14)

    def test_dispatch_does_not_invent_carry_support(self):
        declared = implementation()
        ordinary = declared['dispatch_declared_ordinary_operand_raw_forms']
        self.assertNotIn('bn.bc', ordinary)
        self.assertNotIn('bn.bo', ordinary)
        self.assertIn('bw.ja', ordinary)
        forms, _ = catalogue()
        self.assertEqual(len(forms), 250)

    def test_seeded_operands_retain_edges_and_repeat(self):
        forms, letters = catalogue()
        first = list(islice(recipes(forms['bn.add'], letters, 1), 32))
        repeated = list(islice(recipes(forms['bn.add'], letters, 1), 32))
        different = list(islice(recipes(forms['bn.add'], letters, 2), 32))
        values = lambda cases: [(case['left'], case['right']) for case in cases]
        self.assertEqual(first, repeated)
        self.assertEqual(values(first[:12]), list(PAIRS))
        self.assertEqual(values(first[:12]), values(different[:12]))
        self.assertNotEqual(values(first[12::2]), values(different[12::2]))
        self.assertEqual(values(first[13::2]), [(WORDS[0], value) for value in WORDS[:10]])

    def test_atomic_add_known_wrap_and_sign_edges(self):
        for flag in (False, True):
            for old, operand, value in ((MASK, 1, 0), (0x7fffffff, 1, 0x80000000)):
                case = build(dict(kind='atomic', operation='aadd', form='bn.aadd',
                    address=RAM + 0x100, left=old, right=operand, preflag=flag))
                self.assertEqual(case['profile'], 'compiler')
                self.assertEqual(case['expect']['registers']['1'], 0x44000000)
                self.assertEqual(case['expect']['registers']['3'], value)
                self.assertEqual(case['expect']['memory'][str(RAM + 0x100)], f'{value:08x}')
                self.assertEqual(case['expect']['flag'], flag)

    def test_compare_exchange_success_is_unknown_and_replaces_memory(self):
        for flag in (False, True):
            case = build(dict(kind='atomic', operation='cmpxchg', form='bn.cmpxchg',
                address=RAM + 0x100, left=0x12345678, right=0x89abcdef,
                expected=0x12345678, preflag=flag))
            self.assertEqual(case['profile'], 'compiler')
            self.assertEqual(case['expect']['registers']['1'], 0x44000000)
            self.assertIsNone(case['expect']['registers']['3'])
            self.assertEqual(case['expect']['memory'][str(RAM + 0x100)], '89abcdef')
            self.assertFalse(case['expect']['flag'])

    def test_compare_exchange_failure_returns_old_memory(self):
        case = build(dict(kind='atomic', operation='cmpxchg', form='bn.cmpxchg',
            address=RAM + 0x100, left=MASK, right=0x89abcdef,
            expected=0, preflag=False))
        self.assertEqual(case['profile'], 'compiler')
        self.assertEqual(case['expect']['registers']['1'], 0x44000000)
        self.assertEqual(case['expect']['registers']['3'], MASK)
        self.assertEqual(case['expect']['memory'][str(RAM + 0x100)], 'ffffffff')
        self.assertTrue(case['expect']['flag'])

    def test_explicit_profile_must_be_returned_by_adapter(self):
        case = {'profile': 'compiler', 'expect': {'status': 'step'}}
        for returned, count in [('compiler', 0), ('chip', 1), (None, 1)]:
            actual = {'status': 'step', 'profile': returned, 'registers': [0] * 32}
            self.assertEqual(len(compare(case, actual, b'', b'')), count)

    def test_unknown_register_is_required_and_diagnostics_are_nullable(self):
        for expected, actual, count in ((None, None, 0), (None, 0, 1), (0, None, 1)):
            case = {'expect': {'status': 'step', 'registers': {'3': expected}}}
            registers = [0] * 32
            registers[3] = actual
            differences = compare(case, {'status': 'step', 'registers': registers}, b'', b'')
            self.assertEqual(len(differences), count)


if __name__ == '__main__':
    unittest.main()
