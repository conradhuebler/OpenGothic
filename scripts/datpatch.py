#!/usr/bin/env python3
"""Write what a mod changed in GOTHIC.DAT (or another file) without the original in it, see common/utils/datpatch.h.

    datpatch.py make  <original> <modified> <patch>   # prints how much of the modified file is new
    datpatch.py apply <original> <patch> <result>

Copies of runs of at least 2*BLOCK-1 bytes are always found. What is shorter may be stored as new bytes."""
import pathlib
import struct
import sys

MAGIC = b"OGDATPATCH1\n"
BLOCK = 12


def fnv(data):
    h = 14695981039346656037
    for b in data:
        h = ((h ^ b) * 1099511628211) & 0xFFFFFFFFFFFFFFFF
    return h


def make(base, target):
    index = {}
    for off in range(0, len(base) - BLOCK + 1, BLOCK):
        index.setdefault(base[off:off + BLOCK], off)
    # every offset of short stretches too, so that a changed table does not hide what follows it
    ops, new, at, pending = [], 0, 0, 0
    while at + BLOCK <= len(target):
        off = index.get(target[at:at + BLOCK])
        if off is None:
            at += 1
            continue
        start, end = at, at + BLOCK
        while start > pending and off > 0 and base[off - 1] == target[start - 1]:
            start, off = start - 1, off - 1
        b = off + (end - start)
        while end + 64 <= len(target) and target[end:end + 64] == base[b:b + 64]:
            end, b = end + 64, b + 64
        while end < len(target) and b < len(base) and base[b] == target[end]:
            end, b = end + 1, b + 1
        if start > pending:
            ops.append(struct.pack("<BI", 1, start - pending) + target[pending:start])
            new += start - pending
        ops.append(struct.pack("<BII", 0, off, end - start))
        at = pending = end
    if pending < len(target):
        ops.append(struct.pack("<BI", 1, len(target) - pending) + target[pending:])
        new += len(target) - pending
    head = MAGIC + struct.pack("<QQQQ", len(base), fnv(base), len(target), fnv(target))
    return head + b"".join(ops) + b"\x02", new


def apply(base, patch):
    if not patch.startswith(MAGIC):
        raise ValueError("not a script patch")
    at = len(MAGIC)
    base_size, base_hash, size, result_hash = struct.unpack_from("<QQQQ", patch, at)
    at += 32
    if base_size != len(base) or base_hash != fnv(base):
        raise ValueError("the patch was made for another version of the file")
    out = bytearray()
    while True:
        op = patch[at]
        at += 1
        if op == 2:
            break
        if op == 0:
            off, n = struct.unpack_from("<II", patch, at)
            at += 8
            out += base[off:off + n]
        else:
            n, = struct.unpack_from("<I", patch, at)
            at += 4
            out += patch[at:at + n]
            at += n
    if len(out) != size or fnv(out) != result_hash:
        raise ValueError("the patch is broken")
    return bytes(out)


def main(argv):
    if len(argv) != 5 or argv[1] not in ("make", "apply"):
        print(__doc__, file=sys.stderr)
        return 2
    a, b = (pathlib.Path(p).read_bytes() for p in argv[2:4])
    if argv[1] == "make":
        patch, new = make(a, b)
        if apply(a, patch) != b:
            raise AssertionError("patch does not give the file back")
        pathlib.Path(argv[4]).write_bytes(patch)
        print("%d bytes, %d of them new (%.2f %% of the modified file)" % (len(patch), new, 100.0 * new / max(len(b), 1)))
    else:
        pathlib.Path(argv[4]).write_bytes(apply(a, b))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
