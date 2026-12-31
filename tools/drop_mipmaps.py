import struct
import sys
from pathlib import Path

HEADER, RECORD, BLOCK_COMPRESSED = 0x20, 0x20, 14


def sections(data):
    at = HEADER
    for _ in range(struct.unpack_from(">I", data, 12)[0]):
        size = struct.unpack_from(">I", data, at + 4)[0]
        yield data[at:at + size]
        at += size


def largest_only(section):
    if struct.unpack_from(">H", section, 8)[0] != 1:
        sys.exit("only models with one texture are supported")
    head, names = struct.unpack_from(">II", section, 0x0C)
    record = bytearray(section[head:head + RECORD])
    if record[0] != BLOCK_COMPRESSED:
        sys.exit("only CMPR textures are supported")
    wide, high = struct.unpack_from(">HH", record, 2)
    start = head + struct.unpack_from(">I", record, 28)[0]
    pixels = section[start:start + -(-wide // 8) * -(-high // 8) * 32]
    record[16], record[17], record[20], record[23], record[24] = 0, 0, 1, 0, 1
    struct.pack_into(">I", record, 28, RECORD)
    label = section[names:start] if names < start else section[names:]
    body = bytes(record) + pixels
    out = bytearray(b"TEX1" + bytes(4) + section[8:12] + struct.pack(">II", HEADER, HEADER + len(body)) + bytes(12) + body + label)
    out += bytes(-len(out) % HEADER)
    struct.pack_into(">I", out, 4, len(out))
    return bytes(out)


if len(sys.argv) != 3:
    sys.exit("usage: drop_mipmaps.py MODEL.bmd TARGET.bmd")
data = Path(sys.argv[1]).read_bytes()
body = b"".join(largest_only(section) if section[:4] == b"TEX1" else section for section in sections(data))
head = bytearray(data[:HEADER])
struct.pack_into(">I", head, 8, HEADER + len(body))
Path(sys.argv[2]).write_bytes(bytes(head) + body)
