from srv import *
s=Srv('r16',port=25998); a=s.c(); q(a,"CREATE TABLE t (id int64 PRIMARY KEY, a int64)"); q(a,"INSERT INTO t VALUES (1,1),(2,2)"); s.stop()
import hashlib
f=s.d+'/kds.db'; b=open(f,'rb').read()
def pages(x): return [hashlib.md5(x[i*8192:(i+1)*8192]).hexdigest() for i in range(20)]
z=bytearray(b); z[8192:16384]=bytes(8192); open(f,'wb').write(z); before=pages(z)
p=subprocess.Popen([B+'/'+os.environ.get('KB','build')+'/kds_server','--config',s.d+'/k.conf'],stdout=subprocess.PIPE,stderr=subprocess.STDOUT,cwd=s.d)
time.sleep(3); rc=p.poll()
if rc is None: 
    print('MOUNTED'); c=s.c(); q(c,"SELECT * FROM t"); p.terminate(); p.wait()
else: print('refused',rc,p.stdout.read().decode()[-600:])
after=pages(open(f,'rb').read()); print('pages rewritten:',[i for i in range(20) if before[i]!=after[i]])
# put page 1 back: does the volume open again?
n=bytearray(open(f,'rb').read()); n[8192:16384]=b[8192:16384]; open(f,'wb').write(n)
p=subprocess.Popen([B+'/'+os.environ.get('KB','build')+'/kds_server','--config',s.d+'/k.conf'],stdout=subprocess.PIPE,stderr=subprocess.STDOUT,cwd=s.d); time.sleep(3); rc=p.poll()
if rc is None: print('page1 restored: MOUNTED'); c=s.c(); q(c,"SELECT * FROM t"); p.terminate(); p.wait()
else: print('page1 restored: refused',p.stdout.read().decode()[-500:])
