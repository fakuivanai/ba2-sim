#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Fingerprint the exact simulator source and host build flags."""
import argparse
import hashlib
from pathlib import Path

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--output', type=Path, required=True)
parser.add_argument('--flags', required=True)
parser.add_argument('inputs', nargs='+', type=Path)
args = parser.parse_args()
digest = hashlib.sha256(args.flags.encode())
for path in args.inputs:
    digest.update(str(path).encode())
    digest.update(b'\0')
    digest.update(path.read_bytes())
    digest.update(b'\0')
content = ('// Generated source/build fingerprint.\n'
    + '#define BA2_SOURCE_BUILD_ID "' + digest.hexdigest() + '"\n')
if not args.output.exists() or args.output.read_text() != content:
    args.output.write_text(content)
