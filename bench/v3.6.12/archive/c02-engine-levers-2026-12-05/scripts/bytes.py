import json
base='/home/ukjin/bench-runs/dpa/runs/20261204-215506/DBC-C02-ICR-KDS-0015/'
for rep in ['rep1','rep2','rep3','rep3.set-aside-oracle-io']:
    c=json.load(open(base+rep+'/collect.json'))
    d=json.load(open(base+rep+'/driver.json'))
    h=json.load(open(base+rep+'/host_load.json'))
    s={ (r[0],r[1]):r[2] for r in c['engine_start']['meta']}
    e={ (r[0],r[1]):r[2] for r in c['engine_end']['meta']}
    def D(sec,f): return float(e[(sec,f)])-float(s[(sec,f)])
    log=D('wal','wal_append_lsn'); rolls=D('wal','wal_rolls'); ck=D('contention','contention_checkpoint_pages_written')
    img=D('pool','pool_fetch_image_bytes'); imgn=D('pool','pool_fetch_images')
    dsync=D('contention','contention_data_syncs'); wsync=D('contention','contention_syncs_writer')
    dev=(c['os_end']['disk']['write_sectors']-c['os_start']['disk']['write_sectors'])*512
    wr=c['os_end']['disk']['writes']-c['os_start']['disk']['writes']
    wms=c['os_end']['disk']['write_ms']-c['os_start']['disk']['write_ms']
    fl=c['os_end']['disk']['flush_ms']-c['os_start']['disk']['flush_ms']
    io=c['os_end']['disk']['io_ms']-c['os_start']['disk']['io_ms']
    tx=sum(v['commits'] for v in d['tx'].values())
    body=rolls*64*2**20; ckb=ck*8192
    cw=[r for r in c['engine_end']['wait_stats'] if r[0] is None and r[1]=='commit.wal_flush'][0]
    cw0=[r for r in c['engine_start']['wait_stats'] if r[0] is None and r[1]=='commit.wal_flush'][0]
    cwn=cw[3]-cw0[3]; cwt=cw[4]-cw0[4]
    print(rep)
    print('  nopm',d['throughput']['nopm'],'tx',tx,'tps',tx/600)
    print('  log GB %.2f  body GB %.2f  ckpt GB %.2f  sum %.2f  device GB %.2f  residual %.2f'%(log/1e9,body/1e9,ckb/1e9,(log+body+ckb)/1e9,dev/1e9,(dev-log-body-ckb)/1e9))
    print('  device MB/s %.1f  engine-accounted MB/s %.1f  writes %d  mean KB/write %.1f  write_ms/write %.2f  util %.1f%%'%(dev/600e6,(log+body+ckb)/600e6,wr,dev/wr/1e3,wms/wr,io/6000))
    print('  per tx: log %.0f B, images %.0f B (%.1f%% of log; %.0f B/image, %d images), body %.0f, ckpt %.0f, device %.0f'%(log/tx,img/tx,100*img/log,img/imgn,imgn,body/tx,ckb/tx,dev/tx))
    print('  syncs writer %d  data syncs %d  flush field %d  commit waits %d  commit wait ms %.2f  commits/sync %.2f  log bytes/sync %.0f'%(wsync,dsync,fl,cwn,cwt/cwn/1e3,cwn/wsync,log/wsync))
    print('  guard',h.get('guard',{}).get('foreign_write_mib'),h.get('guard',{}).get('clean'),h.get('guard',{}).get('reasons'))
