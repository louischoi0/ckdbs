// LD_PRELOAD I/O tracer: one 40-byte record a call, per-thread buffers, written to $IOTRACE_OUT.<tid>
#define _GNU_SOURCE
#include <dlfcn.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/syscall.h>
#include <time.h>
#include <unistd.h>
struct rec { uint64_t t0, t1; uint64_t off; uint32_t len; uint8_t op, cls; uint16_t fd; uint32_t tid, ino; };
static __thread struct rec *buf; static __thread int n, tid, out = -1;
static int on = -1;
#define CAP 2048
static uint8_t cls_of[65536]; // 0 unknown; 1 data file; 2 log segment; 3 other
static uint64_t now(void){struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return t.tv_sec*1000000000ull+t.tv_nsec;}
static int enabled(void){ if(on<0){char p[256];ssize_t k=readlink("/proc/self/exe",p,255);if(k<0)k=0;p[k]=0;on=strstr(p,"kds_server")!=0&&getenv("IOTRACE_OUT");}return on;}
static void flushb(void){ if(out<0){char p[300];snprintf(p,300,"%s.%d",getenv("IOTRACE_OUT"),tid);out=open(p,O_CREAT|O_WRONLY|O_APPEND,0644);}
  if(n>0&&out>=0){ssize_t r=write(out,buf,n*sizeof*buf);(void)r;} n=0;}
static uint8_t classify(int fd){ char l[64],p[512];snprintf(l,64,"/proc/self/fd/%d",fd);ssize_t k=readlink(l,p,511);if(k<0)return 3;p[k]=0;
  char*b=strrchr(p,'/');b=b?b+1:p; if(strstr(b,"kds.db"))return 1; if(strstr(b,"wal")||strstr(b,"seg")||strstr(b,"pool"))return 2; return 3;}
static uint8_t cls(int fd){ if(fd<0||fd>65535)return 3; if(!cls_of[fd])cls_of[fd]=classify(fd); return cls_of[fd];}
static void put(int op,int fd,uint64_t off,uint32_t len,uint64_t t0){ uint64_t t1=now(); if(!buf){buf=malloc(CAP*sizeof*buf);tid=syscall(SYS_gettid);}
  struct rec*r=&buf[n++]; r->t0=t0;r->t1=t1;r->off=off;r->len=len;r->op=op;r->cls=cls(fd);r->fd=fd;r->tid=tid;r->ino=0; if(n==CAP||op!=1&&n>256)flushb();}
#define REAL(name) static __typeof__(name)*real; if(!real)real=dlsym(RTLD_NEXT,#name)
ssize_t pwrite(int fd,const void*b,size_t l,off_t o){REAL(pwrite);if(!enabled())return real(fd,b,l,o);uint64_t t=now();ssize_t r=real(fd,b,l,o);put(1,fd,o,l,t);return r;}
ssize_t pwrite64(int fd,const void*b,size_t l,off64_t o){return pwrite(fd,b,l,o);}
int fdatasync(int fd){REAL(fdatasync);if(!enabled())return real(fd);uint64_t t=now();int r=real(fd);put(2,fd,0,0,t);return r;}
int fsync(int fd){REAL(fsync);if(!enabled())return real(fd);uint64_t t=now();int r=real(fd);put(3,fd,0,0,t);return r;}
int sync_file_range(int fd,off64_t o,off64_t l,unsigned f){REAL(sync_file_range);if(!enabled())return real(fd,o,l,f);uint64_t t=now();int r=real(fd,o,l,f);put(4,fd,o,f,t);return r;}
int close(int fd){REAL(close);if(fd>=0&&fd<65536)cls_of[fd]=0;return real(fd);}
