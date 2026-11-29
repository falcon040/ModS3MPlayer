"""Optional independent verification with Python's standard-library LZMA and CRC32.
Not needed to build or run the Windows library."""
import pathlib, lzma, re, zlib
root=pathlib.Path(__file__).resolve().parents[1]
text=(root/'generated/uade_resources.c').read_text(encoding='ascii')
arr=text.split('uade_resource_archive[] = {',1)[1].split('};',1)[0]
blob=bytes(int(n) for n in re.findall(r'\d+',arr))[:-1]
entries=re.findall(r'\{"(/uade/[^"\\]+)",(\d+)u,(\d+)u,(\d+)u,(\d+)u,(\d+)u\}',text)
filters=[dict(id=lzma.FILTER_LZMA1,dict_size=524288,lc=3,lp=0,pb=2)]
end=total=compressed=0
for name,off,packed,size,crc,method in entries:
    off,packed,size,crc,method=map(int,(off,packed,size,crc,method))
    assert off==end and method in (0,1)
    payload=blob[off:off+packed]
    data=lzma.decompress(payload,format=lzma.FORMAT_RAW,filters=filters) if method else payload
    assert len(data)==size and zlib.crc32(data)==crc
    assert data==(root/'resources'/name[6:]).read_bytes(),name
    end+=packed;total+=size;compressed+=method
assert end==len(blob)
assert len(entries)==sum(p.is_file() for p in (root/'resources').rglob('*'))
print(f'PASS independent Python LZMA/CRC32: {len(entries)} files, {compressed} compressed, {total} -> {len(blob)} bytes')
