// KG-507 probe 4: does the ~10 ms sync mode follow the flush (buffered pwrite + fdatasync) or the device whatever
// the path - mode `direct` opens O_DIRECT|O_DSYNC and `dsync` O_DSYNC, neither calling fdatasync; `seq` as probe3.
// One thread: pwrite(sz) + fdatasync on a prewritten 256 MiB file. Modes: seq (advancing offset), same (one block
// rewritten), and a pause between ops. Prints stalls (> 4 ms) per MiB and per second, and how regular the gaps are.
#define _GNU_SOURCE
#include <fcntl.h>
#include <pthread.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
static double now(void){struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return t.tv_sec+t.tv_nsec*1e-9;}
static int cmpd(const void*a,const void*b){double x=*(double*)a,y=*(double*)b;return x<y?-1:x>y;}
#define FSZ (256u<<20)
static volatile int stop_flag=0;
// A checkpoint-like writer beside the log: 128 random 8 KiB pages buffered, fdatasync, 20 ms rest.
static void*datawriter(void*p){const char*path=p;int fd=open(path,O_RDWR|O_CREAT,0644);
  if(lseek(fd,0,SEEK_END)<(off_t)(1u<<30)){char*z=calloc(1,1<<20);for(uint64_t o=0;o<(1u<<30);o+=1<<20)pwrite(fd,z,1<<20,o);fsync(fd);free(z);}
  char*buf=malloc(8192);memset(buf,7,8192);unsigned s=1;
  while(!stop_flag){for(int i=0;i<128;i++){s=s*1103515245+12345;uint64_t pg=(s>>8)%(131072);pwrite(fd,buf,8192,pg*8192);}fdatasync(fd);usleep(20000);}
  close(fd);return 0;}
static void stats(const char*name,double*g,int n){if(n<3){printf(" %s: n=%d",name,n);return;}double s=0,s2=0;for(int i=0;i<n;i++){s+=g[i];s2+=g[i]*g[i];}double m=s/n,sd=sqrt(fmax(0,s2/n-m*m));qsort(g,n,sizeof(double),cmpd);printf(" %s: p10=%.3g p50=%.3g p90=%.3g cv=%.2f",name,g[n/10],g[n/2],g[n*9/10],sd/m);}
int main(int argc,char**argv){size_t sz=atoi(argv[1]);const char*mode=argv[2];int pause_us=atoi(argv[3]);double secs=atof(argv[4]);const char*path=argv[5];int withdata=argc>6?atoi(argv[6]):0;pthread_t dt;if(withdata){pthread_create(&dt,0,datawriter,"D2.dat");sleep(withdata>1?12:1);}
  int direct=!strcmp(mode,"direct"),dsync=!strcmp(mode,"dsync");int fd=open(path,O_RDWR|O_CREAT,0644);
  if(lseek(fd,0,SEEK_END)<(off_t)FSZ){char*z=calloc(1,1<<20);for(uint64_t o=0;o<FSZ;o+=1<<20)pwrite(fd,z,1<<20,o);fsync(fd);free(z);sleep(5);}
  char*buf;posix_memalign((void**)&buf,4096,sz);memset(buf,0x5a,sz);
  if(direct||dsync){close(fd);fd=open(path,O_RDWR|O_DSYNC|(direct?O_DIRECT:0));if(fd<0){perror("open");return 1;}}
  int same=!strcmp(mode,"same");uint64_t off=0;long n=0,stalls=0;double sum=0,t_last=-1;uint64_t b_last=0,bytes=0;
  static double gt[100000],gb[100000],lat[4000000];double t0=now(),end=t0+secs;
  while(now()<end&&n<4000000){double a=now();if(pwrite(fd,buf,sz,same?0:off)!=(ssize_t)sz){perror("pwrite");return 1;}if(!direct&&!dsync)fdatasync(fd);double b=now();double l=b-a;lat[n++]=l;sum+=l;bytes+=sz;
    if(l>0.004){if(t_last>=0&&stalls<100000){gt[stalls]=(a-t_last)*1e3;gb[stalls]=(bytes-b_last)/1048576.0;}stalls++;t_last=a;b_last=bytes;}
    off+=sz;if(off+sz>FSZ)off=0;if(pause_us)usleep(pause_us);}
  double T=now()-t0;stop_flag=1;if(withdata)pthread_join(dt,0);qsort(lat,n,sizeof(double),cmpd);
  printf("data=%d sz=%zu mode=%s pause=%dus: ops/s=%.0f MB/s=%.1f mean=%.0fus p50=%.0f p99=%.0f max=%.0fus stalls=%ld (%.2f%% of ops, %.1f/s, %.2f per MiB, %.0f%% of sync time)",withdata,sz,mode,pause_us,n/T,bytes/1048576.0/T,sum/n*1e6,lat[n/2]*1e6,lat[n*99/100]*1e6,lat[n-1]*1e6,stalls,100.0*stalls/n,stalls/T,stalls/(bytes/1048576.0),0.0);
  int k=stalls>1?(stalls-1<100000?stalls-1:99999):0;stats("gap_ms",gt+1,k);stats("gap_MiB",gb+1,k);printf("\n");return 0;}
