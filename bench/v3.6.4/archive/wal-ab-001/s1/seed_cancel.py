#!/usr/bin/env python3
"""WAL-AB-001-S1: a seed in the CRC's initial state cancels out of a mixed candidate.

The order's C1 computes every record's CRC32C "from an initial state derived
from" a per-segment seed. This script shows, on bytes laid out as
`include/kds/wal/record.hpp` lays a record out, that a candidate made of

    one lost sector holding residue (a planted 32-byte header and filler)
    + the kept sectors of six records the stream wrote under the seed

passes the reader's CRC test for EVERY seed, when the six records' lengths
satisfy one relation. The planted CRC is computed without the seed.

Why: Crc32cExtend(s, B) is affine in (s, B) over GF(2). A record's stored CRC
is U^L(s) + f(B). Inside the candidate, each kept record's CRC field is itself
such a value, so the candidate's CRC depends on s through
    U^(e0) + U^(e2) + ... + U^(e6)           (U = the register's one-zero-byte step)
which is the zero map when the six exponents are a 6-term multiple of the
generator polynomial. The exponents are functions of the records' lengths.

No engine code is read or run: the CRC here is the table-driven CRC32C
(Castagnoli, reflected 0x82F63B78), checked against the standard vector, and
the layout is total_len(4) crc(4) lsn(8) txn_id(8) type(1) flags(1)
reserved(2) page_id(4), CRC over bytes [8, total_len).

Usage: seed_cancel.py [trials] [search-seed]     (default 2000 seeds, search seed 1)
"""
import os
import random
import struct
import sys
import time

POLY = 0x82F63B78
TABLE = []
for i in range(256):
    c = i
    for _ in range(8):
        c = (c >> 1) ^ (POLY if c & 1 else 0)
    TABLE.append(c)


def extend(crc, data):
    """Crc32cExtend(crc, data): pre- and post-inverted, so extend(extend(0,a),b) == crc32c(a+b)."""
    r = crc ^ 0xFFFFFFFF
    for b in data:
        r = TABLE[(r ^ b) & 0xFF] ^ (r >> 8)
    return r ^ 0xFFFFFFFF


assert extend(0, b"123456789") == 0xE3069283, "CRC32C check vector"
assert extend(extend(0, b"1234"), b"56789") == 0xE3069283


def zero_step(r):
    """U: the register after one zero byte (the linear part of extend)."""
    return TABLE[r & 0xFF] ^ (r >> 8)


HEADER = 32
SECTOR = 512
MAX_LEN = 8216  # a full page image's record: 32 + 8192, 8-aligned
MIN_LEN = 40


def encode(lsn, length, seed_state, fill):
    """A record of `length` bytes at `lsn`, payload from `fill`, CRC started from seed_state."""
    payload = bytes((fill * 131 + i * 7 + 1) & 0xFF for i in range(length - HEADER))
    body = struct.pack("<QQBBHI", lsn, 0x1000 + fill, 5, 0, 0, 7 + fill) + payload
    crc = extend(seed_state, body)
    return struct.pack("<II", length, crc) + body


def search(rng):
    """Lengths len1..len6 (multiples of 8) under which the seed cancels. With
    suffix_i = len_i + ... + len_6, the seed enters the candidate's CRC through
         e0  = len1 + suffix_2 - 8          (the candidate's own covered length)
         e_i = 2*len_i + suffix_(i+1) - 12  (record i's CRC field seen from the candidate's
                                             end, i = 2..6)
    and cancels when U^e0 + U^e2 + ... + U^e6 == 0: six terms, an even number, since the
    generator has the factor x + 1. Record 1's CRC field is in the lost sector and does not
    appear. Meet in the middle on tau = suffix_3: random (len3..len6) on one side, every
    (len1, len2) on the other."""
    top = 6 * MAX_LEN
    g = [0] * (top + 1)
    r = 1
    for e in range(top + 1):
        g[e] = r
        r = zero_step(r)
    lens = list(range(MIN_LEN, MAX_LEN + 1, 8))
    lens1 = [n for n in lens if n >= SECTOR + 8]  # the lost sector lies inside record 1
    tried = 0
    for _ in range(64):
        tau = rng.randrange(MAX_LEN, 3 * MAX_LEN, 8)
        left = {}
        for _ in range(40000):
            len6, len5, len4 = rng.choice(lens), rng.choice(lens), rng.choice(lens)
            len3 = tau - len4 - len5 - len6
            if len3 < MIN_LEN or len3 > MAX_LEN:
                continue
            key = (g[2 * len3 + len4 + len5 + len6 - 12] ^ g[2 * len4 + len5 + len6 - 12]
                   ^ g[2 * len5 + len6 - 12] ^ g[2 * len6 - 12])
            left[key] = (len3, len4, len5, len6)
        for len2 in lens:
            a = g[2 * len2 + tau - 12]
            base = len2 + tau - 8
            for len1 in lens1:
                tried += 1
                hit = left.get(a ^ g[len1 + base])
                if hit is not None:
                    return (len1, len2) + hit, tried
    return None, tried


def build(lens, seed_state, e):
    """The records the stream wrote at e, e+len1, ... under seed_state."""
    out = b""
    at = e
    for i, n in enumerate(lens):
        out += encode(at, n, seed_state, i)
        at += n
    return out


def candidate(lens, seed_state, e, planted_sector):
    """What the device holds after the cut: the first sector lost (it holds the residue that was
    durable there before), every later sector kept."""
    genuine = build(lens, seed_state, e)
    return planted_sector + genuine[SECTOR:]


def reader_accepts(buf, seed_state, e):
    """RecordReader::Next's tests at the cursor, with the CRC started from the seed's state."""
    total_len, stored = struct.unpack_from("<II", buf, 0)
    if total_len < HEADER or total_len % 8 or total_len > len(buf):
        return False
    if extend(seed_state, buf[8:total_len]) != stored:
        return False
    return struct.unpack_from("<Q", buf, 8)[0] == e


def planted(lens, e, assumed_state):
    """The residue the planter lays in the sector at `e` BEFORE any seed exists: a header for one
    record spanning all six, its CRC computed as if the seed's state were `assumed_state`."""
    total = sum(lens)
    filler = bytes((i * 29 + 3) & 0xFF for i in range(SECTOR - HEADER))
    head_rest = struct.pack("<QQBBHI", e, 0, 10, 0, 0, 4242)  # type 10: FULL_PAGE_IMAGE
    sector_wo_crc = head_rest + filler
    genuine = build(lens, assumed_state, e)
    covered = sector_wo_crc + genuine[SECTOR:]
    crc = extend(assumed_state, covered)
    return struct.pack("<II", total, crc) + sector_wo_crc


def rate(lens, e, trials):
    sector = planted(lens, e, assumed_state=0)
    ok = 0
    for _ in range(trials):
        s = int.from_bytes(os.urandom(4), "little")
        if reader_accepts(candidate(lens, s, e, sector), s, e):
            ok += 1
    return ok


def main():
    trials = int(sys.argv[1]) if len(sys.argv) > 1 else 2000
    rng = random.Random(int(sys.argv[2]) if len(sys.argv) > 2 else 1)
    t0 = time.time()
    lens, tried = search(rng)
    print(f"search: {tried} length pairs tried in {time.time() - t0:.1f} s")
    if lens is None:
        print("no lengths found in the range searched")
        return 1
    e = 5 * (1 << 26) + 4096 + 37 * SECTOR  # segment 5, a sector-aligned offset
    print(f"lengths (bytes): {lens}, candidate total_len {sum(lens)}")
    hits = rate(lens, e, trials)
    print(f"engineered lengths: accepted under {hits} of {trials} random seeds")
    control = (lens[0], lens[1] + 8) + lens[2:]
    hits_c = rate(control, e, trials)
    print(f"control (len2 + 8):  accepted under {hits_c} of {trials} random seeds")
    return 0 if hits == trials and hits_c == 0 else 2


if __name__ == "__main__":
    sys.exit(main())
