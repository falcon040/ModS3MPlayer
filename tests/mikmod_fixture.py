from pathlib import Path
import struct, math
p=Path(__file__).parent/'fixtures/mikmod';p.mkdir(exist_ok=True)
pack=struct.pack
sample=bytes(int(100*math.sin(2*math.pi*i/32))&255 for i in range(1024))
# ASYLUM V1.0: 64 fixed sample headers and eight channels.
b=bytearray(2662+2048);b[:24]=b'ASYLUM Music Format V1.0';b[32:38]=bytes([6,125,1,1,1,0]);b[294:302]=b'TestTone';b[317]=64;struct.pack_into('<III',b,319,len(sample),0,len(sample));b[2662:2666]=bytes([36,1,0,0]);(p/'test.asy').write_bytes(b+sample)
# FAR: 16 channels, one two-byte pattern header, one sample.
b=bytearray();b+=b'FAR\xfe'+b'FAR Test'.ljust(40,b'\0')+bytes([13,10,26]);b+=pack('<HB',869,0x10)+bytes([1]*16)+bytes(9)+bytes([4])+bytes([8]*16)+bytes(4)+pack('<H',0);b+=bytes([0])+bytes([255])*255+bytes([1,1,0])+pack('<H',4098)+bytes(510);assert len(b)==869
pat=bytearray(4098);pat[0]=62;pat[2:6]=bytes([24,0,16,0]);b+=pat+bytes([1])+bytes(7);b+=b'TestTone'.ljust(32,b'\0')+pack('<IBBII BB',len(sample),0,16,0,len(sample),0,8);(p/'test.far').write_bytes(b+sample)
# ULT v1.6, one channel and one pattern, RLE for empty rows.
b=bytearray(b'MAS_UTrack_V004'+b'ULT Test'.ljust(32,b'\0')+bytes([0,1]));b+=b'TestTone'.ljust(32,b'\0')+b'TONE.RAW'.ljust(12,b'\0')+pack('<IIIIBBHh',0,len(sample),0,len(sample),255,8,8363,0);b+=bytes([0])+bytes([255])*255+bytes([0,0,8]);b+=bytes([24,1,0,0,0,0xfc,63,0,0,0,0,0]);(p/'test.ult').write_bytes(b+sample)

# One short song for natural-end / full WaveOut tests.
b=bytearray((p/'test.asy').read_bytes());b[2662+4*32+2]=0x0d;(p/'short.asy').write_bytes(b)
# Existing ZIP/LHA importer: keep direct and nested files byte-identical.
import zipfile
from nested_archive_fixture import archive,lha_entry
names=['test.asy','test.far','test.ult'];packed=archive(*(lha_entry(n,(p/n).read_bytes()) for n in names));(p/'mikmod.lha').write_bytes(packed)
with zipfile.ZipFile(p/'mikmod.zip','w',compression=zipfile.ZIP_DEFLATED) as z:z.writestr('mikmod.lha',packed)
