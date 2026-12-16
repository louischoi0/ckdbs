// Replays C01's I/O shape: a log writer (append, sync, 800 us gap) beside a paced checkpoint writer.
// usage: iomix <dir> <sec> <logmode: fds|fua> <datamode> <pages/s> <k>
// datamode: none | ds (fdatasync by a second thread every k pages) | wb (sync_file_range start) | rw (start+wait each k pages, no flush)
//           | dio (O_DIRECT pwrite, one run at a time) 
#define _GNU_SOURCE
#include <fcntl.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#define NPG 180000
#define LOGSZ (64ull<<20)
static volatile int stop; static char dir[300],*dm,*lm; static int rate,K; static int dfd,dfd2; static volatile long want,done,wrote;
static double now(void){struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return t.tv_sec*1e6+t.tv_nsec/1e3;}
static void fill(const char*p,uint64_t sz){ if(access(p,F_OK)==0){int f=open(p,O_RDWR);if(lseek(f,0,SEEK_END)==(off_t)sz){close(f);return;}close(f);}
 int f=open(p,O_CREAT|O_RDWR|O_TRUNC,0644);char*b=malloc(1<<20);for(int i=0;i<1<<20;i++)b[i]=rand();for(uint64_t o=0;o<sz;o+=1<<20)if(pwrite(f,b,1<<20,o)<0)perror("w");fsync(f);close(f);}
static void*syncer(void*_){long seen=0;while(!stop){if(want>seen){seen=want;fdatasync(dfd);done=seen;}else usleep(100);}return 0;}
static void*data(void*_){ uint32_t s=7;char*b;posix_memalign((void**)&b,4096,1<<20);for(int i=0;i<1<<20;i++)b[i]=rand();double t0=now();long n=0;int owed=0;
 while(!stop){ uint32_t pg=rand_r(&s)%8; // one ascending sweep over the file, dirty pages about 27 %
  int last=-1;(void)last;off_t kstart=-1;
  for(;pg<NPG&&!stop;){ int run=1; while(run<4&&rand_r(&s)%100<20)run++; b[rand_r(&s)%8192]++; 
    pwrite(strcmp(dm,"dio")?dfd:dfd2,b,run*8192,(off_t)pg*8192); if(kstart<0)kstart=pg; n+=run;owed+=run;wrote=n;pg+=run;
    if(owed>=K){ if(!strcmp(dm,"ds"))want++; else if(!strcmp(dm,"wb"))sync_file_range(dfd,0,0,SYNC_FILE_RANGE_WRITE);
      else if(!strcmp(dm,"rw"))sync_file_range(dfd,(off_t)kstart*8192,(off_t)(pg-kstart)*8192,7); owed=0;kstart=-1;}
    pg+=1+rand_r(&s)%6;
    double due=t0+n*1e6/rate,nw=now(); if(due>nw)usleep(due-nw); }
 } return 0;}
static int bodyms;static float ps[600];static void*body(void*_){char*z=calloc(1,1<<20);char p[400];int i=0;while(!stop){snprintf(p,400,"%s/body.%d",dir,i++%16);unlink(p);int f=open(p,O_CREAT|O_RDWR,0644);
 for(int k=0;k<64&&!stop;k++)pwrite(f,z,1<<20,(off_t)k<<20);fsync(f);close(f);for(int k=0;k<bodyms/10&&!stop;k++)usleep(10000);}return 0;}
static int cmp(const void*a,const void*b){double x=*(double*)a,y=*(double*)b;return x<y?-1:x>y;}
int main(int c,char**v){ snprintf(dir,300,"%s",v[1]);int sec=atoi(v[2]);lm=v[3];dm=v[4];rate=atoi(v[5]);K=atoi(v[6]);bodyms=c>7?atoi(v[7]):0;int lrate=c>8?atoi(v[8]):30;
 char p[400],q[400];snprintf(p,400,"%s/data.f",dir);fill(p,(uint64_t)NPG*8192);dfd=open(p,O_RDWR);dfd2=open(p,O_RDWR|O_DIRECT);
 snprintf(q,400,"%s/log.f",dir);fill(q,LOGSZ*8);int fua=!strcmp(lm,"fua");int lf=open(q,O_RDWR|(fua?O_DIRECT|O_DSYNC:0));
 char*b;posix_memalign((void**)&b,4096,1<<20);for(int i=0;i<1<<20;i++)b[i]=rand();
 pthread_t a,d;if(strcmp(dm,"none"))pthread_create(&a,0,data,0);if(!strcmp(dm,"ds"))pthread_create(&d,0,syncer,0);
 pthread_t bb;if(bodyms)pthread_create(&bb,0,body,0);double t0=now(),tl=t0,wmb=0;int secs=0,stall=0;double ss=0;int sn=0;double*L=malloc(8*4000000);int n=0;double sumw=0,tot=0;uint64_t o=0; int len=24576;
 while(now()-t0<sec*1e6){ double s=now(); len=(int)((s-tl)*lrate/4096+1)*4096; if(len>1<<20)len=1<<20; if(len<8192)len=8192; tl=s; if(o+len>LOGSZ*8)o=0; pwrite(lf,b,len,o); if(!fua)fdatasync(lf); double e=now();L[n++]=e-s; o+=fua?len:len-2048; if(o+len>LOGSZ*8)o=0;
   wmb+=len/1e6; ss+=e-s;sn++; if(e-t0>(secs+1)*1e6){ if(ss/sn>8000)stall+=(int)((e-t0)/1e6)-secs; for(int q=secs;q<(int)((e-t0)/1e6)&&q<600;q++)ps[q]=ss/sn/1000;secs=(int)((e-t0)/1e6);ss=0;sn=0;} double cyc=e-s+800; double l=e-s; tot+=cyc; sumw+=cyc*(cyc/2+l); usleep(740);}
 stop=1; qsort(L,n,8,cmp);double s=0,big=0;for(int i=0;i<n;i++){s+=L[i];if(L[i]>8200)big+=L[i];}
 printf("%-4s %-4s rate=%d k=%d syncs=%d mean=%.0f p50=%.0f p90=%.0f p99=%.0f p999=%.0f max=%.0f share>=8.2ms=%.2f n>=8.2ms=%.3f commit_wait~%.0f datapages/s=%.0f stall_s=%d/%d logMB/s=%.1f body=%d\n",lm,dm,rate,K,n,s/n,L[n/2],L[n*9/10],L[n*99/100],L[(long)n*999/1000],L[n-1],big/s,0.0+({int k=0;for(int i=0;i<n;i++)k+=L[i]>8200;(double)k/n;}),sumw/tot,wrote/(double)sec,stall,secs,wmb/sec,bodyms);
 printf("   sync ms by second:");for(int i=0;i<secs&&i<600;i++)printf(" %.*f",ps[i]<10?1:0,ps[i]);printf("\n");return 0;}
