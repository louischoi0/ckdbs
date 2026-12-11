import sys
W = '/home/ukjin/workspaces/ckdbs/.claude/worktrees/goal-1796863935153-r5/'
def rep(path, old, new, n=1):
    s = open(W + path).read()
    assert s.count(old) == n, (path, s.count(old), old[:70])
    s = s.replace(old, new)
    open(W + path, 'w').write(s)

T = 'tests/checkpoint_task_test.cpp'
rep(T, """// WAL-AF-001-S3: a spread run holds its steps to a line over the first half
// of the spread - here five steps over 500 us, one each 100 us.""",
"""// WAL-AF-001-S3, and goal run G1796951689472 for the share: a spread run
// holds its steps to a line over the spread less the publish's tenth - here
// five steps over 900 us, one each 180 us.""")
rep(T, """        clock_.Advance(99'999);
        Settle(*c);
        ASSERT_EQ(target.batches(), step) << "the park ended short of its line";""",
"""        clock_.Advance(179'999);
        Settle(*c);
        ASSERT_EQ(target.batches(), step) << "the park ended short of its line";""")
rep(T, "    EXPECT_EQ(rows[0].pace_wait_us, 400u);", "    EXPECT_EQ(rows[0].pace_wait_us, 720u);")
rep(T, """// the spread's end. Five steps leave the clock at 400 us of a 1,000 us
// spread, so five batches have 600 us: one each 120 us. A paced batch asks""",
"""// the spread's end. Five steps leave the clock at 720 us of a 1,000 us
// spread, so five batches have 280 us: one each 56 us. A paced batch asks""")
rep(T, """        ASSERT_EQ(target.flushes(), step);
        clock_.Advance(100'000);""", """        ASSERT_EQ(target.flushes(), step);
        clock_.Advance(180'000);""")
rep(T, """        clock_.Advance(119'999);
        Settle(*c);
        ASSERT_EQ(target.flushes(), 5 + batch) << "the park ended short of its line";""",
"""        clock_.Advance(55'999);
        Settle(*c);
        ASSERT_EQ(target.flushes(), 5 + batch) << "the park ended short of its line";""")

rep('include/kds/wal/checkpointer.hpp',
"""    // its steps to a line from its durable begin record to half of this and
    // its publish's batches to the rest, so the data file's writes arrive""",
"""    // its steps to a line from its durable begin record to nine tenths of
    // this and its publish's batches to the rest, so the data file's writes arrive""")

rep('docs/spec/wal.md',
"from its durable begin record the steps are held to a line over the first half of the spread and the publish's batches to the rest, the task parking",
"from its durable begin record the steps are held to a line over the first nine tenths of the spread and the publish's batches to the rest (the steps had half until goal run G1796951689472: the publish writes what its anchor needs, `publish_pages` on the run's line, which is a small part of a run's pages), the task parking")

rep('kds.conf.sample',
"""# percent, 0 to 90. The run's own writes take the first half of the spread and
# its publish the rest, each batch held until the clock reaches its share, so""",
"""# percent, 0 to 90. The run's own writes take the first nine tenths of the
# spread and its publish the rest, each batch held until the clock reaches its share, so""")

rep('manual/server/server.md',
"its own writes over the first half of the spread, its publish over the rest.",
"its own writes over the first nine tenths of the spread, its publish over the rest.")

rep('manual/server/backup-restore.md',
"a checkpoint takes to write its pages (half of `checkpoint_spread_percent`",
"a checkpoint takes to write its pages (`checkpoint_spread_percent`")
print('ok')
