// LD_PRELOAD shim for a power cut: every pwrite to the data file or the log is journalled with the bytes it replaces
// (KDS_JOURNAL, a shared mapping that outlives kill -9), and a sync records which writes it made durable. After the
// kill, h43_torture.py (_power=1) puts back, page by page, a state the device could hold: see `power_cut` in h43_lib.py.
// A sync sleeps 0..KDS_SYNC_US and never reaches the disk. gcc -shared -fPIC -O2 -o <out>.so power.c -ldl -lpthread
#define _GNU_SOURCE
#include <dlfcn.h>
#include <fcntl.h>
#include <pthread.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>
struct rec { uint32_t kind, flags; uint64_t ino, off, len, seq; };  // kind 1 write, 2 sync; flags 1: old bytes all zero
static pthread_mutex_t mu = PTHREAD_MUTEX_INITIALIZER;
static pthread_once_t once = PTHREAD_ONCE_INIT;
static uint8_t* map; static uint64_t cap = 6ull << 30, at = 8, seq; static int us = 800;
static ssize_t (*rpw)(int, const void*, size_t, off_t);
static void init(void) {
  rpw = dlsym(RTLD_NEXT, "pwrite");
  char* e = getenv("KDS_SYNC_US"); if (e) us = atoi(e);
  char* j = getenv("KDS_JOURNAL"); if (!j) return;
  int fd = open(j, O_RDWR | O_CREAT | O_TRUNC, 0600); if (fd < 0 || ftruncate(fd, cap)) abort();
  map = mmap(0, cap, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0); if (map == MAP_FAILED) abort(); close(fd);
}
static void put(struct rec* r, const void* old) {  // mu held
  uint64_t n = sizeof *r + (old ? (r->len + 7) / 8 * 8 : 0); if (at + n > cap) abort();
  memcpy(map + at, r, sizeof *r); if (old) memcpy(map + at + sizeof *r, old, r->len);
  at += n; __atomic_store_n((uint64_t*)map, at, __ATOMIC_RELEASE);
}
ssize_t pwrite(int fd, const void* b, size_t n, off_t o) {
  pthread_once(&once, init); struct stat st;
  if (!map || fstat(fd, &st) || !S_ISREG(st.st_mode)) return rpw(fd, b, n, o);
  pthread_mutex_lock(&mu);
  uint8_t* old = calloc(1, n); ssize_t g = 0; while (g < (ssize_t)n) { ssize_t k = pread(fd, old + g, n - g, o + g); if (k <= 0) break; g += k; }
  int z = 1; for (size_t i = 0; i < n && z; i++) z = old[i] == 0;
  struct rec r = {1, z, st.st_ino, o, n, ++seq}; put(&r, z ? 0 : old); free(old);
  ssize_t w = rpw(fd, b, n, o); pthread_mutex_unlock(&mu); return w;
}
static int sy(int fd) {
  pthread_once(&once, init); struct stat st; static __thread unsigned s; if (!s) s = (unsigned)(size_t)&s ^ getpid();
  pthread_mutex_lock(&mu); uint64_t q = seq; pthread_mutex_unlock(&mu);
  if (us > 0) usleep(rand_r(&s) % us);
  if (map && !fstat(fd, &st)) { pthread_mutex_lock(&mu); struct rec r = {2, 0, st.st_ino, 0, 0, q}; put(&r, 0); pthread_mutex_unlock(&mu); }
  return 0;
}
int fsync(int fd) { return sy(fd); }
int fdatasync(int fd) { return sy(fd); }
int sync_file_range(int fd, off_t o, off_t n, unsigned f) { return 0; }
