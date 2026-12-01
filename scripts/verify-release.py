#!/usr/bin/env python3
"""Validate release metadata and literal solution/project references (not a compiler)."""
import re
import sys
from pathlib import Path
from xml.etree import ElementTree as ET

ROOT = Path(__file__).resolve().parent.parent

def require(condition, message):
    if not condition:
        raise SystemExit(message)

require(len(sys.argv) == 2, 'Usage: verify-release.py v1.4.0')
tag = sys.argv[1]
match = re.fullmatch(r'v(0|[1-9][0-9]*)\.(0|[1-9][0-9]*)\.(0|[1-9][0-9]*)', tag)
require(match is not None, 'Expected a stable version tag vMAJOR.MINOR.PATCH')
parts = match.groups()
require(all(int(part) <= 65535 for part in parts), 'Windows version number exceeds 65535')
version = '.'.join(parts)
header = (ROOT / 'player_version.h').read_text(encoding='ascii')
expected = dict(zip(('MAJOR','MINOR','PATCH'), parts))
expected.update(NUM=','.join(parts)+',0', STR=f'"{version}"', FILE_VERSION_STR=f'"{version}.0"')
for key, value in expected.items():
    macro = 'MODS3M_FILE_VERSION_STR' if key == 'FILE_VERSION_STR' else 'MODS3M_VERSION_' + key
    require(re.search(r'^#define\s+' + macro + r'\s+' + re.escape(value) + r'\s*$', header, re.M), f'Mismatched {macro}')
rc = (ROOT / 'player_resources.rc').read_text(encoding='utf-8-sig')
for value in ('FILEVERSION MODS3M_VERSION_NUM','PRODUCTVERSION MODS3M_VERSION_NUM','VALUE "ProductVersion", MODS3M_VERSION_STR','VALUE "FileVersion", MODS3M_FILE_VERSION_STR'):
    require(value in rc, 'Resource version reference missing: '+value)
notes = ROOT / 'docs/releases' / (tag + '.md')
require(notes.is_file() and f'ModS3MPlayer {version}' in notes.read_text(encoding='utf-8'), 'Release notes missing or mismatched')
require(f'## {version}' in (ROOT / 'CHANGELOG.md').read_text(encoding='utf-8'), 'Changelog version missing')
for language in ('DE','EN'):
    path = ROOT / 'docs' / f'ModS3MPlayer_Reference_{language}.pdf'
    require(path.is_file() and path.read_bytes().startswith(b'%PDF-'), f'Invalid or missing reference: {path.name}')
sln = (ROOT / 'ModS3MPlayer.sln').read_text(encoding='utf-8-sig')
projects = re.findall(r'Project\([^\r\n]+?=\s*"[^"]+",\s*"([^"]+\.vcxproj)"', sln)
require(projects, 'No C++ projects found')
for rel in projects:
    p = ROOT / rel.replace('\\','/')
    require(p.is_file(), f'Missing solution project: {rel}')
    count = 0
    for e in ET.parse(p).iter():
        if e.tag.rsplit('}',1)[-1] not in ('ClCompile','ClInclude','ResourceCompile','Image','None','ProjectReference') or 'Include' not in e.attrib:
            continue
        inc = e.attrib['Include']
        require('$(' not in inc and '*' not in inc, f'Nonliteral project path requires review: {inc}')
        require((p.parent / inc.replace('\\','/')).is_file(), f'{rel}: missing {inc}')
        count += 1
    filters = Path(str(p)+'.filters')
    if filters.is_file():
        ET.parse(filters)
    print(f'{rel}: {count} literal project references OK')
print(f'{tag}: version metadata, resource references, notes, PDF signatures and project paths OK (no native build)')
