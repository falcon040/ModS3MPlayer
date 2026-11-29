"""Small synthetic non-silent modules for the selected extra OpenMPT loaders."""
from pathlib import Path
import math, struct
P=Path(__file__).parent/'fixtures'/'openmpt_extended';P.mkdir(exist_ok=True)
pack=struct.pack
s=bytes(int(100*math.sin(2*math.pi*i/32))&255 for i in range(1024))
u=bytes(x^128 for x in s)
def write(name,data): (P/name).write_bytes(data)
def chunk(name,data,endian='<'): return name+pack(endian+'I',len(data))+data
# DSMI AMF v14, 1 sample, 1 order, 1 channel, 1 track
b=b'AMF\x0e'+b'AMF Test'.ljust(32,b'\0')+pack('<BBHB',1,1,1,1)+bytes(32)+bytes([125,6])+pack('<HH',64,1)
b+=bytes([1])+b'TestTone'.ljust(32,b'\0')+b'TONE.RAW'.ljust(13,b'\0')+pack('<IIHBII',1,len(s),8363,64,0,len(s))
b+=pack('<HHB',1,2,0)+bytes([0,0x80,0,0,48,64])+u;write('test.amf',b)
# DSIK RIFF DSM
song=b'DSM Test'.ljust(28,b'\0')+pack('<8H',0,0,0,0,1,1,1,1)+bytes([64,64,6,125])+bytes([64]*16)+bytes([0])+bytes([255]*127)
pat=bytes([0,0,0xc0,48,1])+bytes(64)
inst=b'TONE.RAW'.ljust(13,b'\0')+pack('<HB5I',3,64,len(s),0,len(s),0,8363)+b'TestTone'.ljust(28,b'\0')+s
body=b'DSMF'+chunk(b'SONG',song)+chunk(b'PATT',pat)+chunk(b'INST',inst);write('test.dsm',b'RIFF'+pack('<I',len(body))+body)
# GDM (S3M origin) with 1 channel
pat=bytes([0x20,0x41,1])+bytes(64);pat=pack('<H',len(pat)+2)+pat
h=b'GDM\xfe'+b'GDM Test'.ljust(32,b'\0')+b'Unknown'.ljust(32,b'\0')+b'\r\n\x1aGMFS'+pack('<BBHBB',1,0,0,1,17)+bytes([8])+bytes([255]*31)+pack('<BBBH',64,6,125,3)
h+=pack('<IBIBIIBII I H I H',157,0,158,0,158+len(pat),158+len(pat)+62,0,0,0,0,0,0,0);assert len(h)==157
inst=b'TestTone'.ljust(32,b'\0')+b'TONE.RAW'.ljust(12,b'\0')+pack('<BIIIBHBB',0,len(s),0,len(s),5,8363,64,8);assert len(inst)==62
write('test.gdm',h+b'\0'+pat+inst+u)
# IMF 1 enabled channel and 1 sample instrument
h=b'IMF Test'.ljust(32,b'\0')+pack('<4H',1,1,1,0)+bytes(8)+bytes([6,125,64,64])+bytes(8)+b'IM10'
h+=bytes(14)+bytes([128,0])+(bytes(14)+bytes([128,2]))*31;assert len(h)==576
pat=bytes([0x20,0x40,1])+bytes(64);pat=pack('<HH',len(pat)+4,64)+pat
ins=b'TestTone'.ljust(32,b'\0')+bytes(120+8+192+24)+pack('<HH',0,1)+b'II10';assert len(ins)==384
smp=b'TONE.RAW'.ljust(16,b'\0')+pack('<4I',len(s),0,len(s),8363)+bytes([64,128])+bytes(14)+bytes([1])+bytes(5+2+4)+b'IS10';assert len(smp)==64
write('test.imf',h+bytes([0])+bytes([255])*255+pat+ins+smp+s)
# Oktalyzer 4 channels
h=b'OKTASONG'+chunk(b'CMOD',bytes(8),'>')+chunk(b'SAMP',b'TestTone'.ljust(20,b'\0')+pack('>I4H',len(s),0,len(s)//2,64,1),'>')
for k,v in [(b'SPEE',6),(b'SLEN',1),(b'PLEN',1)]:h+=chunk(k,pack('>H',v),'>')
h+=chunk(b'PATT',bytes(2),'>')+chunk(b'PBOD',pack('>H',64)+bytes([13,0,0,0])+bytes(64*16-4),'>')+chunk(b'SBOD',s,'>');write('test.okt',h)
# Scream Tracker Music Interface Kit with S3M-style sample header
b=bytearray(512+len(s));b[:20]=b'STX Test'.ljust(20,b'\0');b[20:28]=b'!Scream!'
struct.pack_into('<5H',b,28,0x1a,0,4,5,6);b[42:44]=bytes([64,0x60]);struct.pack_into('<I3H',b,44,1,1,1,1);b[60:64]=b'SCRM'
struct.pack_into('<H',b,64,16);struct.pack_into('<H',b,80,24);b[128]=0
b[256:259]=bytes([0x20,0x20,1]);b[384]=1;b[385:397]=b'TONE.RAW'.ljust(12,b'\0');b[397:400]=bytes([0,32,0]);struct.pack_into('<3I',b,400,len(s),0,len(s));b[412:416]=bytes([64,0,0,1]);struct.pack_into('<I',b,416,8363);b[432:460]=b'TestTone'.ljust(28,b'\0');b[460:464]=b'SCRS';b[512:]=s;write('test.stx',b)
# MED MMD0 with sampled instrument
b=bytearray(52+504+284);songoff=52;blockarr=len(b);samparr=blockarr+4;patpos=samparr+4
pat=bytes([4,63,13,0x10,0])+bytes(64*4*3-3);smppos=patpos+len(pat)
b[:4]=b'MMD0';struct.pack_into('>II',b,4,smppos+6+len(s),songoff);struct.pack_into('>I',b,16,blockarr);struct.pack_into('>I',b,24,samparr);struct.pack_into('>HHBBBB',b,52,0,len(s)//2,0,0,64,0)
p=52+504;struct.pack_into('>HH',b,p,1,1);struct.pack_into('>H',b,p+260,125);b[p+262:p+266]=bytes([0,0,0x23,6]);b[p+266:p+282]=bytes([64]*16);b[p+282:p+284]=bytes([64,1]);b+=pack('>II',patpos,smppos)+pat+pack('>IH',len(s),0)+s;write('test.med',b)
# Old Unreal package version 61, wrapping an existing synthetic IT module.
def idx(v):
    sign=0x80 if v<0 else 0;v=abs(v);first=(v&63)|sign;v>>=6;o=bytearray([first|(64 if v else 0)])
    while v:
        x=v&127;v>>=7;o.append(x|(128 if v else 0))
    return bytes(o)
mod=(Path(__file__).parent/'fixtures/extra_tracker/test.it').read_bytes();names=b'music\0'+bytes(4)+b'none\0'+bytes(4)+b'test\0'+bytes(4);imports=bytes(7);obj=b'\x01\x00'+idx(len(mod))+mod
nameoff=36;impoff=64;expoff=80;objoff=128
exports=idx(-1)+idx(0)+bytes(4)+idx(2)+bytes(4)+idx(len(obj))+idx(objoff)
b=bytearray(objoff);b[:36]=b'\xc1\x83\x2a\x9e'+pack('<HH7I',61,0,0,3,nameoff,1,expoff,1,impoff);b[nameoff:nameoff+len(names)]=names;b[impoff:impoff+len(imports)]=imports;b[expoff:expoff+len(exports)]=exports;write('test.umx',b+obj)

# ZIP -> LHA covers all eleven format variants. Standalone LHA uses the
# existing legacy path for MED/OKT and RAM path for the other nine.
from nested_archive_fixture import archive,lha_entry
import zipfile
files=list(sorted(P.glob('test.*')))+[P.parent/'mikmod'/n for n in ('test.asy','test.far','test.ult')]
packed=archive(*(lha_entry(f.name,f.read_bytes()) for f in files))
(P/'extended.lha').write_bytes(packed)
with zipfile.ZipFile(P/'extended.zip','w',compression=zipfile.ZIP_DEFLATED) as z:
    z.writestr('extended.lha',packed)
