// Log-sync probe: buffered pwrite+fdatasync vs O_DIRECT|O_DSYNC pwrite on a prewritten file,
// with or without a "data file" writer (buffered 128 x 8K pages then fdatasync) beside it.
#define _GNU_SOURCE
#include <fcntl.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
static double now(void){struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return t.tv_sec+t.tv_nsec*1e-9;}
static volatile int stop_flag=0;
static int cmpd(const void*a,const void*b){double x=*(double*)a,y=*(double*)b;return x<y?-1:x>y;}
#define SEG (64u<<20)
typedef struct{int direct;int id;double secs;double*lat;long n;const char*path;}arg_t;
static void*logger(void*p){arg_t*a=p;int fl=O_RDWR|(a->direct?O_DIRECT|O_DSYNC:0);int fd=open(a->path,fl);if(fd<0){perror("open");exit(1);}
  void*buf;posix_memalign(&buf,4096,4096);memset(buf,0x5a,4096);
  uint64_t off=(uint64_t)a->id*(SEG/4);double end=now()+a->secs;long n=0;
  while(now()<end&&n<4000000){double t0=now();if(pwrite(fd,buf,4096,off)!=4096){perror("pwrite");exit(1);}
    if(!a->direct&&fdatasync(fd)){perror("fdatasync");exit(1);}
    a->lat[n++]=now()-t0;off+=4096;if(off>=(uint64_t)(a->id+1)*(SEG/4))off=(uint64_t)a->id*(SEG/4);}
  a->n=n;close(fd);return 0;}
static void*datawriter(void*p){const char*path=p;int fd=open(path,O_RDWR);char*buf=malloc(8192);memset(buf,7,8192);unsigned s=1;
  while(!stop_flag){for(int i=0;i<128;i++){s=s*1103515245+12345;uint64_t pg=(s>>8)%(131072);pwrite(fd,buf,8192,pg*8192);}
    fdatasync(fd);usleep(20000);}
  close(fd);return 0;}
static void prefill(const char*path,uint64_t size){int fd=open(path,O_RDWR|O_CREAT,0644);char*buf=calloc(1,1<<20);
  for(uint64_t o=0;o<size;o+=1<<20)pwrite(fd,buf,1<<20,o);fsync(fd);close(fd);free(buf);}
int main(int argc,char**argv){int direct=atoi(argv[1]),threads=atoi(argv[2]),withdata=atoi(argv[3]);double secs=atof(argv[4]);
  prefill("L.dat",SEG);if(withdata&&access("D.dat",F_OK))prefill("D.dat",1ull<<30);
  pthread_t dt;if(withdata)pthread_create(&dt,0,datawriter,"D.dat");
  pthread_t th[8];arg_t a[8];for(int i=0;i<threads;i++){a[i]=(arg_t){direct,i,secs,malloc(sizeof(double)*4000000),0,"L.dat"};pthread_create(&th[i],0,logger,&a[i]);}
  long tot=0;for(int i=0;i<threads;i++){pthread_join(th[i],0);tot+=a[i].n;}
  stop_flag=1;if(withdata)pthread_join(dt,0);
  double*all=malloc(sizeof(double)*tot);long k=0;double sum=0,sum2=0;for(int i=0;i<threads;i++)for(long j=0;j<a[i].n;j++){all[k++]=a[i].lat[j];sum+=a[i].lat[j];sum2+=a[i].lat[j]*a[i].lat[j];}
  qsort(all,tot,sizeof(double),cmpd);
  printf("direct=%d threads=%d data=%d  ops/s=%.0f mean=%.0fus p50=%.0f p90=%.0f p99=%.0f p99.9=%.0f max=%.0fus residual(E[S^2]/2E[S])=%.0fus\n",direct,threads,withdata,tot/secs,sum/tot*1e6,all[tot/2]*1e6,all[tot*9/10]*1e6,all[tot*99/100]*1e6,all[tot*999/1000]*1e6,all[tot-1]*1e6,sum2/(2*sum)*1e6);
  return 0;}
