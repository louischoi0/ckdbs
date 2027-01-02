#!/usr/bin/env python3
"""IO-AF-001-S0's count: how far a volume's btree leaf chains are from file order.

Reads a stopped server's data file and writes nothing. A leaf (`PageType`
3, not removed) belongs to the relation its header's `owner_oid` names, and a
chain is in `min_key` order, so sorting an owner's leaves by `min_key` is its
chain (`heap_page.hpp`, `page_header.hpp`). For each step from a leaf to the
next one of its chain:

    next     the page right after it in the file: what a merged read would take
    near     2 to 16 pages ahead: a 128 KiB read-ahead window, Linux's default
    ahead    17 to 128 pages ahead: a 1,024 KiB window, the ukjin host's
             (`read_ahead_kb` of the volume's device)
    far      anything else, backward included

    tools/io_af_s0_leaf_order.py <data file>...
"""

import collections
import struct
import sys

PAGE = 8192
LEAF, REMOVED = 3, 0x4


def leaves_of(path):
    """owner oid -> [(min_key, page id)], in chain order."""
    out = collections.defaultdict(list)
    with open(path, "rb") as f:
        page_id = 0
        while chunk := f.read(PAGE * 512):
            for at in range(0, len(chunk), PAGE):
                if chunk[at] == LEAF:
                    owner, flags, _n, _lo, _up, low = struct.unpack_from("<QHHHHQ", chunk, at + 24)
                    if not flags & REMOVED:
                        out[owner].append((low, page_id))
                page_id += 1
    for chain in out.values():
        chain.sort()
    return out


def count(chain):
    c = collections.Counter()
    for (_a, p), (_b, q) in zip(chain, chain[1:]):
        d = q - p
        c["next" if d == 1 else "near" if 1 < d <= 16 else "ahead" if 16 < d <= 128 else "far"] += 1
    return c


def main():
    for path in sys.argv[1:]:
        print(path)
        print("| owner oid | leaves | next | near | ahead | far |\n|---|---|---|---|---|---|")
        for owner, chain in sorted(leaves_of(path).items(), key=lambda kv: -len(kv[1])):
            if len(chain) < 64:
                continue
            c, n = count(chain), len(chain) - 1
            print(f"| {owner} | {len(chain):,} leaves | " +
                  " | ".join(f"{100 * c[k] / n:.1f} %" for k in ("next", "near", "ahead", "far")) + " |")


if __name__ == "__main__":
    main()
