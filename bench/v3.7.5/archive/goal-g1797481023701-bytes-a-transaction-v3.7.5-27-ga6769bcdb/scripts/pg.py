import json,glob,sys
for rd in sys.argv[1:]:
    p=[x for x in glob.glob(rd+'/DBC*/rep*') if 'discard' not in x][0]
    d=json.load(open(p+'/collect.json')); dr=json.load(open(p+'/driver.json')); n=dr['throughput']['tpm']/60*dr['measure_s']
    a,b=d['os_start']['disk'],d['os_end']['disk']; dd={k:b[k]-a[k] for k in b}
    o={'nopm':dr['throughput']['nopm'],'tx':round(n),'dev_write_B_tx':round(dd['write_sectors']*512/n),'writes_tx':round(dd['writes']/n,3),'dev_write_ms':round(dd['write_ms']/dd['writes'],2),'read_B_tx':round(dd['read_sectors']*512/n)}
    if 'flushes' in dd: o['flushes_s']=round(dd['flushes']/dr['measure_s']); o['flush_ms']=round(dd.get('flush_ms',0)/max(dd['flushes'],1),3)
    if 'wal' in d['engine_start']:
        s,e=d['engine_start']['wal'],d['engine_end']['wal']; w=lambda k:e[k]-s[k]
        o.update(wal_B_tx=round(w('wal_bytes')/n),fpi_tx=round(w('wal_fpi')/n,3),rec_tx=round(w('wal_records')/n,2),syncs_s=round(w('wal_sync')/dr['measure_s']),sync_ms=round(w('wal_sync_time')/w('wal_sync'),3))
        s,e=d['engine_start']['checkpointer'],d['engine_end']['checkpointer']; w=lambda k:e[k]-s[k]
        o.update(ckpt_req=w('num_requested'),ckpt_timed=w('num_timed'),ckpt_buf_tx=round(w('buffers_written')/n,3),ckpt_sync_s=w('sync_time')/1e3)
    print(rd[-21:],o); print('   disk keys',list(dd))
