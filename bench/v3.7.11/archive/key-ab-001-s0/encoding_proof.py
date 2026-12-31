#!/usr/bin/env python3
"""KEY-AB-001-S0: H3 checked on a model of the bounded key's encoding.

The model is R2 and R6 of the order written out, not the engine: a column
with `BITS n` codes as its value (0 to 2^n - 1), one without as its type's
sign-flipped bytes, and id = code + 1. Prints one line a check; exits 1 on
the first difference. No engine is started.
"""
import itertools
import random
import sys

SPACE = 52
TYPE_BITS = {"int8": 8, "int16": 16, "int32": 32, "date": 32, "bool": 8}


class Col:
    def __init__(self, bits=None, type_=None):
        self.type, self.bits = type_, bits or TYPE_BITS[type_]
        if type_ is None:
            self.lo, self.hi, self.bias = 0, (1 << bits) - 1, 0
        elif type_ == "bool":
            self.lo, self.hi, self.bias = 0, 1, 0
        else:
            half = 1 << (self.bits - 1)
            self.lo, self.hi, self.bias = -half, half - 1, half


def key_id(cols, row, space):
    """The id, or None for a value outside a column or the one unnamed key."""
    code = 0
    for c, v in zip(cols, row):
        if not c.lo <= v <= c.hi:
            return None
        code = code << c.bits | (v + c.bias)
    return code + 1 if code + 1 < 1 << space else None


def window(cols, prefix, rng, space):
    """R6: the ids of `prefix` whole and `rng` on the next column, cut to the bound."""
    lo = hi = 0
    for c, v in zip(cols, prefix):
        if not c.lo <= v <= c.hi:
            return None
        lo = hi = lo << c.bits | (v + c.bias)
    at = len(prefix)
    if rng:
        c = cols[at]
        a, b = max(rng[0], c.lo), min(rng[1], c.hi)
        if a > b:
            return None
        lo, hi, at = lo << c.bits | (a + c.bias), hi << c.bits | (b + c.bias), at + 1
    for c in cols[at:]:
        lo, hi = lo << c.bits, hi << c.bits | (1 << c.bits) - 1
    lo, hi = lo + 1, min(hi + 1, (1 << space) - 1)
    return (lo, hi) if lo <= hi else None


def fail(*what):
    print("DIFFERS", *what)
    sys.exit(1)


def compositions(total, n):
    if n == 1:
        yield (total,)
        return
    for first in range(1, total - n + 2):
        for rest in compositions(total - first, n - 1):
            yield (first,) + rest


def whole_small():
    shapes = keys = 0
    for n in range(1, 9):
        for total in range(n, 11):
            for bits in compositions(total, n):
                cols = [Col(b) for b in bits]
                # Every key in key order: the ids are 1, 2, 3 ... with the last unnamed.
                for want, row in enumerate(itertools.product(*(range(c.hi + 1) for c in cols)), 1):
                    got = key_id(cols, row, total)
                    if got != (want if want < 1 << total else None):
                        fail("small", bits, row, got, want)
                    keys += 1
                shapes += 1
    print(f"H3 small: {shapes} shapes of 1 to 8 columns, 1 to 10 bits, {keys} keys, every key of each")


def edges_full(rnd):
    shapes = pairs = unnamed = high = 0
    for n in range(1, 9):
        for _ in range(400):
            while True:
                cols = []
                for _ in range(n):
                    t = rnd.choice([None, None, None, "int8", "int16", "int32", "date", "bool"])
                    cols.append(Col(type_=t) if t else Col(rnd.randint(1, 52)))
                used = sum(c.bits for c in cols)
                if used <= SPACE:
                    break
                spare = SPACE - sum(c.bits for c in cols if c.type) - sum(1 for c in cols if not c.type)
                if spare < 0:
                    continue
                for c in cols:  # give the bounded columns what is left, exactly
                    if not c.type:
                        c.bits = 1
                free = [c for c in cols if not c.type]
                if not free:
                    continue
                for _ in range(spare):
                    rnd.choice(free).bits += 1
                for c in free:
                    c.hi = (1 << c.bits) - 1
                break
            pick = lambda c: rnd.choice([c.lo, min(c.lo + 1, c.hi), (c.lo + c.hi) // 2,
                                         max(c.hi - 1, c.lo), c.hi, rnd.randint(c.lo, c.hi)])
            rows = {tuple(pick(c) for c in cols) for _ in range(60)}
            rows |= {tuple(c.hi for c in cols), tuple(c.lo for c in cols)}
            last = None
            for row in sorted(rows):
                i = key_id(cols, row, SPACE)
                if i is None:
                    full = sum(c.bits for c in cols) == SPACE
                    if not (full and row == tuple(c.hi for c in cols)):
                        fail("refused a key that fits", [c.bits for c in cols], row)
                    unnamed += 1
                    continue
                if not 1 <= i < 1 << SPACE or (last is not None and i <= last):
                    fail("order", [c.bits for c in cols], row, i, last)
                high += i >= 1 << 48
                last, pairs = i, pairs + 1
            shapes += 1
    print(f"H3 wide: {shapes} shapes to {SPACE} bits, typed and bounded columns mixed, {pairs} edge keys "
          f"in order, {high} of them at or above 2^48, {unnamed} full-width top keys refused")


class Signed(Col):
    """A type of `bits` bits, sign-flipped: `int8`'s form, small enough to enumerate."""

    def __init__(self, bits):
        self.bits, self.bias = bits, 1 << (bits - 1)
        self.lo, self.hi = -self.bias, self.bias - 1


def reads():
    asked = found = cut = outside = 0
    B, S = Col, Signed
    shapes = [[B(3)], [B(2), B(3)], [B(3), B(2)], [B(1), B(2), B(2)], [B(2), B(1), B(1), B(2)],
              [S(3)], [S(2), B(3)], [B(2), S(3)], [S(2), B(1), S(2)]]
    for cols, spare in itertools.product(shapes, (0, 2)):  # 0: the key fills the id
        space = sum(c.bits for c in cols) + spare
        inside = [range(c.lo, c.hi + 1) for c in cols]
        rows = [(key_id(cols, r, space), r) for r in itertools.product(*inside)]
        if spare and any(i is None for i, _ in rows):
            fail("spare bits refuse a key", [c.bits for c in cols])
        rows = [(i, r) for i, r in rows if i is not None]
        around = [range(c.lo - 2, c.hi + 3) for c in cols]
        for r in itertools.product(*around):  # R3: refused, never another row's id
            if any(v not in w for v, w in zip(r, inside)):
                outside += 1
                if key_id(cols, r, space) is not None:
                    fail("R3", r)
        for p in range(len(cols) + 1):
            for prefix in itertools.product(*around[:p]):
                ends = [None]
                if p < len(cols):
                    ends += [(a, b) for a in around[p] for b in around[p]]
                for rng in ends:
                    if not prefix and rng is None:
                        continue
                    want = [i for i, r in rows if r[:p] == prefix and
                            (rng is None or rng[0] <= r[p] <= rng[1])]
                    w = window(cols, prefix, rng, space)
                    got = [i for i, _ in rows if w and w[0] <= i <= w[1]]
                    if got != want:
                        fail("read", [c.bits for c in cols], prefix, rng, w)
                    asked, found = asked + 1, found + bool(want)
                    cut += bool(want and rng and (rng[0] < cols[p].lo or rng[1] > cols[p].hi))
    print(f"R3: {outside} keys with a value up to 2 past a bound, none given an id")
    print(f"R6: {asked} prefix-and-range reads over {2 * len(shapes)} shapes equal the filter over every "
          f"row; {found} find rows, {cut} of those cut to the bound")


def packings():
    top, word = (1 << SPACE) - 1, (1 << 64) - 1
    for below in (16, 12):
        kept = (top << below & word) >> below == top
        print(f"H4: {below} bits below a {SPACE}-bit key: {'kept' if kept else 'LOSES the top bits'}")
    print(f"H4: step 4096 above it packs as step {(4096 << SPACE & word) >> SPACE}")


whole_small()
edges_full(random.Random(20261231))
reads()
packings()
