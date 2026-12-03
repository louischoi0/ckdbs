import sys, re, json
sys.path.insert(0, __import__('os').path.dirname(__import__('os').path.abspath(__file__)))
from common import *

for t in CELLS:
    L = side(t)
    poolseen = set()
    rule1 = []; rule2 = []
    first = {}
    prevnames = {}
    for i, l in enumerate(L):
        cur = {}
        for name, ino, size, res in l['files']:
            cur[name] = ino
            if name.startswith('pool-'):
                poolseen.add(ino)
        for name, ino, size, res in l['files']:
            m = re.fullmatch(r"wal-(\d+)-(\d+)\.log(\.tmp)?", name)
            if m:
                k = int(m.group(2))
                if k not in first:
                    first[k] = i
                    if ino in poolseen:
                        rule1.append(k)
                    old = [n for n, x in prevnames.items() if x == ino and n != name]
                    if old:
                        rule2.append(k)
        prevnames = cur
    print(t, 'rule1 (seen under pool-*.body earlier)', len(rule1), rule1, '| rule2 (same inode under another name one line earlier)', len(rule2), rule2, '| segments', len(first))
