import json,sys
base='/home/ukjin/bench-runs/dpa/runs/20261204-215506/DBC-C02-ICR-KDS-0015/'
for rep in ('rep1','rep2','rep3','rep3.set-aside-oracle-io'):
    d=json.load(open(base+rep+'/collect.json'))
    a=d['os_start'];b=d['os_end']
    dd={k:b['disk'][k]-a['disk'][k] for k in b['disk']}
    dr=json.load(open(base+rep+'/driver.json'))
    tx=sum(dr['tx'][t]['commits'] for t in dr['tx'])
    es=d['engine_start'];ee=d['engine_end']
    ms={(r[0],r[1]):r[2] for r in es['meta']}; me={(r[0],r[1]):r[2] for r in ee['meta']}
    def md(sec,f): return int(me[(sec,f)])-int(ms[(sec,f)])
    logb=md('wal','wal_append_lsn')
    print('==',rep,'tx',tx,'nopm',dr['throughput']['nopm'])
    print('  disk: written GB %.1f (%.1f MB/s) writes %d (%.0f/s) avg write KB %.1f write_ms/write %.2f io_ms %.0f%% flushcnt? %d read GB %.2f'%(dd['write_sectors']*512/1e9, dd['write_sectors']*512/1e6/600, dd['writes'], dd['writes']/600, dd['write_sectors']*512/1e3/dd['writes'], dd['write_ms']/dd['writes'], dd['io_ms']/6000, dd['flush_ms'], dd['read_sectors']*512/1e9))
    print('  log GB %.2f (%.1f KB/tx) device KB/tx %.1f ratio dev/log %.2f'%(logb/1e9, logb/1e3/tx, dd['write_sectors']*512/1e3/tx, dd['write_sectors']*512/logb))
    print('  ckpt pages',md('contention','contention_checkpoint_pages_written'),'= GB %.1f'%(md('contention','contention_checkpoint_pages_written')*8192/1e9),'rolls',md('wal','wal_rolls'),'body GB %.1f'%(md('wal','wal_rolls')*64*1.048576/1e3),'data_syncs',md('contention','contention_data_syncs'),'images GB %.2f'%(md('pool','pool_fetch_image_bytes')/1e9), 'syncs_writer',md('contention','contention_syncs_writer'))
    print('  os keys',{k:(list(v.keys())[:12] if isinstance(v,dict) else v) for k,v in b.items() if k!='disk'})
