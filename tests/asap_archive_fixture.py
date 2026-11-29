"""Build temporary archives from the upstream ASAP examples (not redistributed)."""
from pathlib import Path
import sys,zipfile
from nested_archive_fixture import archive,lha_entry
p=Path(sys.argv[1]); names=['barymag.d15','barymag.md1','spirit1.md2','spirit1.d8','NINJA.FC','Near.sap']
raw=archive(*(lha_entry('music/'+n,(p/n).read_bytes()) for n in names))
Path(sys.argv[2]).write_bytes(raw)
with zipfile.ZipFile(sys.argv[3],'w',zipfile.ZIP_DEFLATED) as z:
    z.writestr('nested.lha',raw)
    for n in reversed(names): z.writestr('outer/'+n,(p/n).read_bytes())
