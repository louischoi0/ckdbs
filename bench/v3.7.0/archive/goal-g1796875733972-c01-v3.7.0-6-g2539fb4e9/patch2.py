import sys
def sub(path, old, new):
    s=open(path).read()
    if s.count(old)!=1: sys.exit(f"BAD in {path}: {old[:60]!r} x{s.count(old)}")
    open(path,'w').write(s.replace(old,new))
H='include/kds/wal/file_log_device.hpp'
sub(H,'''    struct DirectWriteCounts {
        std::uint64_t direct = 0;
        std::uint64_t direct_bytes = 0;
        std::uint64_t fallback = 0;
    };
    DirectWriteCounts direct_write_counts() const noexcept {''','''    DirectWriteCounts direct_write_counts() const noexcept override {''')
L='include/kds/wal/log_device.hpp'
sub(L,'''// What `AdoptPrepared` answers.''','''// A device's direct log writes (`FileLogDevice::SetDirectWrite`): syncs'
// device writes sent `O_DIRECT | O_DSYNC`, their bytes, and those sent by
// `pwrite` + `fdatasync` because the filesystem refused the direct form.
struct DirectWriteCounts {
    std::uint64_t direct = 0;
    std::uint64_t direct_bytes = 0;
    std::uint64_t fallback = 0;
};

// What `AdoptPrepared` answers.''')
s=open(L).read()
i=s.index('BodyPoolCounts body_pool() const noexcept')
j=s.index('\n',s.index(';',i) if s.find('{',i)==-1 or s.find(';',i)<s.find('{',i) else s.index('}',i))
s=s[:j+1]+'    // All 0 on a device with no direct write.\n    virtual DirectWriteCounts direct_write_counts() const noexcept { return {}; }\n'+s[j+1:]
open(L,'w').write(s)
D='src/server/command_dispatcher.cpp'
sub(D,'''               << " wal_pool_held=" << pool.held;
        }''','''               << " wal_pool_held=" << pool.held;
            const wal::DirectWriteCounts direct = wal_->stream()->device()->direct_write_counts();
            os << " wal_direct_writes=" << direct.direct
               << " wal_direct_write_bytes=" << direct.direct_bytes
               << " wal_direct_fallbacks=" << direct.fallback;
        }''')
print('ok')
