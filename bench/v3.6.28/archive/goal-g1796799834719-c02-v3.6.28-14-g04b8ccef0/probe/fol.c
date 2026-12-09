// Does a small buffered pwrite + fdatasync into a file prewritten in 1 MiB writes send the whole folio to the device?
// usage: fol <path> <build_chunk> <n> <wsz> [direct]
#define _GNU_SOURCE
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
static double now(void){struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return t.tv_sec+t.tv_nsec*1e-9;}
static unsigned long long sectors(void){FILE*f=fopen("/sys/block/nvme0n1/stat","r");unsigned long long v[11];for(int i=0;i<11;i++)fscanf(f,"%llu",&v[i]);fclose(f);return v[6];}
static int cmpd(const void*a,const void*b){double x=*(double*)a,y=*(double*)b;return x<y?-1:x>y;}
#define FSZ (64u<<20)
int main(int argc,char**argv){const char*path=argv[1];size_t chunk=atol(argv[2]);int n=atoi(argv[3]);size_t wsz=atol(argv[4]);int direct=argc>5;
  unlink(path);int fd=open(path,O_RDWR|O_CREAT,0644);char*z=calloc(1,chunk);for(uint64_t o=0;o<FSZ;o+=chunk)pwrite(fd,z,chunk,o);fsync(fd);
  if(direct){close(fd);fd=open(path,O_RDWR|O_DIRECT);}
  char*buf;posix_memalign((void**)&buf,4096,wsz<4096?4096:wsz);memset(buf,0x5a,wsz);sleep(2);
  double*lat=malloc(n*sizeof(double));unsigned long long s0=sectors();double t0=now();uint64_t off=4096*3;
  for(int i=0;i<n;i++){double a=now();size_t w=wsz;uint64_t o=off;if(direct){o=off&~4095ull;w=(wsz+4095)&~4095ull;}pwrite(fd,buf,w,o);fdatasync(fd);lat[i]=now()-a;off+=wsz;if(off+wsz+4096>FSZ)off=0;}
  double T=now()-t0;unsigned long long s1=sectors();qsort(lat,n,sizeof(double),cmpd);
  printf("chunk=%zu wsz=%zu direct=%d n=%d: dev_bytes/op=%.0f ops/s=%.0f p50=%.0fus p90=%.0fus p99=%.0fus\n",chunk,wsz,direct,n,(s1-s0)*512.0/n,n/T,lat[n/2]*1e6,lat[n*9/10]*1e6,lat[n*99/100]*1e6);return 0;}
