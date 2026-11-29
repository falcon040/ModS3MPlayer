"""Generate portable ZIP->LHA/LZH regression inputs (no private music)."""
import binascii
import pathlib
import struct
import sys
import zipfile


def lha_entry(name, data, method=0, corrupt=False):
    name = name.encode('latin-1')
    if method == 0:
        packed = data
    else:
        # One static-Huffman block, single literal symbol (valid LH4/5/6/7).
        assert data and len(set(data)) == 1 and len(data) < 65536
        pbits = 4 if method <= 5 else 5
        bits = f'{len(data):016b}' + '0'*10 + '0'*9 + f'{data[0]:09b}' + '0'*(2*pbits)
        bits += '0' * (-len(bits) % 8)
        packed = int(bits, 2).to_bytes(len(bits)//8, 'big')
    crc = 0
    for b in data:
        crc ^= b
        for _ in range(8):
            crc = (crc >> 1) ^ (0xa001 if crc & 1 else 0)
    if corrupt:
        crc ^= 1
    body = (f'-lh{method}-'.encode() + struct.pack('<III', len(packed), len(data), 0)
            + bytes([32, 0, len(name)]) + name + struct.pack('<H', crc))
    return bytes([len(body), sum(body) & 255]) + body + packed


def archive(*entries):
    return b''.join(entries) + b'\0'


def main():
    output = pathlib.Path(sys.argv[1])
    mod = pathlib.Path(__file__).with_name('fixtures').joinpath('7rsi_rise_up_15sample.mod').read_bytes()
    with zipfile.ZipFile(output, 'w') as z:
        z.writestr('direct.mod', mod, zipfile.ZIP_DEFLATED)
        z.writestr('collection/first.LHA', archive(
            lha_entry('folder/mdat.test', b'M1'),
            lha_entry('folder/SMPL.TEST', b'S1'),
            lha_entry('folder/readme.txt', b'not music'),
            lha_entry('folder/song.dat', b'\x01\x02'),
            lha_entry('folder/song.sid', b'SIDPLAY INFOFILE\nfirst'),
            lha_entry('folder/actual.MOD', mod),
            lha_entry('folder/another.lha', archive(lha_entry('hidden.mod', b'hidden'))),
            lha_entry('Fred.song\x00annotation', b'FRED')), zipfile.ZIP_DEFLATED)
        z.writestr('bad.lha', archive(lha_entry('discard.mod', b'bad', corrupt=True)))
        z.writestr('second.LzH', archive(
            lha_entry('folder/mdat.test', b'M2'),
            lha_entry('folder/smpl.test', b'S2'),
            lha_entry('folder/song.dat', b'\x03\x04'),
            lha_entry('folder/song.inf', b'SIDPLAY INFOFILE\nsecond'),
            *(lha_entry(f'compressed{m}.xm', bytes([65+m])*257, m) for m in (4,5,6,7))))
        z.writestr('folder/song.dat', b'\x05\x06')
        z.writestr('folder/song.sid', b'SIDPLAY INFOFILE\nouter')
        z.writestr('last.kss', b'KSSX')


if __name__ == '__main__':
    main()
