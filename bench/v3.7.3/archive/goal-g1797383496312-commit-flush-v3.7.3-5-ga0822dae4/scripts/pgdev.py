import json,glob,os
for p in sorted(glob.glob(os.path.expanduser('~/bench-runs/dpa/runs/*/DBC0[12]-*/rep*'))):
  try:
    d=json.load(open(p+'/collect.json'));dr=json.load(open(p+'/driver.json'));a,b=d['os_start']['disk'],d['os_end']['disk'];x={k:b[k]-a[k] for k in b};w=dr['measure_s']
    h=json.load(open(p+'/host_load.json')).get('device_probe',{})
    print(p.split('/runs/')[1],int(dr['throughput']['nopm']),{k:round(v/w,1) for k,v in x.items()}, 'probe',h.get('syncs'))
  except Exception as e: pass
