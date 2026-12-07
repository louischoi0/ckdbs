#pragma once

#include <span>
#include <vector>

#include "kds/storage/device_page_store.hpp"
#include "kds/storage/dirty_table_collector.hpp"
#include "kds/wal/checkpointer.hpp"

// Adapter: a DevicePageStore seen as the thing a checkpoint flushes
// (wal.md section 11-2). The sibling of BufferPoolCheckpointTarget, for
// the store the server actually runs on today - the buffer pool is not on
// the server's path yet, and the checkpointer must not care which it is.
//
// ---- What this target promises ------------------------------------------
//
// The gate and the dirty table are both the store's: DevicePageStore's WAL
// gates (SetWalGate(), SetCoreWalGate()) order every one of its write paths
// against the log, and DirtyPagesWithRecLsn() carries a
// real per-frame recLSN, so this adapter is a straight projection of both
// and holds no policy of its own.
//
// A page reports recLSN 0 when nothing *logged* dirtied it - an unlogged
// write, such as an advisory Waystone page's. The checkpointer reads
// that as "nothing to replay for this page" and leaves it out of the redo
// start, which is accurate for those paths and would be a lie for a logged
// one. That is why every logged mutation must call StampPageLsn(); the
// obligation is on the mutation path, and it is not checkable from here.

namespace kds::storage {

class PageStoreCheckpointTarget final : public wal::CheckpointTarget {
public:
    explicit PageStoreCheckpointTarget(DevicePageStore& store) noexcept : store_(store) {}

    std::vector<wal::CheckpointDirtyPage> DirtyTable() const override {
        std::vector<wal::CheckpointDirtyPage> table;
        const auto pages = store_.DirtyPagesWithRecLsn();
        table.reserve(pages.size());
        for (const auto& [page_id, rec_lsn] : pages) {
            table.push_back(wal::CheckpointDirtyPage{page_id, rec_lsn});
        }
        return table;
    }

    Status FlushPages(std::span<const PageId> page_ids) override {
        return store_.FlushPages(page_ids);
    }

    StatusOr<std::size_t> WritePages(std::span<const PageId> page_ids, wal::Lsn* defer) override {
        return store_.WriteBackPages(page_ids, defer);
    }
    // DZ-S2: the store's staged writeback, its writes on the data-sync thread.
    StatusOr<std::shared_ptr<StagedPages>> StageWrite(std::span<const PageId> page_ids,
                                                      wal::Lsn* defer) override {
        auto staged = store_.StageWriteBack(page_ids, defer);
        if (!staged.ok()) return staged.status();
        return std::shared_ptr<StagedPages>(std::make_shared<Staged>(store_, std::move(staged.value())));
    }
    std::uint64_t RequestSync() override { return store_.data_sync().Request(); }
    void RequestBacklogSync() override { store_.data_sync().RequestBacklog(); }
    bool SyncDone(std::uint64_t ticket) override { return store_.data_sync().Done(ticket); }
    Status SyncResult(std::uint64_t ticket) override { return store_.data_sync().Result(ticket); }

    std::vector<PageId> DirtyPages() override { return store_.DirtyPageIds(); }
    // Both tables are the store's one walk in slices (DZ-S1). The publish's
    // is filtered by recLSN (WAL-AF-001-S4), so a frame still carrying its
    // creation mark reads 0 in it (`DevicePageStore::Frame::never_landed`).
    std::unique_ptr<wal::DirtyCollection> CollectDirty(wal::DirtyCollectionFor use) override {
        return std::make_unique<Collection>(store_, chunks_per_slice_,
                                            use == wal::DirtyCollectionFor::kPublish);
    }
    // A cell's: the walk's slice in chunks, so a store of a few chunks takes
    // several slices.
    void SetChunksPerSliceForTest(std::size_t chunks) noexcept { chunks_per_slice_ = chunks; }
    StatusOr<std::uint64_t> WriteHeaderlessMaps(bool* busy) override {
        return store_.WriteHeaderlessMaps(busy);
    }
    Status WriteFreeMaps(bool* busy) override { return store_.WriteFreeMaps(busy).status(); }

private:
    class Staged final : public StagedPages {
    public:
        Staged(DevicePageStore& store, std::shared_ptr<DevicePageStore::StagedWrite> staged) noexcept
            : store_(store), staged_(std::move(staged)) {}
        bool Done() const override { return staged_->Done(); }
        StatusOr<std::size_t> Finish() override { return store_.FinishStaged(*staged_); }

    private:
        DevicePageStore& store_;
        std::shared_ptr<DevicePageStore::StagedWrite> staged_;
    };

    class Collection final : public wal::DirtyCollection {
    public:
        Collection(const DevicePageStore& store, std::size_t chunks, bool for_publish) noexcept
            : collector_(store, chunks, for_publish) {}
        bool Advance() override { return collector_.Advance(); }
        std::vector<wal::CheckpointDirtyPage>& Table() override { return collector_.table(); }

    private:
        DirtyTableCollector collector_;
    };

    DevicePageStore& store_;
    std::size_t chunks_per_slice_ = DirtyTableCollector::kChunksPerSlice;
};

}  // namespace kds::storage
