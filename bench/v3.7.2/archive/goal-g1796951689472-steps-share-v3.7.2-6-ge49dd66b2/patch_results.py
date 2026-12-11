import sys
p = sys.argv[1]; s = open(p).read()
def rep(a, b):
    global s
    assert s.count(a) == 1, a
    s = s.replace(a, b)
rep("publish's data sync parks 10 to 14 ms at its median", "publish's data sync parks 1 to 14 ms at its median")
rep("of 45,000 to 50,000 and 21,000 to 25,000\n  snapshot pages", "of 38,800 to 50,400 and 21,400 to 25,400\n  snapshot pages")
rep("p99 does not rise in\n  any type (NewOrder 36.4 and 25.4 ms against 39.8 and 38.6); p99.9",
    "p99: the slow-device B cell reads Payment 36.1 ms against 35.2 and\n  35.1 (+0.9 ms) and every other type at or below the base; the rested B\n  cell reads every type 7 to 14 ms below (NewOrder 36.4 and 25.4 ms\n  against 39.8 and 38.6); p99.9")
open(p, 'w').write(s)
