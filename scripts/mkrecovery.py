#!/usr/bin/env python3
"""Turn a v0 boot image into a v1 recovery image with the stock recovery DTBO inside.

LK reads the DTBO from the image itself when it starts "recovery".
Usage: mkrecovery.py boot.img stock-recovery.img output.img"""
import hashlib
import struct
import sys


def fields(d):
    if d[:8] != b'ANDROID!':
        sys.exit('not an Android boot image')
    return list(struct.unpack('<10I', d[8:48]))


def align(n):
    return -(-n // page) * page


def image_id(*blobs):
    s = hashlib.sha1()
    for b in blobs:
        s.update(b)
        s.update(struct.pack('<I', len(b)))
    return s.digest()


src, stock = open(sys.argv[1], 'rb').read(), open(sys.argv[2], 'rb').read()
f, o = fields(src), fields(stock)
page = f[7]
if not (page == o[7] == 2048 and f[8] == 0 and o[8] == 1 and f[4] == 0):
    sys.exit('unexpected image format (is the stock recovery the original one?)')
kernel = src[page:page + f[0]]
start = page + align(f[0])
ramdisk = src[start:start + f[2]]
size, offset, header_size = struct.unpack('<IQI', stock[1632:1648])
dtbo = stock[offset:offset + size]
if header_size != 1648 or dtbo[:4] != b'\xd7\xb7\xab\x1e':
    sys.exit('no DTBO in the stock recovery')
# check the method on the stock image: the recomputed id must match
start = page + align(o[0])
if image_id(stock[page:page + o[0]], stock[start:start + o[2]], b'', dtbo) != stock[576:596]:
    sys.exit('the stock recovery is damaged')

h = bytearray(page)
h[:1632] = src[:1632]
struct.pack_into('<II', h, 40, 1, o[9])  # header version, OS version as in the stock image
struct.pack_into('<IQI', h, 1632, size, page + align(len(kernel)) + align(len(ramdisk)), 1648)
h[576:608] = image_id(kernel, ramdisk, b'', dtbo).ljust(32, b'\0')
with open(sys.argv[3], 'wb') as out:
    out.write(h)
    for b in (kernel, ramdisk, dtbo):
        out.write(b.ljust(align(len(b)), b'\0'))
