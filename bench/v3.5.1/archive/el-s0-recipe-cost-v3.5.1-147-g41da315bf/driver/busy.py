import time
def snap():
    f = [int(x) for x in open("/proc/stat").readline().split()[1:]]
    return sum(f), f[3] + f[4]
a = snap(); time.sleep(2); b = snap()
print("%.1f" % (100 * (1 - (b[1] - a[1]) / (b[0] - a[0]))))
