import sys,glob,statistics as S,os
sys.path.insert(0,'/home/ukjin/bench-runs/et/s2')
from ana import load,RUNS
for pre in ('A5-strict-held','B-strict-ckpt200','C5-group-held'):
  for ph in ('payment','new-order'):
    for v in ('old','new'):
        rs=[load(os.path.basename(t))[ph] for t in sorted(glob.glob(f'{RUNS}/{pre}-{v}-r?'))]
        keys=['commit','execution','parse_optimise','formatting_client']
        print(pre,ph,v,len(rs),{k:round(S.median([r['bd'][k] for r in rs]),1) for k in keys},'bytes/c',round(S.median([r['bytes'] for r in rs])),'cpu',round(S.median([r['srvcpu'] for r in rs]),1),'wf_flush med',round(S.median([r['wf_flush'] for r in rs]),1),'wfmin',round(min(r['wf_commit'] for r in rs),1),'wfmax',round(max(r['wf_commit'] for r in rs),1),'mean',round(S.median([r['mean'] for r in rs]),1))
