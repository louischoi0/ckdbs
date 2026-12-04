import json
D = json.load(open('/home/ukjin/bench-runs/wal-ab-001/s4/an/derived.json'))
CELLS = "c1-a1 c1-b c1-a2 c2-a1 c2-b c2-a2 c4-a1 c4-b c4-a2 c8-a1 c8-b c8-a2 c4s-a c4s-b c4r-a c4r-b".split()


def dl(f, k):
    v = f.get(k)
    if not v or v[0] is None or v[1] is None:
        return None
    return v[1] - v[0]


print('cell ops | wait_outs n, us, us/each, per op | stream_waits | sync_gate | drain_latch_us | roll_blocked n,us | syncs_inline, writer | rolls hit waited inline')
for t in CELLS:
    r = D[t]
    f = r['fields']
    ops = r['ops']
    n = dl(f, 'contention_wal_flush_wait_outs')
    us = dl(f, 'contention_wal_flush_wait_out_us')
    # sum over cores from load_c
    ln = sum((v[1] - v[0]) for k, v in r['load'].items() if k.endswith('_wal_flush_wait_outs') and v[0] is not None)
    lu = sum((v[1] - v[0]) for k, v in r['load'].items() if k.endswith('_wal_flush_wait_out_us') and v[0] is not None)
    print(t, ops, '| wo n=%s us=%s each=%.0f /op n=%.2f us=%.0f | loadsum n=%d us=%d' % (n, us, (us / n if n else 0), n / ops, us / ops, ln, lu),
          '| stream', dl(f, 'contention_wal_stream_waits'), dl(f, 'contention_wal_stream_wait_us'),
          '| gate', dl(f, 'contention_wal_sync_gate_waits'), dl(f, 'contention_wal_sync_gate_wait_us'),
          '| drain_us', dl(f, 'contention_wal_drain_latch_wait_us'),
          '| rollblk', dl(f, 'contention_wal_roll_blocked_waits'), dl(f, 'contention_wal_roll_blocked_wait_us'),
          '| syncs inl/wr', dl(f, 'contention_syncs_inline'), dl(f, 'contention_syncs_writer'),
          '| drainpend', dl(f, 'contention_drain_passes_pending'),
          '| rolls', dl(f, 'wal_rolls'), dl(f, 'wal_roll_body_hit'), dl(f, 'wal_roll_body_waited'), dl(f, 'wal_roll_body_inline'))
print()
print('fields at window start/end that are pool')
for t in CELLS:
    f = D[t]['fields']
    p = {k: v for k, v in f.items() if 'pool' in k or k in ('wal_first_segment', 'wal_segments_removed', 'wal_remove_failures')}
    print(t, p)
