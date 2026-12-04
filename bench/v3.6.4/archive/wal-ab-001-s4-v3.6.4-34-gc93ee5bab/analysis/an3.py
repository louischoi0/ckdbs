import json, sys
R = '/home/ukjin/bench-runs/wal-ab-001/s4/run/'
for tag in sys.argv[1:]:
    S = [json.loads(l) for l in open(R + tag + '/gcsamples.jsonl')]
    S = [s for s in S if 'err' not in s]
    print('==', tag, len(S))
    t0 = S[0]['t']
    for s in S:
        m = s['meta']
        print('%5.0f core=%s rolls=%s first=%s removed=%s pool p/t/b/r/o/h=%s/%s/%s/%s/%s/%s' % (
            s['t'] - t0, m.get('core'), m.get('wal_rolls'), m.get('wal_first_segment'), m.get('wal_segments_removed'),
            m.get('wal_pool_pooled'), m.get('wal_pool_taken'), m.get('wal_pool_built'), m.get('wal_pool_refused'),
            m.get('wal_pool_overflow'), m.get('wal_pool_held')))
