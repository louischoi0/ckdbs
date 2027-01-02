// LD_PRELOAD shim: a sync sleeps a random 0..KDS_SYNC_US and returns. kill -9 keeps the page cache, so the crash
// model (process death) is unchanged while the host's disk is shared. gcc -shared -fPIC -O1 -o <out>.so nosync.c
#define _GNU_SOURCE
#include <stdlib.h>
#include <unistd.h>
#include <fcntl.h>
static int nap(void){static int m=-1;static __thread unsigned s;if(m<0){char*e=getenv("KDS_SYNC_US");m=e?atoi(e):800;}
 if(!s)s=(unsigned)(size_t)&s^getpid(); if(m>0)usleep(rand_r(&s)%m); return 0;}
int fsync(int fd){return nap();}
int fdatasync(int fd){return nap();}
int sync_file_range(int fd,off_t o,off_t n,unsigned f){return 0;}
