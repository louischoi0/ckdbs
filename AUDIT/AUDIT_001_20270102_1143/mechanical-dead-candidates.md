# Mechanical dead-code candidates

Method: kds_server linked at 08b0c1efe with -O0 -ffunction-sections, --whole-archive libkds.a, --gc-sections --print-gc-sections; the list is every non-COMDAT kds function the linker dropped (no reference path from main). Then every identifier declared in src/include/contrib and appearing there once. Candidates only: a function inlined nowhere at -O0 is truly unreferenced; the once-only list includes libc names and sys.meta field fragments.

## Dropped by the linker

```
kds::base::
kds::base::ArmedCrashPoint
kds::base::CrashPointHit
kds::base::ParseCrashPointArm
kds::btree::GetLeafDivisionCut
kds::catalog::Catalog::RecountOptedPatterns
kds::catalog::SysObjectRegistry::GetByOid
kds::exec::
kds::exec::Aggregator::Merge
kds::exec::Aggregator::MergeGroup
kds::exec::AssertionEnforcer::SnapshotAssertions
kds::exec::BoundCabin::VerifyAgainstEntries
kds::exec::LivePageSpans
kds::exec::PageSpanGuardTripped
kds::exec::ResetPageSpanGuard
kds::exec::ScopedStatementClockForTest::ScopedStatementClockForTest
kds::exec::ScopedStatementClockForTest::Set
kds::exec::ScopedTestFunction::ScopedTestFunction
kds::exec::SetOlderVersionSeamForTest
kds::exec::VectorKernels
kds::ext::
kds::ext::ScopedLinkedOverrideForTest::Declare
kds::ext::ScopedLinkedOverrideForTest::Hide
kds::ext::ScopedLinkedOverrideForTest::ScopedLinkedOverrideForTest
kds::heap::ChainLength
kds::heap::ChainTail
kds::index::IndexLeafCount
kds::parser::FingerprintAccumulator::Reset
kds::parser::StatementTypeName
kds::sched::
kds::sched::CoroFrameCache::Allocate
kds::sched::CoroFrameCache::Free
kds::sched::CoroFrameCache::ReleaseIdleOnThisThread
kds::sched::CoroFramesAreCached
kds::sched::NoteSuspension
kds::sched::ResetSuspendAudit
kds::sched::ResetWaitContext
kds::sched::SetWaitClock
kds::sched::SimWakerTable::Advance
kds::sched::SimWakerTable::DelayFor
kds::sched::SimWakerTable::in_flight
kds::sched::SimWakerTable::Kick
kds::sched::SimWakerTable::log
kds::sched::SimWakerTable::SimWakerTable
kds::sched::SimWakerTable::tick
kds::sched::suspend_audit
kds::sched::SuspendAuditReason
kds::sched::SuspendAuditTripped
kds::sched::WaitContext
kds::server::BackupControl::active
kds::server::CommandDispatcher::Dispatch
kds::server::CoreRuntime::Turn
kds::server::scram::
kds::server::scram::Client::First
kds::server::scram::Client::OnServerFinal
kds::server::scram::Client::OnServerFirst
kds::server::TlsChannel::handshake_done
kds::server::TlsChannel::peer_closed
kds::server::TlsContext::NewClient
kds::server::WalArchiver::Kick
kds::server::WireResultSink::Reset
kds::stats::CabinStore::observed_value_count
kds::stats::CabinStore::Unobserve
kds::stats::ColumnStatistics::Results
kds::stats::GrowPatternDirectory
kds::stats::LeafStats::ResetForTest
kds::stats::PlanStats::Current
kds::stats::PlanStats::PublishForTest
kds::stats::PlanStatsSnapshot::Managed
kds::stats::RefusalStats::ResetForTest
kds::stats::RelationStats::ResetForTest
kds::stats::StatementStats::ResetForTest
kds::stats::TxnStats::ResetForTest
kds::storage::
kds::storage::BufferPool::AllocNew
kds::storage::BufferPool::AwaitWalDurability
kds::storage::BufferPool::BufferPool
kds::storage::BufferPool::CreateAtUnpinned
kds::storage::BufferPool::CreateNewUnpinned
kds::storage::BufferPool::DirtyTable
kds::storage::BufferPool::Flush
kds::storage::BufferPool::FlushAll
kds::storage::BufferPool::FlushPage
kds::storage::BufferPool::FlushPages
kds::storage::BufferPool::FlushSlots
kds::storage::BufferPool::GetUnpinned
kds::storage::BufferPool::Lookup
kds::storage::BufferPool::LookupOrLoad
kds::storage::BufferPool::PrepareForWriteOut
kds::storage::BufferPool::RegisterFrame
kds::storage::BufferPool::SetLogger
kds::storage::BufferPool::stats
kds::storage::BufferPool::TakeFreeFrameSlot
kds::storage::BumpPageEpoch
kds::storage::Crc32cExtendHardware
kds::storage::Crc32cHardwareAvailable
kds::storage::DevicePageStore::EvictColdFrames
kds::storage::DevicePageStore::IsPinnedClass
kds::storage::DevicePageStore::LatchFrameForTest
kds::storage::DevicePageStore::latch_word_for_test
kds::storage::DevicePageStore::pages_freed
kds::storage::DevicePageStore::pages_reused
kds::storage::DevicePageStore::pinned_frames
kds::storage::DevicePageStore::UnlatchFrameForTest
kds::storage::DirtyTableCollector::ForEntriesForTest
kds::storage::Frame::MarkDirty
kds::storage::InMemoryPageStore::CreateAtUnpinned
kds::storage::InMemoryPageStore::CreateNewUnpinned
kds::storage::InMemoryPageStore::GetUnpinned
kds::storage::InMemoryPageStore::InMemoryPageStore
kds::storage::InMemoryPageStore::RaiseAllocationFloor
kds::storage::MemoryPageDevice::ClearInjections
kds::storage::MemoryPageDevice::Crash
kds::storage::MemoryPageDevice::CrashPersisting
kds::storage::MemoryPageDevice::Create
kds::storage::MemoryPageDevice::CurrentPage
kds::storage::MemoryPageDevice::EnsureCapacity
kds::storage::MemoryPageDevice::FailNextGrow
kds::storage::MemoryPageDevice::FailNextRead
kds::storage::MemoryPageDevice::FailNextSync
kds::storage::MemoryPageDevice::FailNextWrite
kds::storage::MemoryPageDevice::LosePowerAtWrite
kds::storage::MemoryPageDevice::MemoryPageDevice
kds::storage::MemoryPageDevice::power_lost
kds::storage::MemoryPageDevice::ReadPage
kds::storage::MemoryPageDevice::ReadPageNoWait
kds::storage::MemoryPageDevice::ReadPageRun
kds::storage::MemoryPageDevice::RoundUpToExtent
kds::storage::MemoryPageDevice::SetNoWait
kds::storage::MemoryPageDevice::started_reads
kds::storage::MemoryPageDevice::StartRead
kds::storage::MemoryPageDevice::Sync
kds::storage::MemoryPageDevice::TearNextWrite
kds::storage::MemoryPageDevice::waited_reads
kds::storage::MemoryPageDevice::WarmPage
kds::storage::MemoryPageDevice::would_wait_answers
kds::storage::MemoryPageDevice::WritePage
kds::storage::MemoryPageDevice::WritePageRun
kds::storage::RingDiskQueue::in_flight
kds::txn::InstanceVisibility::InFlightCount
kds::txn::LockTable::EntryCount
kds::txn::LockTable::LatchOf
kds::txn::LockTable::WaitEdgeCount
kds::txn::LockTable::WaiterCount
kds::txn::TransactionManager::ActiveCount
kds::txn::TransactionManager::ReadHorizon
kds::varheap::ChainLength
kds::varheap::PageLiveSlots
kds::wal::EncodeAssertCommit
kds::wal::EncodeBtreeSplit
kds::wal::EncodeFullPageImage
kds::wal::FileLogDevice::max_pooled_bodies
kds::wal::MemoryLogDevice::AdoptPrepared
kds::wal::MemoryLogDevice::BeginRun
kds::wal::MemoryLogDevice::body_pool
kds::wal::MemoryLogDevice::ClearInjections
kds::wal::MemoryLogDevice::Crash
kds::wal::MemoryLogDevice::Create
kds::wal::MemoryLogDevice::CreateSegment
kds::wal::MemoryLogDevice::CutNextNamingSync
kds::wal::MemoryLogDevice::DetachBelow
kds::wal::MemoryLogDevice::DropUnnamed
kds::wal::MemoryLogDevice::FailNextSync
kds::wal::MemoryLogDevice::FailNextWrite
kds::wal::MemoryLogDevice::LosePower
kds::wal::MemoryLogDevice::named_end
kds::wal::MemoryLogDevice::PrepareSegment
kds::wal::MemoryLogDevice::ReadAt
kds::wal::MemoryLogDevice::ReclaimDetached
kds::wal::MemoryLogDevice::ResetPool
kds::wal::MemoryLogDevice::SetPrepareAhead
kds::wal::MemoryLogDevice::Sync
kds::wal::MemoryLogDevice::TakeBody
kds::wal::MemoryLogDevice::TearNextWrite
kds::wal::MemoryLogDevice::UnsyncedBytes
kds::wal::MemoryLogDevice::WriteAt
kds::wal::ResetAppendThreadAuditForTest
kds::wal::ResetStampAuditForTest
kds::wal::WalManager::Flush
kds::wal::WalStream::Seal
kds::wal::WalWriter::last_failure
kds::wal::WalWriter::StepManual
kds::wire::DecodeError
kds::wire::DecodeRowDescription
kds::wire::DecodeServerHello
kds::wire::DecodeText
kds::wire::EncodeBindParams
kds::wire::EncodeCancelRequest
kds::wire::EncodeClientHello
kds::wire::EncodeLoadBegin
kds::_ZSt12construct_atIN3kds3ext12_GLOBAL__N_18OverrideEJS3_EQaant20is_unbounded_array_vIT_ErqXgsnwcvPvLi0E_S4_pispcl7declvalIT0_EEEEEPS4_S7_DpOS6_
```

## Identifiers that appear once in production code, header files only (tests=N: files naming it)

```
base/contention.hpp parks_of tests=1
base/contention.hpp wait_ns_of tests=1
base/contention.hpp waits_of tests=1
base/cpu_pause.hpp __builtin_ia32_pause tests=0
base/function_ref.hpp addressof tests=0
base/kernel_random.hpp getrandom tests=0
base/log.hpp lines_written tests=1
base/log.hpp set_min_level tests=1
base/siphash.hpp SipHash24 tests=2
catalog/catalog.hpp cache_retired_generations tests=2
catalog/catalog.hpp cache_stats tests=3
catalog/catalog.hpp sys_objects tests=1
catalog/catalog_cache.hpp name_entries tests=1
catalog/catalog_cache.hpp name_to_oid tests=0
catalog/catalog_cache.hpp table_access tests=0
catalog/catalog_cache.hpp table_access_entries tests=1
catalog/catalog_cache.hpp table_list tests=0
catalog/catalog_cache.hpp types_loaded tests=1
catalog/rows.hpp kCabinStatusDemoted tests=0
catalog/rows.hpp kCabinStatusUnset tests=1
catalog/well_known.hpp kCatalogPagePatternDefs tests=0
catalog/well_known.hpp literally tests=0
exec/cabin_optimizer_exec.hpp SetStagedSeamForTest tests=1
exec/heap_store.hpp SetDeadRun tests=3
exec/index_key.hpp __builtin_bswap64 tests=0
exec/index_key.hpp kIndexKeyNull tests=0
sched/ash_sampler.hpp set_capture_arg_hash tests=1
sched/ash_sampler.hpp set_enabled tests=2
sched/ash_sampler.hpp set_interval_ns tests=2
sched/checkpoint_census.hpp kMapWrite tests=1
sched/clock.hpp StepEveryRead tests=2
sched/coro.hpp Resume tests=0
sched/coro.hpp WaitFor tests=10
sched/coro.hpp __STDCPP_DEFAULT_NEW_ALIGNMENT__ tests=0
sched/coro.hpp final_suspend tests=0
sched/coro.hpp from_promise tests=0
sched/coro.hpp get_return_object tests=0
sched/coro.hpp initial_suspend tests=0
sched/coro.hpp return_value tests=0
sched/coro.hpp unhandled_exception tests=0
sched/disk_queue.hpp hints_in_flight tests=2
sched/disk_queue.hpp set_hint_budget tests=1
sched/scheduler.hpp armed_timers tests=1
sched/sim_waker_table.hpp forwarded tests=2
sched/wait_state.hpp bit_width tests=0
sched/waker.hpp wake_failures tests=1
sched/waker_table.hpp kicks_skipped tests=5
server/command_dispatcher.hpp SetAfterAssertionPublishRunForTest tests=2
server/command_dispatcher.hpp SetAfterBeginForTest tests=1
server/command_dispatcher.hpp SetAfterPlacementForTest tests=5
server/command_dispatcher.hpp SetAfterRowIdFixedForTest tests=1
server/command_dispatcher.hpp SetAfterRowIdIssuedForTest tests=2
server/command_dispatcher.hpp SetAfterUpdateRowAppliedForTest tests=2
server/command_dispatcher.hpp SetAfterViewForTest tests=3
server/command_dispatcher.hpp SetAfterWriteScopeForTest tests=1
server/command_dispatcher.hpp SetBeforeDropColumnWriteForTest tests=2
server/command_dispatcher.hpp SetBeforeDropExclusiveForTest tests=1
server/command_dispatcher.hpp SetBeforeInsertLogForTest tests=1
server/command_dispatcher.hpp SetEpochSeamForTest tests=4
server/command_dispatcher.hpp SetRetireOnInsert tests=5
server/command_dispatcher.hpp SetRetireSeamForTest tests=1
server/command_dispatcher.hpp SetSelectRowEmittedForTest tests=3
server/command_dispatcher.hpp SetStaleMemoFastPathForTest tests=2
server/command_dispatcher.hpp borrow_cap_stops tests=2
server/command_dispatcher.hpp counts_key_updates tests=1
server/command_dispatcher.hpp kept_chains_served tests=3
server/command_dispatcher.hpp kept_writes_served tests=1
server/command_dispatcher.hpp last_heap_release tests=5
server/command_dispatcher.hpp read_borrows tests=1
server/command_dispatcher.hpp set_cabin_optimizer_view tests=2
server/command_dispatcher.hpp set_template_parses_kept tests=1
server/command_dispatcher.hpp template_parses_served tests=2
server/command_dispatcher.hpp warm_rate tests=3
server/command_dispatcher.hpp write_walk_pauses tests=4
server/expeditor.hpp SetReclaimCutForTest tests=3
server/expeditor.hpp reclaim_counters tests=8
server/expeditor.hpp statement_epochs tests=1
server/expeditor.hpp trx_id_lead tests=1
server/gather_look.hpp kReasons tests=0
server/kwp_session.hpp portal_count tests=1
server/kwp_session.hpp statement_count tests=1
server/page_reclaim.hpp jobs tests=2
server/session.hpp txn_durability tests=2
server/superblock.hpp restore_owed tests=2
server/tcp_server.hpp reply_writes tests=1
server/tcp_server.hpp set_auth_gate_factory tests=1
server/tcp_server.hpp set_channel_factory tests=1
server/tcp_server.hpp set_identity_source tests=0
server/tcp_server.hpp set_protocol tests=3
server/tcp_server.hpp set_server_info tests=0
stats/ash_record.hpp kAshCrossCore tests=0
stats/cabin_optimizer.hpp snapshot_version tests=1
stats/counter_table.hpp bit_ceil tests=0
stats/optimizer_signals.hpp tracked_signals tests=1
stats/optimizer_signals.hpp wait_samples_q8 tests=2
stats/plan_stats.hpp InstallLatchForTest tests=2
stats/plan_stats.hpp ManagedLatchForTest tests=2
stats/plan_stats.hpp PublishLatchForTest tests=2
stats/wait_event.hpp FindWaitEvent tests=1
storage/crc32c.hpp kCrc32cCheckValue tests=1
storage/device_page_store.hpp HoldMapFlushBarrierForTest tests=1
storage/device_page_store.hpp MapLatchForTest tests=1
storage/device_page_store.hpp PinnedGet tests=1
storage/device_page_store.hpp PinnedGetForRead tests=1
storage/device_page_store.hpp SetAfterDirtyTableChunkForTest tests=4
storage/device_page_store.hpp SetAfterFaultPublishedForTest tests=1
storage/device_page_store.hpp SetAfterMapCopyForTest tests=1
storage/device_page_store.hpp SetAfterWritebackCopyForTest tests=5
storage/device_page_store.hpp StructureLatchForTest tests=1
storage/device_page_store.hpp frame_capacity tests=1
storage/device_page_store.hpp frame_slots tests=5
storage/device_page_store.hpp latch_armed tests=8
storage/device_page_store.hpp pin_allowance tests=2
storage/device_page_store.hpp pin_high_water tests=3
storage/heap/heap_chain.hpp kMaxChainPages tests=0
storage/heap/rowid.hpp calloc tests=0
storage/in_memory_page_store.hpp page_count tests=9
storage/index/index_page.hpp MaxLeafEntries tests=1
storage/insert_placement.hpp ForceGrownOverForTest tests=1
storage/memory_page_device.hpp ResetStats tests=5
storage/memory_page_device.hpp durable_page_capacity tests=1
storage/page_latch.hpp HasSharedHolders tests=1
storage/page_latch.hpp IsHeldExclusiveBy tests=1
storage/page_mgr/page_mgr.hpp SetWalDurability tests=4
storage/page_mgr/page_mgr.hpp is_dirty tests=2
storage/page_mgr/page_mgr.hpp pin_count tests=1
storage/page_mgr/page_mgr.hpp wal_durability tests=0
storage/page_store_checkpoint_target.hpp SetChunksPerSliceForTest tests=1
storage/ring_disk_queue.hpp submit_failures tests=0
storage/varheap.hpp linked_page tests=0
storage/varheap.hpp value_page tests=0
storage/varheap_reuse.hpp SetCandidateSeamForTest tests=1
txn/holder_progress.hpp Registered tests=3
txn/instance_visibility.hpp WindowLatchForTest tests=3
txn/lock_table.hpp PartitionLatchForTest tests=1
txn/lock_table.hpp SetVerifyHookForTest tests=1
txn/lock_table.hpp WaitForLatchForTest tests=1
txn/lock_table.hpp partition_count tests=2
txn/lock_table.hpp wake_registry tests=1
txn/manager.hpp SetBeforeAbortRecordSeamForTest tests=1
txn/manager.hpp SetBeforeUndoAppendForTest tests=2
txn/manager.hpp SetMintSeamForTest tests=1
txn/manager.hpp tracked_transactions tests=1
txn/recovery_undo.hpp already_done tests=1
txn/trx_id.hpp has_block_ahead tests=1
txn/trx_id.hpp has_block_pending tests=1
txn/undo_log.hpp kMaxUndoChainLength tests=0
wal/checkpointer.hpp in_progress tests=5
wal/checkpointer.hpp run_in_flight tests=7
wal/checkpointer.hpp task_report tests=3
wal/commit_span_log.hpp ATOMIC_FLAG_INIT tests=0
wal/commit_span_log.hpp SetClockForTest tests=1
wal/file_log_device.hpp HoldPrepareForTest tests=2
wal/file_log_device.hpp PreparedSegmentForTest tests=4
wal/file_log_device.hpp SetDirSyncSeamForTest tests=2
wal/file_log_device.hpp SetExtentSeamForTest tests=1
wal/file_log_device.hpp SetNameSeamForTest tests=2
wal/file_log_device.hpp SetReadSeamForTest tests=1
wal/file_log_device.hpp SetSyncSeamForTest tests=3
wal/memory_log_device.hpp kKeepEverything tests=2
wal/payload.hpp IsPackedRowRecord tests=4
wal/stream.hpp SetRollingForTest tests=1
wal/writer.hpp sync_gap_ns tests=0
wire/error_registry.hpp detail_code tests=6
wire/kwp.hpp kCompression tests=1
wire/kwp.hpp kNotice tests=0
wire/kwp_types.hpp kAuthMtls tests=1
wire/row_codec.hpp size_bytes tests=0
```
