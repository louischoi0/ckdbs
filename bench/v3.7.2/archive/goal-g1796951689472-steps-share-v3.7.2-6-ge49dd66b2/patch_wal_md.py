import sys
p = sys.argv[1]
s = open(p).read()
old = "(the steps had half until goal run G1796950862829: the publish writes what its anchor needs, `publish_pages` on the run's line, which is a small part of a run's pages)"
new = "(the publish writes what its anchor needs, `publish_pages` on the run's line, a small part of a run's pages)"
assert s.count(old) == 1
open(p, 'w').write(s.replace(old, new))
print('patched')
