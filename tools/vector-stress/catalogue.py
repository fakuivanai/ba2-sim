# SPDX-License-Identifier: GPL-3.0-or-later
"""Read the unchanged vendor encoding specification for test generation."""
from pathlib import Path
import hashlib
import re

REPOSITORY = Path(__file__).resolve().parents[2]
TABLE = REPOSITORY / 'cpu/ba2/vendor/ba-isa-ba2.c'


def sha256(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def block(source, name):
    start = re.search(r'\b' + re.escape(name) + r'\[\]\s*=\s*\{', source).end()
    return source[start:source.index('\n};', start)]


def catalogue(path=TABLE):
    source = path.read_text()
    letters = {}
    for match in re.finditer(
        r"\{\s*'([A-Za-z])'\s*,\s*([^,]+),\s*(\d+)\s*,\s*(\d+)\s*\}",
        block(source, 'ba_ba2_letters'),
    ):
        letter, flags, width, shift = match.groups()
        letters[letter] = {
            'width': int(width),
            'shift': int(shift),
            'signed': 'OPTYPE_SIG' in flags,
            'register': 'OPTYPE_REG' in flags and 'OPTYPE_SYM' not in flags,
            'symbolic': 'OPTYPE_SYM' in flags,
        }
    forms = {}
    for match in re.finditer(
        r'\{\s*"([^"\n]+)"\s*,\s*"([^"\n]*)"\s*,\s*"([^"\n]+)"\s*,\s*EF\((\w+)\)',
        block(source, 'ba_ba2_opcodes'),
    ):
        name, operands, encoding, execution = match.groups()
        fields = list(dict.fromkeys(
            letter for letter in operands
            if letter in letters and not letters[letter]['symbolic']
        ))
        forms[name] = {
            'name': name,
            'format': operands,
            'encoding': encoding,
            'execution': execution,
            'fields': fields,
            'immediates': [field for field in fields if not letters[field]['register']],
        }
    return forms, letters


def immediate_bounds(properties):
    width = properties['width']
    scale = 1 << properties['shift']
    if properties['signed']:
        return -(1 << (width - 1)) * scale, ((1 << (width - 1)) - 1) * scale
    return 0, ((1 << width) - 1) * scale


def boundary_immediates(properties):
    low, high = immediate_bounds(properties)
    scale = 1 << properties['shift']
    candidates = [low, low + scale, -scale, 0, scale, high - scale, high]
    for bit in range(properties['width']):
        for value in ((1 << bit) - 1, 1 << bit, (1 << bit) + 1):
            candidates.append(value * scale)
            candidates.append(-value * scale)
    return list(dict.fromkeys(value for value in candidates if low <= value <= high))


def render(form, registers, immediates):
    def operand(match):
        register = match[1]
        if register:
            return 'r' + str(registers[register])
        return str(immediates[match[2]])

    operands = re.sub(r'r([ABDQR])|([A-Za-z])', operand, form['format'])
    return form['name'] + (' ' + operands if operands else '')
