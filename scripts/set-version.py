#!/usr/bin/env python3

import re
import sys
from pathlib import Path

if len(sys.argv) != 2:
    sys.exit("Usage: set-version.py 1.4.0")

version = sys.argv[1]

if not re.fullmatch(r"(0|[1-9][0-9]*)\.(0|[1-9][0-9]*)\.(0|[1-9][0-9]*)", version):
    sys.exit("Invalid version number")

major, minor, patch = map(int, version.split("."))

if max(major, minor, patch) > 65535:
    sys.exit("Version number exceeds Windows limits")

root = Path(__file__).resolve().parent.parent

header = f'''#ifndef MODS3MPLAYER_VERSION_H
#define MODS3MPLAYER_VERSION_H

#define MODS3M_VERSION_MAJOR {major}
#define MODS3M_VERSION_MINOR {minor}
#define MODS3M_VERSION_PATCH {patch}

#define MODS3M_VERSION_NUM {major},{minor},{patch},0
#define MODS3M_VERSION_STR "{version}"
#define MODS3M_FILE_VERSION_STR "{version}.0"

#endif
'''

(root / "player_version.h").write_text(
    header, encoding="ascii"
)

print(f"ModS3MPlayer version set to {version}")
