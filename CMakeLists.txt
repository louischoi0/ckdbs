cmake_minimum_required(VERSION 3.20)
project(ckdbs LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Debug)
endif()

add_compile_options(-Wall -Wextra)

# BS-S1's sanitizer configurations (instructions/v3.4.0/workorder-bs-test-hardening.md):
# `address` is ASan + UBSan, `thread` is TSan, each in a build directory of
# its own and built with clang (BS-Q2 (a)) by scripts/bs/. Empty, the
# default, is the build the push hook runs, which never sets it (§6.1).
set(KDS_SANITIZE "" CACHE STRING "Sanitizers: address (ASan + UBSan), thread (TSan), or empty")
if(KDS_SANITIZE STREQUAL "address")
    # A UBSan report fails its cell rather than scrolling past it.
    add_compile_options(-fsanitize=address,undefined -fno-sanitize-recover=undefined
                        -fno-omit-frame-pointer)
    add_link_options(-fsanitize=address,undefined)
elseif(KDS_SANITIZE STREQUAL "thread")
    add_compile_options(-fsanitize=thread)
    add_link_options(-fsanitize=thread)
elseif(NOT KDS_SANITIZE STREQUAL "")
    message(FATAL_ERROR "KDS_SANITIZE='${KDS_SANITIZE}': expected address, thread or empty")
endif()

# GD-S3's coroutine frame cache (include/kds/sched/coro.hpp): a Release
# build with no sanitizer recycles a `sched::Coro` frame's block on its
# thread. Off by default everywhere else, so that a Debug or sanitizer build
# sees every frame as an allocation of its own (GD-R5); coro.cpp refuses the
# option under a sanitizer. The default is read when a tree is first
# configured.
if(CMAKE_BUILD_TYPE STREQUAL "Release" AND KDS_SANITIZE STREQUAL "")
    set(KDS_CORO_FRAME_CACHE_DEFAULT ON)
else()
    set(KDS_CORO_FRAME_CACHE_DEFAULT OFF)
endif()
option(KDS_CORO_FRAME_CACHE "Recycle coroutine frames per thread" ${KDS_CORO_FRAME_CACHE_DEFAULT})
if(KDS_CORO_FRAME_CACHE AND NOT KDS_SANITIZE STREQUAL "")
    message(FATAL_ERROR "KDS_CORO_FRAME_CACHE cannot be built with KDS_SANITIZE='${KDS_SANITIZE}'")
endif()

# BS-S2's coverage configuration: clang's source-based coverage, read by
# llvm-cov (BS-Q2 (a)); scripts/bs/coverage.sh builds and reports it.
option(KDS_COVERAGE "Instrument for llvm-cov source-based coverage (clang only)" OFF)
if(KDS_COVERAGE)
    add_compile_options(-fprofile-instr-generate -fcoverage-mapping)
    add_link_options(-fprofile-instr-generate)
endif()

# BS-S5's fuzz targets (fuzz/): libFuzzer, clang only, the engine built with
# its coverage hooks so the fuzzer sees inside it; scripts/bs/fuzz.sh builds
# and runs them.
option(KDS_FUZZ "Build the libFuzzer targets under fuzz/ (clang only)" OFF)
if(KDS_FUZZ)
    add_compile_options(-fsanitize=fuzzer-no-link)
endif()

add_library(kds
    src/base/log.cpp
    src/base/fail_stop.cpp
    src/base/crash_point.cpp
    src/storage/crc32c.cpp
    src/storage/page_header.cpp
    src/storage/anchor_page.cpp
    src/storage/page_device.cpp
    src/storage/page_write_fence.cpp
    src/storage/file_page_device.cpp
    src/storage/memory_page_device.cpp
    src/storage/keystone.cpp
    src/storage/tagged_cell.cpp
    src/storage/varheap.cpp
    src/storage/varheap_reuse.cpp
    src/storage/heap/heap_page.cpp
    src/storage/heap/heap_chain.cpp
    src/storage/btree/btree_page.cpp
    src/storage/btree/btree.cpp
    src/storage/index/index_page.cpp
    src/storage/index/index_tree.cpp
    src/storage/free_map.cpp
    src/txn/undo_page.cpp
    src/txn/row_compensation.cpp
    src/txn/varheap_release.cpp
    src/txn/owed_values.cpp
    src/txn/undo_log.cpp
    src/txn/recovery_undo.cpp
    src/txn/visibility.cpp
    src/txn/trx_id.cpp
    src/txn/instance_visibility.cpp
    src/txn/lock_table.cpp
    src/txn/manager.cpp
    src/storage/in_memory_page_store.cpp
    src/storage/cabin_bound_page.cpp
    src/storage/data_syncer.cpp
    src/storage/thread_disk_queue.cpp
    src/storage/ring_disk_queue.cpp
    src/storage/device_page_store.cpp
    src/storage/dirty_table_collector.cpp
    src/storage/page_mgr/page_mgr.cpp
    src/server/superblock.cpp
    src/server/superblock_checkpoint_anchor.cpp
    src/server/page_reclaim.cpp
    src/server/volume_census.cpp
    src/server/restore.cpp
    src/server/client_security.cpp
    src/server/standby.cpp
    src/server/standby_endpoint.cpp
    src/server/standby_replay.cpp
    src/server/backup.cpp
    src/server/backup_chain.cpp
    src/server/backup_manifest.cpp
    src/server/wal_archive.cpp
    src/server/core_runtime.cpp
    src/server/mount_recovery.cpp
    src/server/stop_signal.cpp
    src/exec/assertion_recover.cpp
    src/catalog/oid.cpp
    src/catalog/rows.cpp
    src/catalog/keystone_budget.cpp
    src/catalog/schema.cpp
    src/catalog/foreign_key.cpp
    src/catalog/row_layout.cpp
    src/catalog/sys_object_registry.cpp
    src/stats/waystone_page.cpp
    src/stats/waystone_dir.cpp
    src/stats/trail_store.cpp
    src/stats/plan_stats.cpp
    src/stats/managed_statistics.cpp
    src/stats/column_statistics.cpp
    src/stats/checkpoint_log.cpp
    src/stats/lock_wait_log.cpp
    src/stats/relation_stats.cpp
    src/stats/statement_stats.cpp
    src/stats/refusal_stats.cpp
    src/stats/txn_stats.cpp
    src/stats/leaf_stats.cpp
    src/stats/trail_recorder.cpp
    src/stats/access_stats.cpp
    src/stats/cabin_store.cpp
    src/stats/optimizer_signals.cpp
    src/stats/cabin_optimizer.cpp
    src/catalog/catalog_cache.cpp
    src/catalog/catalog.cpp
    src/bootstrap/bootstrap.cpp
    src/server/command_dispatcher.cpp
    src/server/sys_views.cpp
    src/server/expeditor.cpp
    src/server/gather_look.cpp
    src/server/config_file.cpp
    src/server/tcp_server.cpp
    src/server/connection_handoff.cpp
    src/server/load_placer.cpp
    src/server/priority.cpp
    src/server/kwp_load_server.cpp
    src/server/kwp_session.cpp
    src/parser/lexer.cpp
    src/parser/fingerprint.cpp
    src/parser/ast.cpp
    src/parser/parser.cpp
    src/parser/plan_clause.cpp
    src/parser/kept_parse.cpp
    src/wire/frame_codec.cpp
    src/wire/kwp_types.cpp
    src/wire/handshake.cpp
    src/wire/error_registry.cpp
    src/wire/row_codec.cpp
    src/wal/record.cpp
    src/wal/byte_code.cpp
    src/wal/payload.cpp
    src/wal/stream.cpp
    src/wal/commit_span_log.cpp
    src/wal/log_scanner.cpp
    src/wal/analysis.cpp
    src/wal/redo.cpp
    src/wal/high_water.cpp
    src/wal/recovery.cpp
    src/wal/manager.cpp
    src/wal/checkpointer.cpp
    src/wal/stamp_audit.cpp
    src/wal/log_device.cpp
    src/wal/memory_log_device.cpp
    src/wal/file_log_device.cpp
    src/wal/writer.cpp
    src/exec/row_codec.cpp
    src/exec/catalog_spills.cpp
    src/exec/purge_key.cpp
    src/exec/tombstone_retire.cpp
    src/exec/clean_dropped.cpp
    src/exec/convert_column.cpp
    src/exec/varheap_sweep.cpp
    src/exec/index_key.cpp
    src/exec/embedded_key.cpp
    src/exec/fk_check.cpp
    src/exec/plan_printer.cpp
    src/exec/functions.cpp
    src/exec/vector_distance.cpp
    src/exec/step_compiler.cpp
    src/exec/kept_chain.cpp
    src/exec/kept_write.cpp
    src/exec/join_order.cpp
    src/exec/column_estimate.cpp
    src/exec/column_gather.cpp
    src/exec/statistics_document.cpp
    src/exec/plan_memo.cpp
    src/exec/admin_plans.cpp
    src/exec/plan_advice.cpp
    src/exec/captured_plans.cpp
    src/exec/view_absorb.cpp
    src/exec/plan_catalog.cpp
    src/exec/extension_catalog.cpp
    src/exec/template_catalog.cpp
    src/ext/registry.cpp
    src/exec/plan_ddl.cpp
    src/exec/advisory_lock.cpp
    src/exec/warm_keys.cpp
    src/exec/plan_rule.cpp
    src/exec/set_expr.cpp
    src/exec/query_layer.cpp
    src/exec/aggregate.cpp
    src/exec/sort.cpp
    src/exec/type_literals.cpp
    src/exec/chain_frame.cpp
    src/exec/step_vm.cpp
    src/exec/budget.cpp
    src/exec/trail_replay.cpp
    src/exec/tuple_verify.cpp
    src/exec/wal_row_log.cpp
    src/exec/cabin_ddl.cpp
    src/exec/cabin_expr.cpp
    src/exec/index_ddl.cpp
    src/exec/assertion_build.cpp
    src/exec/assertion_catalog.cpp
    src/exec/declaration_relation.cpp
    src/exec/transition_catalog.cpp
    src/exec/transition.cpp
    src/exec/assertion_check.cpp
    src/exec/assertion_replay.cpp
    src/exec/assertion_violation.cpp
    src/exec/bound_cabin.cpp
    src/exec/cabin_optimizer_exec.cpp
    src/exec/cabin_optimizer_view.cpp
    src/exec/index_maintain.cpp
    src/exec/heap_store.cpp
    src/exec/heap_release.cpp
    src/exec/index_purge.cpp
    src/exec/index_purge_driver.cpp
    src/sched/clock.cpp
    src/sched/scheduler.cpp
    src/sched/coro.cpp
    src/sched/wait_state.cpp
    src/sched/ash_sampler.cpp
    src/sched/waker.cpp
    src/sched/sim_waker_table.cpp
    src/sched/epoll_io_backend.cpp
)
target_include_directories(kds PUBLIC include)

# The extension modules this build links (FP-S2, FP-Q2 (a), FP-R10): each id
# is `contrib/<id>/extension.cpp`, compiled into `kds`, and a generated
# source lists every module's registration for `ext::LinkedModules()`. The set
# is a build fact, as KDS_WITH_TLS is; nothing adds native code to a running
# server.
set(KDS_EXTENSIONS "bucket" CACHE STRING "Extension modules to link (contrib/<id>/extension.cpp)")
set(KDS_EXT_DECLARATIONS "")
set(KDS_EXT_ENTRIES "")
foreach(ext_id IN LISTS KDS_EXTENSIONS)
    if(NOT ext_id MATCHES "^[A-Za-z_][A-Za-z0-9_]*$")
        message(FATAL_ERROR "KDS_EXTENSIONS id '${ext_id}' is not an identifier (it names the module's registration function)")
    endif()
    if(NOT EXISTS ${CMAKE_SOURCE_DIR}/contrib/${ext_id}/extension.cpp)
        message(FATAL_ERROR "KDS_EXTENSIONS names '${ext_id}', but contrib/${ext_id}/extension.cpp does not exist")
    endif()
    target_sources(kds PRIVATE contrib/${ext_id}/extension.cpp)
    string(APPEND KDS_EXT_DECLARATIONS "::kds::ext::Extension KdsExtension_${ext_id}();\n")
    string(APPEND KDS_EXT_ENTRIES "        &KdsExtension_${ext_id},\n")
endforeach()
configure_file(${CMAKE_SOURCE_DIR}/cmake/ext_modules.cpp.in
               ${CMAKE_BINARY_DIR}/generated/ext_modules.cpp @ONLY)
target_sources(kds PRIVATE ${CMAKE_BINARY_DIR}/generated/ext_modules.cpp)

# `kds/base/version.hpp`: the build's `git describe --tags`, which a backup
# manifest records (BR-R7). Regenerated at every build, rewritten only when it
# changes.
set(KDS_VERSION_HEADER ${CMAKE_BINARY_DIR}/generated/kds/base/version.hpp)
add_custom_target(kds_version ALL
    COMMAND ${CMAKE_COMMAND} -DSRC=${CMAKE_SOURCE_DIR} -DOUT=${KDS_VERSION_HEADER}
            -P ${CMAKE_SOURCE_DIR}/cmake/version.cmake
    BYPRODUCTS ${KDS_VERSION_HEADER})
add_dependencies(kds kds_version)
target_include_directories(kds PUBLIC ${CMAKE_BINARY_DIR}/generated)

# The TLS wire channel (docs/spec/protocol.md §1, direct TLS decided
# 2026-08-13). OpenSSL is the engine's first external dependency, so it
# stays behind an option: OFF builds every subsystem except
# src/server/tls_channel.cpp, and a config with `tls = on` is then
# refused at startup naming this flag. ON (the default) requires the
# OpenSSL headers and fails the *configure* loudly rather than the first
# TLS connection quietly.
option(KDS_WITH_TLS "Build the TLS wire channel (requires OpenSSL >= 3)" ON)
if(KDS_WITH_TLS)
    find_package(OpenSSL 3.0 REQUIRED)
    # scram.cpp and auth.cpp ride the same dependency: SCRAM's PBKDF2 and
    # HMAC come from the OpenSSL this option already requires.
    target_sources(kds PRIVATE src/server/tls_channel.cpp src/server/scram.cpp
                               src/server/auth.cpp)
    target_link_libraries(kds PUBLIC OpenSSL::SSL OpenSSL::Crypto)
    target_compile_definitions(kds PUBLIC KDS_WITH_TLS=1)
else()
    message(STATUS
        "KDS_WITH_TLS=OFF: the TLS channel and its tests are excluded; `tls = on` will be refused at startup")
endif()

# DO-Q1 (a) (`instructions/v3.5.0/workorder-do-frame-table-long-holds.md`):
# a bench build that counts and times every hold of every `Latch`
# (`base/latch.hpp`), printed in `sys.meta`'s contention section. Off by
# default: two clock reads a hold are a cost on the path being measured.
option(KDS_LATCH_HOLD_CENSUS "Count and time every latch hold (a bench build)" OFF)
if(KDS_LATCH_HOLD_CENSUS)
    target_compile_definitions(kds PUBLIC KDS_LATCH_HOLD_CENSUS=1)
endif()

if(KDS_CORO_FRAME_CACHE)
    target_compile_definitions(kds PRIVATE KDS_CORO_FRAME_CACHE=1)
endif()

# WAL-AB-001-S3: the mount opens the log's device to pool retired segments'
# files as later segments' bodies, at two cores and above
# (`include/kds/wal/log_device.hpp`, P1 to P8; `docs/spec/wal.md` §4.1). Off
# by default until its measurement closes (WAL-AB-001-Q8). The option gates
# the mount's argument alone: the pool's code is in every build, and every
# build's open removes the pool files a build with it on left.
option(KDS_WAL_SEGMENT_POOL "Recycle retired WAL segment files as segment bodies above one core" ON)
if(KDS_WAL_SEGMENT_POOL)
    target_compile_definitions(kds PUBLIC KDS_WAL_SEGMENT_POOL=1)
endif()

# `[quiet-wrong]` A distance is the same bits on every CPU (TYPE-AC-001, M5), so
# the compiler fuses no multiply with an add in it, whatever target it is given.
set_source_files_properties(src/exec/vector_distance.cpp PROPERTIES
    COMPILE_OPTIONS "-ffp-contract=off")

add_executable(kds_server src/server/main.cpp)
target_link_libraries(kds_server PRIVATE kds)

# TOOL-AA-001 (instructions/v3.6.0/workorder-tool-aa-001-inspect-tools.md):
# the platform layer's fact readers, a library of their own with no engine
# dependency, and `kds-inspect`, the read-only tool that prints them. The
# server does not link the library (the order's R7); the tool reads a
# kds.conf through the server's own parser, compiled into it alone.
add_library(kds_inspect
    src/platform/inspect/fact.cpp
    src/platform/inspect/fixture_source.cpp
    src/platform/inspect/host_source.cpp
    src/platform/inspect/readers.cpp
    src/platform/inspect/record.cpp
)
target_include_directories(kds_inspect PUBLIC include)

add_executable(kds-inspect tools/kds-inspect/main.cpp src/server/config_file.cpp)
target_link_libraries(kds-inspect PRIVATE kds_inspect)

# The v2 microbenchmarks (kds_bench, kds_keystone_alloc_bench, kds_txn_bench,
# kds_crosscore_bench, kds_session_step_state_bench) left the tree with
# bench/ on 2026-09-02, ahead of the big-bang change; `git show
# 1769487:bench/<file>` retrieves a source and bench/README.md says why.
# KDS_BUILD_BENCH returned with the first v3 microbenchmark (AN-S5): off by
# default, so the test builds pay nothing for it.
option(KDS_BUILD_BENCH "Build the ckdbs microbenchmarks" OFF)
if(KDS_BUILD_BENCH)
    add_executable(kds_read_view_bench bench/read_view_bench.cpp)
    target_link_libraries(kds_read_view_bench PRIVATE kds)
    add_executable(kds_pool_sweep_bench bench/pool_sweep_bench.cpp)
    target_link_libraries(kds_pool_sweep_bench PRIVATE kds)
    add_executable(kds_compile_split_bench bench/compile_split_bench.cpp)
    target_link_libraries(kds_compile_split_bench PRIVATE kds)
    add_executable(kds_template_premise_bench bench/template_premise_bench.cpp)
    target_link_libraries(kds_template_premise_bench PRIVATE kds)
    add_executable(kds_frame_table_hold_bench bench/frame_table_hold_bench.cpp)
    target_link_libraries(kds_frame_table_hold_bench PRIVATE kds)
    add_executable(kds_checkpoint_reactor_hold_bench bench/checkpoint_reactor_hold_bench.cpp)
    target_link_libraries(kds_checkpoint_reactor_hold_bench PRIVATE kds)
    # GD-S4: a Coro frame's price, read against a library built with
    # KDS_CORO_FRAME_CACHE and against one built without it.
    add_executable(kds_coro_frame_price_bench bench/coro_frame_price_bench.cpp)
    target_link_libraries(kds_coro_frame_price_bench PRIVATE kds)
    # BTREE-AB-001-S0: a dead leaf's fetch against its slot loop (H1).
    add_executable(kds_btree_ab_001_s0_dead_leaf_spike bench/btree_ab_001_s0_dead_leaf_spike.cpp)
    target_link_libraries(kds_btree_ab_001_s0_dead_leaf_spike PRIVATE kds)
endif()

# The simulation harness (bench/workplan-teststrategy SIM01-SIM14): the
# engine driven in-process through CommandDispatcher over crashable
# in-memory devices, every random choice derived from one --seed. A
# library so the unit tests can drive the same loop the standalone binary
# runs; the binary itself must not link gtest (the workplan's
# [OPEN: harness home] note - a framework's fixture lifecycle fights
# crash-restart iteration).
option(KDS_BUILD_SIM "Build the ckdbs simulation harness" ON)
if(KDS_BUILD_SIM)
    add_library(kds_sim
        sim/instance.cpp
        sim/integrity.cpp
        sim/faults.cpp
        sim/minimize.cpp
        sim/workload.cpp
        sim/oracle.cpp
        sim/loop.cpp
        sim/standby.cpp
        sim/view_diff.cpp
        sim/mc_instance.cpp
        sim/mc_loop.cpp
    )
    target_include_directories(kds_sim PUBLIC ${CMAKE_SOURCE_DIR})
    target_link_libraries(kds_sim PUBLIC kds)

    add_executable(ckdbs-sim sim/sim_main.cpp)
    target_link_libraries(ckdbs-sim PRIVATE kds_sim)

    # EC: the multi-core harness's corpus runner.
    add_executable(ckdbs-sim-mc sim/mc_main.cpp)
    target_link_libraries(ckdbs-sim-mc PRIVATE kds_sim)
endif()

option(KDS_BUILD_TESTS "Build ckdbs unit tests" ON)
if(KDS_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)

    # GD-S0's census (instructions/v3.6.0/workorder-gd-coroutine-frame-cost.md,
    # GD-Q1): the server with the global operator new/delete replaced by a
    # pair that counts every allocation by its call stack. Driven by
    # tools/gd_census.py; no test runs it, so no default build links it:
    # `cmake --build <tree> --target kds_alloc_census`.
    add_executable(kds_alloc_census EXCLUDE_FROM_ALL
                   src/server/main.cpp bench/gd_alloc_census.cpp)
    target_link_libraries(kds_alloc_census PRIVATE kds)
endif()

if(KDS_FUZZ)
    add_subdirectory(fuzz)
endif()
