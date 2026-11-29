import sys,os
sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
import matrix,drive
if sys.argv[1]=='strace':
    for v in ('old','new'):
        matrix.quiet('T-'+v); matrix.st('strace '+v)
        drive.run_kds(f'T-strace-{v}','kds_'+v,'strict','checkpoint_interval_ms = 600000',5,trace=True)
if sys.argv[1]=='pgmix':
    matrix.pg('D-mix60-PG',60)
matrix.st('DONE '+sys.argv[1]); open(matrix.S2+'/done-'+sys.argv[1],'w').write('1')
