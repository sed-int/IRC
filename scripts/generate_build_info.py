#!/usr/bin/env python3
"""Generate stable build metadata; requires only Python's standard library."""
import argparse
import datetime
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
import tempfile

root = Path(__file__).resolve().parent.parent
parser = argparse.ArgumentParser()
parser.add_argument('--version', default=(root / 'VERSION').read_text().strip())
parser.add_argument('--revision', default='')
parser.add_argument('--print-revision', action='store_true')
args = parser.parse_args()
if not re.fullmatch(r'[A-Za-z0-9._+\-]+', args.version):
    parser.error('version must contain only letters, digits, dot, plus, underscore or dash')
revision = args.revision
if not revision:
    try:
        top = subprocess.check_output(['git', 'rev-parse', '--show-toplevel'], cwd=root, stderr=subprocess.DEVNULL).decode().strip()
        if Path(top).resolve() != root:
            raise OSError('source archive is inside a different repository')
        revision = subprocess.check_output(['git', 'rev-parse', '--short=12', 'HEAD'], cwd=root, stderr=subprocess.DEVNULL).decode().strip()
        if subprocess.check_output(['git', 'status', '--porcelain'], cwd=root, stderr=subprocess.DEVNULL):
            revision += '-dirty'
    except (OSError, subprocess.CalledProcessError):
        revision = 'unknown'
if not re.fullmatch(r'[A-Za-z0-9._+\-]+', revision):
    parser.error('invalid revision')
if args.print_revision:
    print(revision)
    raise SystemExit(0)
epoch = os.environ.get('SOURCE_DATE_EPOCH') or None
try:
    fixed_time = datetime.datetime.fromtimestamp(int(epoch), datetime.timezone.utc) if epoch is not None else None
except (ValueError, OverflowError, OSError):
    parser.error('invalid SOURCE_DATE_EPOCH')
digest = hashlib.sha256(json.dumps([args.version, revision, epoch]).encode())
inputs = [root / 'VERSION', root / 'Makefile', Path(__file__)]
for directory in ['includes', 'srcs', 'third_party']:
    inputs.extend(p for p in (root / directory).rglob('*') if p.suffix in ('.hpp', '.h', '.cpp'))
for path in sorted(inputs):
    digest.update(str(path.relative_to(root)).encode())
    digest.update(path.read_bytes())
key = '// inputs: ' + digest.hexdigest()
directory = root / '.build'
directory.mkdir(exist_ok=True)
destination = directory / 'BuildInfo.generated.hpp'
if destination.exists() and destination.read_text().splitlines()[0] == key:
    raise SystemExit(0)
timestamp = fixed_time or datetime.datetime.now(datetime.timezone.utc)
content = key + '\n#pragma once\n'
for name, value in [('VERSION', args.version), ('REVISION', revision), ('UTC', timestamp.strftime('%Y-%m-%dT%H:%M:%SZ'))]:
    content += '#define IRC_BUILD_' + name + ' ' + json.dumps(value) + '\n'
with tempfile.NamedTemporaryFile(mode='w', dir=directory, delete=False) as output:
    output.write(content)
    temporary = output.name
os.replace(temporary, destination)
