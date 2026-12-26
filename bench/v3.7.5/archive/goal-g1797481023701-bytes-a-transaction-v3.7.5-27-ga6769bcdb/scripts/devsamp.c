// samples /sys/block/<dev>/stat every <us>; prints ns and the 17 fields' needed ones, binary lines
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <unistd.h>
int main(int c,char**v){char p[128];snprintf(p,128,"/sys/block/%s/stat",v[1]);int us=atoi(v[2]),sec=atoi(v[3]);int fd=open(p,O_RDONLY);FILE*o=fopen(v[4],"w");
 snprintf(p,128,"/sys/block/%s/inflight",v[1]);int f2=open(p,O_RDONLY);struct timespec t,s;clock_gettime(CLOCK_MONOTONIC,&s);
 for(;;){clock_gettime(CLOCK_MONOTONIC,&t);if(t.tv_sec-s.tv_sec>=sec)break;char b[512];int k=pread(fd,b,500,0);b[k]=0;unsigned long long a[17]={0};
  char*q=b;for(int i=0;i<17;i++)a[i]=strtoull(q,&q,10);k=pread(f2,b,60,0);b[k]=0;unsigned r,w;sscanf(b,"%u %u",&r,&w);
  fprintf(o,"%llu %u %u %llu %llu %llu %llu %llu %llu %llu\n",(unsigned long long)t.tv_sec*1000000000ull+t.tv_nsec,r,w,a[0],a[4],a[5],a[6],a[7],a[15],a[16]);
  usleep(us);}fclose(o);}
