from pathlib import Path
from xml.etree import ElementTree as ET
import zipfile,re
R=Path(__file__).parent
sln=(R/'ModS3MPlayer.sln').read_text(encoding='utf-8-sig')
for rel in re.findall(r'Project\([^\r\n]+?=\s*"[^"]+",\s*"([^"]+\.vcxproj)"',sln):
    p=R/rel.replace('\\','/')
    assert p.is_file(),f'solution project missing: {p}'
    print('SLN ->',p.relative_to(R))
for project in [R/'ModS3MPlayer.vcxproj',R/'third_party/openmpt/build/vs2022win7/libopenmpt-mod-s3m.vcxproj']:
    tree=ET.parse(project)
    incs=[]
    for e in tree.iter():
        if 'Include' not in e.attrib: continue
        if e.tag.rsplit('}',1)[-1] not in ('ClCompile','ClInclude','ResourceCompile','Image','None','ProjectReference'): continue
        p=Path(project.parent/e.attrib['Include'].replace('\\','/'))
        if not p.is_file():
            incs.append((e.attrib['Include'],str(p)))
    assert not incs,f'{project}: {incs[:10]}'
    print('Project OK:',project.relative_to(R))
    ff=Path(str(project)+'.filters')
    assert ff.is_file(),ff
    ET.parse(ff)
    print('Filters OK:',ff.relative_to(R))
p=R/'third_party/openmpt/build/svn_version/svn_version.h'
assert p.is_file() and 'OPENMPT_VERSION_REVISION 25841' in p.read_text(encoding='utf8')
print('Official OpenMPT 0.8.10 version header OK')
