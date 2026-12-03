import sys, re, json
sys.path.insert(0, __import__('os').path.dirname(__import__('os').path.abspath(__file__)))
from common import *

for t in CELLS:
    L = side(t)
    seen = {}      # inode -> list of names in order of first sight
    first = {}     # segment name -> (line idx, inode, how)
    taken = []; fresh = []
    for i, l in enumerate(L):
        for name, ino, size, res in l['files']:
            m = re.fullmatch(r"wal-(\d+)-(\d+)\.log(\.tmp)?", name)
            if m:
                key = int(m.group(2))
                if key not in first:
                    prior = [n for n in seen.get(ino, []) if n != name]
                    first[key] = (i, ino, bool(prior))
                    (taken if prior else fresh).append(key)
            seen.setdefault(ino, [])
            if name not in seen[ino]:
                seen[ino].append(name)
    print(t, 'segments first seen: fresh', len(fresh), 'recycled-inode', len(taken), 'recycled keys', taken)
