# fuzz/mkseed.py  — writes fuzz/seeds/minimal.bin
import struct, lz4.block  # pip install lz4
import sys

payload = b"MZ" + b"\x00" * 30                    # fake tiny assembly aka DLL
comp = lz4.block.compress(payload, store_size=False)

xalz = b"XALZ" + struct.pack("<II", 0, len(payload))
data_off = 20 + 24 + 20 + 20                      # header + 1 desc + hash32 + hash64 = 0x54
desc = struct.pack("<6I", data_off, len(xalz) + len(comp), 0, 0, 0, 0)
h32 = struct.pack("<I", 0xdeadbeef) + b"\x00"*4 + struct.pack("<III", 0, 0, 0)  # union padded to 8
h64 = struct.pack("<Q", 0xdeadbeefcafebabe) + struct.pack("<III", 0, 0, 0)
hdr = b"XABA" + struct.pack("<4I", 1, 1, 1, 0)

blob = hdr + desc + h32 + h64 + xalz + comp

open(sys.argv[1], "wb").write(blob)
