/* Test shim: fsync/fdatasync/sync_file_range answer after 300 us, so the strict and group commit paths
   run at a rate the loaded disk does not allow. Nothing crash-related may be read under it. */
#define _GNU_SOURCE
#include <unistd.h>
#include <fcntl.h>
#include <time.h>
static int nap(void){ struct timespec t={0,300000}; nanosleep(&t,0); return 0; }
int fsync(int fd){ (void)fd; return nap(); }
int fdatasync(int fd){ (void)fd; return nap(); }
int sync_file_range(int fd, off64_t o, off64_t n, unsigned f){ (void)fd;(void)o;(void)n;(void)f; return nap(); }
