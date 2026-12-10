// Goal run G1796863950772 probe: a lone log syncer beside a data-file writer, on the host's device.
// log mode:  f = buffered pwrite + fdatasync (what the engine does); d = O_DIRECT|O_DSYNC pwrite into written extents
//            (the kernel sends it as a FUA write, no cache flush, when nothing of the file's metadata moved).
// data mode: n = no data writer; s = 128 random 8 KiB pages then fdatasync; w = 128 pages then sync_file_range(WRITE);
//            b = 128 pages, buffered only (the kernel's writeback alone).
//            p = w, and an fdatasync of the data file every <period> batches (a checkpoint's publish).
// usage: fua <dir> <log f|d> <data n|s|w|b|p> <seconds> <data MiB/s> [log write bytes, default 16384] [gap us, default 0] [pages a batch, default 128] [period]
#define _GNU_SOURCE
#include <fcntl.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <sys/stat.h>
static double now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec * 1e-9; }
static volatile int stop_flag;
static char dpath[512]; static char dmode; static int dbatch = 128; static int dperiod = 0; static double drate; static uint64_t dpages_written, dsyncs;
#define DATA_BYTES (1024ull << 20)
#define LOG_BYTES (256ull << 20)
static void prewrite(const char* path, uint64_t bytes) {
    struct stat st;
    if (stat(path, &st) == 0 && (uint64_t)st.st_size == bytes) return;
    int fd = open(path, O_RDWR | O_CREAT | O_TRUNC, 0600);
    char* buf = malloc(1 << 20); memset(buf, 0x5a, 1 << 20);
    for (uint64_t o = 0; o < bytes; o += 1 << 20) if (pwrite(fd, buf, 1 << 20, o) != 1 << 20) { perror("prewrite"); exit(1); }
    fsync(fd); close(fd); free(buf);
}
static void* roll_thread(void* arg) {
    // r: every 3 s, 64 MiB read from the data file in 1 MiB O_DIRECT preads (a pooled body's ReadWhole, uncached).
    // z: every 3 s, 64 MiB of zeros in 1 MiB pwrites into a scratch file, then fsync (a body built).
    (void)arg;
    char* buf; if (posix_memalign((void**)&buf, 4096, 1 << 20)) return NULL; memset(buf, 0, 1 << 20);
    char zpath[600]; snprintf(zpath, sizeof zpath, "%s.body", dpath);
    int fd = dmode == 'r' ? open(dpath, O_RDONLY | O_DIRECT) : open(zpath, O_RDWR | O_CREAT, 0600);
    uint64_t k = 0; double t0 = now();
    while (!stop_flag) {
        double a = now();
        for (int i = 0; i < 64 && !stop_flag; ++i) {
            if (dmode == 'r') { if (pread(fd, buf, 1 << 20, ((k * 64 + i) % 1024) << 20) < 0) perror("pread"); }
            else if (pwrite(fd, buf, 1 << 20, (uint64_t)i << 20) < 0) perror("pwrite");
        }
        if (dmode == 'z') fsync(fd);
        fprintf(stderr, "  %s of 64 MiB took %.0f ms\n", dmode == 'r' ? "read" : "build", (now() - a) * 1e3);
        ++k; ++dsyncs;
        while (!stop_flag && now() < t0 + 3.0 * k) usleep(1000);
    }
    close(fd); if (dmode == 'z') unlink(zpath); return NULL;
}
static void* data_thread(void* arg) {
    (void)arg;
    if (dmode == 'r' || dmode == 'z') return roll_thread(arg);
    int fd = open(dpath, O_RDWR);
    char page[8192]; memset(page, 0x33, sizeof page);
    uint64_t x = 88172645463325252ull; double t0 = now(); uint64_t n = 0;
    while (!stop_flag) {
        for (int i = 0; i < dbatch; ++i) {
            x ^= x << 13; x ^= x >> 7; x ^= x << 17;
            page[0] = (char)x;
            if (pwrite(fd, page, 8192, (x % (DATA_BYTES / 8192)) * 8192) != 8192) { perror("data pwrite"); exit(1); }
        }
        n += dbatch;
        if (dmode == 's') { fdatasync(fd); ++dsyncs; }
        else if (dmode == 'w' || dmode == 'p') { sync_file_range(fd, 0, 0, SYNC_FILE_RANGE_WRITE); ++dsyncs; }
        if (dmode == 'p' && dperiod && (n / dbatch) % dperiod == 0) { double a = now(); fdatasync(fd); fprintf(stderr, "  data fdatasync %.1f ms\n", (now() - a) * 1e3); }
        double due = t0 + (double)n * 8192 / (drate * 1048576.0);
        while (!stop_flag && now() < due) usleep(200);
    }
    dpages_written = n; close(fd); return NULL;
}
static int cmp(const void* a, const void* b) { double x = *(const double*)a, y = *(const double*)b; return x < y ? -1 : x > y; }
int main(int argc, char** argv) {
    if (argc < 6) { fprintf(stderr, "usage\n"); return 2; }
    const char* dir = argv[1]; char lmode = argv[2][0]; dmode = argv[3][0]; double secs = atof(argv[4]); drate = atof(argv[5]);
    size_t wbytes = argc > 6 ? (size_t)atol(argv[6]) : 16384; long gap = argc > 7 ? atol(argv[7]) : 0; if (argc > 8) dbatch = atoi(argv[8]); if (argc > 9) dperiod = atoi(argv[9]);
    char lpath[512]; snprintf(lpath, sizeof lpath, "%s/probe.log", dir); snprintf(dpath, sizeof dpath, "%s/probe.data", dir);
    prewrite(lpath, LOG_BYTES); if (dmode != 'n') prewrite(dpath, DATA_BYTES);
    sync(); sleep(3);
    int fd = open(lpath, lmode == 'd' ? O_RDWR | O_DIRECT | O_DSYNC : O_RDWR);
    if (fd < 0) { perror("open log"); return 1; }
    char* buf; if (posix_memalign((void**)&buf, 4096, wbytes)) return 1; memset(buf, 0x77, wbytes);
    pthread_t th; if (dmode != 'n') pthread_create(&th, NULL, data_thread, NULL);
    size_t cap = 4000000; double* lat = malloc(cap * sizeof *lat); size_t n = 0; uint64_t off = 0;
    double t0 = now(), t = t0;
    while (t - t0 < secs && n < cap) {
        buf[0] = (char)n;
        if (pwrite(fd, buf, wbytes, off) != (ssize_t)wbytes) { perror("log pwrite"); return 1; }
        if (lmode == 'f' && fdatasync(fd)) { perror("fdatasync"); return 1; }
        double t1 = now(); lat[n++] = t1 - t; off += wbytes; if (off + wbytes > LOG_BYTES) off = 0;
        if (gap) usleep(gap);
        t = now();
    }
    double el = now() - t0; stop_flag = 1; if (dmode != 'n') pthread_join(th, NULL);
    double sum = 0; for (size_t i = 0; i < n; ++i) sum += lat[i];
    qsort(lat, n, sizeof *lat, cmp);
    size_t over8 = 0; for (size_t i = 0; i < n; ++i) if (lat[i] >= 0.0082) ++over8;
    printf("batch=%d period=%d ", dbatch, dperiod); printf("log=%c data=%c rate=%.0fMiB/s wbytes=%zu gap=%ldus: syncs=%zu in %.1fs (%.0f/s) mean=%.0fus p50=%.0f p90=%.0f p99=%.0f p99.9=%.0f max=%.0fus over8.2ms=%zu | data pages=%llu (%.1f MiB/s) data syncs=%llu\n",
           lmode, dmode, drate, wbytes, gap, n, el, n / el, sum / n * 1e6, lat[n / 2] * 1e6, lat[n * 9 / 10] * 1e6, lat[n * 99 / 100] * 1e6, lat[n * 999 / 1000] * 1e6, lat[n - 1] * 1e6, over8,
           (unsigned long long)dpages_written, dpages_written * 8192.0 / 1048576.0 / el, (unsigned long long)dsyncs);
    return 0;
}
