find_package(GTest REQUIRED)
find_package(Threads REQUIRED)

add_executable(kds_tests
    alloc_counter.cpp
    am_s2_pin_protocol_test.cpp
    waker_table_test.cpp
    sim_waker_table_test.cpp
    two_core_rig_test.cpp
    ec_turn_spike_test.cpp
    statement_cost_rig_test.cpp
    txn_stats_rig_test.cpp
    index_usage_rig_test.cpp
    peer_writeback_gate_rig_test.cpp
    lock_wake_rig_test.cpp
    fk_cross_core_rig_test.cpp
    shipped_read_own_write_test.cpp
    id_allocation_across_cores_test.cpp
    connection_handoff_test.cpp
    load_placer_test.cpp
    access_stats_across_cores_test.cpp
    waystone_across_cores_test.cpp
    cabin_serve_across_cores_test.cpp
    read_borrow_rig_test.cpp
    purge_trigger_rig_test.cpp
    current_core_test.cpp
    alloc_race_test.cpp
    free_map_race_test.cpp
    frame_table_race_test.cpp
    striped_latch_test.cpp
    status_test.cpp
    cycle_guard_test.cpp
    leaf_cursor_test.cpp
    crc32c_test.cpp
    siphash_test.cpp
    page_header_test.cpp
    anchor_page_test.cpp
    file_page_device_test.cpp
    memory_page_device_test.cpp
    keystone_test.cpp
    keystone_width_test.cpp
    keystone_wide_id_test.cpp
    keystone_id_test.cpp
    keystone_budget_test.cpp
    heap_page_test.cpp
    wal_writer_test.cpp
    undo_page_test.cpp
    undo_log_test.cpp
    visibility_test.cpp
    trx_id_test.cpp
    instance_visibility_test.cpp
    lock_table_test.cpp
    lock_wake_first_test.cpp
    step_vm_mvcc_test.cpp
    txn_manager_test.cpp
    txn_session_test.cpp
    read_only_txn_test.cpp
    no_write_commit_test.cpp
    heap_chain_test.cpp
    heap_hidden_key_test.cpp
    primary_key_test.cpp
    bounded_key_test.cpp
    btree_primary_key_test.cpp
    heap_rowid_test.cpp
    heap_rowid_consumers_test.cpp
    volume_census_test.cpp
    btree_test.cpp
    btree_lookup_statement_test.cpp
    catalog_read_failure_test.cpp
    fk_parent_hold_test.cpp
    btree_race_test.cpp
    index_key_test.cpp
    embedded_key_test.cpp
    index_tree_test.cpp
    index_race_test.cpp
    index_ddl_test.cpp
    assertion_ddl_test.cpp
    assertion_catalog_test.cpp
    transition_catalog_test.cpp
    transition_test.cpp
    cabin_expr_test.cpp
    transition_crash_test.cpp
    assertion_crash_test.cpp
    assertion_violation_test.cpp
    assertion_wal_test.cpp
    assertion_build_test.cpp
    assertion_enforce_test.cpp
    assertion_race_test.cpp
    catalog_name_race_test.cpp
    catalog_namespace_cache_test.cpp
    catalog_name_rig_test.cpp
    inflight_publication_rig_test.cpp
    dt9_across_cores_rig_test.cpp
    row_wait_wake_rig_test.cpp
    row_wait_ceiling_rig_test.cpp
    bj_single_write_rig_test.cpp
    strict_marker_snapshot_rig_test.cpp
    contention_counters_test.cpp
    durable_kick_rig_test.cpp
    strict_park_rig_test.cpp
    lock_release_before_sync_rig_test.cpp
    trx_id_ceiling_crash_rig_test.cpp
    structural_rerun_rig_test.cpp
    btree_ac_root_growth_rerun_rig_test.cpp
    walk_slice_rig_test.cpp
    index_build_slice_rig_test.cpp
    index_online_build_rig_test.cpp
    ce_streaming_reply_test.cpp
    issue_under_the_leaf_rig_test.cpp
    lock_family_test.cpp
    locking_read_rig_test.cpp
    write_skew_census_test.cpp
    locking_read_test.cpp
    advisory_lock_test.cpp
    advisory_lock_rig_test.cpp
    insert_log_crash_rig_test.cpp
    ddl_fence_rig_test.cpp
    assertion_publish_rig_test.cpp
    index_maintain_test.cpp
    index_unique_test.cpp
    index_unique_rig_test.cpp
    el_token_recipe_rig_test.cpp
    index_reclaim_test.cpp
    index_reclaim_job_test.cpp
    index_reindex_test.cpp
    index_purge_premise_test.cpp
    index_purge_driver_test.cpp
    index_purge_test.cpp
    index_compile_test.cpp
    join_planner_test.cpp
    captured_plans_test.cpp
    plan_catalog_test.cpp
    admin_plans_test.cpp
    plan_capability_test.cpp
    plan_clause_test.cpp
    plan_stats_test.cpp
    managed_statistics_test.cpp
    column_estimate_test.cpp
    column_statistics_test.cpp
    index_contract_test.cpp
    superblock_test.cpp
    core_runtime_test.cpp
    expeditor_test.cpp
    coro_test.cpp
    row_codec_test.cpp
    added_types_test.cpp
    vector_distance_test.cpp
    types_predicate_test.cpp
    types_e2e_test.cpp
    types_contract_test.cpp
    extension_contract_test.cpp
    row_layout_test.cpp
    alter_column_test.cpp
    convert_column_crash_test.cpp
    convert_column_rig_test.cpp
    column_name_case_test.cpp
    insert_column_list_test.cpp
    column_slot_test.cpp
    tagged_cell_test.cpp
    analyze_test.cpp
    varheap_test.cpp
    varheap_lifetime_test.cpp
    fixed_length_tuple_test.cpp
    catalog_row_test.cpp
    waystone_page_test.cpp
    waystone_dir_test.cpp
    range_scan_test.cpp
    access_stats_test.cpp
    statistics_persistence_test.cpp
    lock_wait_log_test.cpp
    relation_stats_test.cpp
    statement_stats_test.cpp
    shape_identity_test.cpp
    refusal_stats_test.cpp
    txn_stats_test.cpp
    index_stats_test.cpp
    space_stats_test.cpp
    decay_test.cpp
    counter_table_test.cpp
    statistics_no_wait_contract_test.cpp
    statistics_scope_test.cpp
    optimizer_signals_test.cpp
    cabin_optimizer_test.cpp
    cabin_optimizer_replay_test.cpp
    cabin_optimizer_exec_test.cpp
    trail_store_test.cpp
    trail_recorder_test.cpp
    waystone_replay_test.cpp
    waystone_opt_in_test.cpp
    extension_test.cpp
    template_test.cpp
    template_crash_test.cpp
    template_carriage_rig_test.cpp
    call_commit_yield_rig_test.cpp
    function_conjunct_test.cpp
    where_bool_test.cpp
    where_constant_null_test.cpp
    where_constant_null_write_test.cpp
    where_empty_test.cpp
    where_common_test.cpp
    index_union_test.cpp
    where_negation_test.cpp
    where_value_list_test.cpp
    key_set_test.cpp
    keyed_write_test.cpp
    where_bool_subquery_test.cpp
    query_layer_test.cpp
    dml_forms_test.cpp
    waystone_contract_test.cpp
    cabin_contract_test.cpp
    cabin_miss_build_test.cpp
    foreign_key_test.cpp
    cabin_store_test.cpp
    scheduler_test.cpp
    log_test.cpp
    crash_point_test.cpp
    config_file_test.cpp
    superblock_checkpoint_anchor_test.cpp
    in_memory_page_store_test.cpp
    free_map_test.cpp
    device_page_store_test.cpp
    eviction_test.cpp
    fetch_image_test.cpp
    bound_cabin_test.cpp
    catalog_cache_test.cpp
    catalog_test.cpp
    insert_wal_test.cpp
    bootstrap_test.cpp
    page_latch_test.cpp
    command_dispatcher_test.cpp
    supplied_key_test.cpp
    sorted_leaf_named_keys_test.cpp
    key_rebind_test.cpp
    tombstone_retire_test.cpp
    owed_values_test.cpp
    varheap_reuse_test.cpp
    key_rebind_consumers_test.cpp
    key_update_test.cpp
    fu_premise_cells_test.cpp
    fu_admitted_answers_test.cpp
    cabin_older_snapshot_test.cpp
    purge_key_crash_test.cpp
    key_rebind_crash_test.cpp
    long_value_test.cpp
    varheap_carry_crash_test.cpp
    packed_row_crash_test.cpp
    sorted_leaf_crash_test.cpp
    sorted_leaf_rig_test.cpp
    tcp_server_test.cpp
    lexer_test.cpp
    fingerprint_test.cpp
    parser_test.cpp
    parser_set_expression_test.cpp
    set_expr_conditional_test.cpp
    set_expr_eval_test.cpp
    set_expr_functions_test.cpp
    set_expr_subquery_test.cpp
    set_expr_two_core_rig_test.cpp
    claim_first_rerun_rig_test.cpp
    set_expr_typing_test.cpp
    parser_golden_test.cpp
    kept_parse_test.cpp
    parser_join_test.cpp
    parser_projection_test.cpp
    parser_aggregate_test.cpp
    parser_pagination_test.cpp
    pagination_exec_test.cpp
    order_by_exec_test.cpp
    ordered_walk_test.cpp
    parser_alter_test.cpp
    alter_table_test.cpp
    bulk_insert_test.cpp
    drop_table_test.cpp
    view_test.cpp
    drop_table_reclaim_test.cpp
    catalog_page_ceiling_test.cpp
    backup_restore_test.cpp
    backup_archive_test.cpp
    in_run_reclaim_test.cpp
    page_free_test.cpp
    kwp_load_server_test.cpp
    aggregate_contract_test.cpp
    aggregate_test.cpp
    bad_alloc_death_test.cpp
    type_literals_test.cpp
    parser_subquery_test.cpp
    parser_fuzz_test.cpp
    step_compile_test.cpp
    inner_build_test.cpp
    inner_build_exec_test.cpp
    inner_build_contract_test.cpp
    step_correlation_test.cpp
    exec_chain_test.cpp
    scan_row_walk_test.cpp
    scan_kernel_test.cpp
    emptied_leaf_walk_test.cpp
    emptied_leaf_unlink_test.cpp
    exec_subquery_test.cpp
    tuple_key_map_test.cpp
    outer_leaf_release_test.cpp
    exec_budget_test.cpp
    subsystem_logging_test.cpp
    kwp_frame_test.cpp
    kwp_handshake_test.cpp
    kwp_error_test.cpp
    kwp_session_test.cpp
    show_sugar_contract_test.cpp
    kwp_conformance_test.cpp
    kwp_endpoint_test.cpp
    connection_limits_test.cpp
    wire_row_codec_test.cpp
    wal_record_test.cpp
    wal_packed_row_test.cpp
    wal_update_row_test.cpp
    wal_payload_test.cpp
    wal_stream_test.cpp
    wal_seal_age_test.cpp
    wal_record_tag_test.cpp
    wal_log_scanner_test.cpp
    wal_analysis_test.cpp
    wal_redo_test.cpp
    wal_high_water_test.cpp
    wal_recovery_test.cpp
    mount_recovery_test.cpp
    stop_signal_test.cpp
    assertion_recover_test.cpp
    recovery_undo_test.cpp
    wal_manager_test.cpp
    strict_commit_wait_test.cpp
    bytes_fold_equivalence_test.cpp
    wal_checkpointer_test.cpp
    checkpoint_census_test.cpp
    wait_event_test.cpp
    wait_event_doc_test.cpp
    ash_ring_test.cpp
    ash_sampler_test.cpp
    ash_gate_test.cpp
    ash_panel_queries_test.cpp
    wait_state_test.cpp
    run_queue_parts_test.cpp
    checkpoint_task_test.cpp
    checkpoint_log_park_test.cpp
    checkpoint_roll_park_test.cpp
    writeback_rec_lsn_test.cpp
    dirty_table_chunked_walk_test.cpp
    dirty_table_collector_test.cpp
    checkpoint_offreactor_write_test.cpp
    checkpoint_data_sync_test.cpp
    checkpoint_publish_crash_test.cpp
    map_write_order_test.cpp
    memory_log_device_test.cpp
    file_log_device_test.cpp
    wal_segment_adopt_test.cpp
    wal_body_pool_test.cpp
    wal_append_off_latch_test.cpp
    wal_roll_instruments_test.cpp
    commit_wait_spans_test.cpp
    sim_rng_test.cpp
    sim_loop_test.cpp
    standby_replay_test.cpp
    standby_follow_test.cpp
    sim_mc_test.cpp
    bounded_pool_test.cpp
    de_page_read_test.cpp
    read_ahead_test.cpp
    de_page_read_rig_test.cpp
    search_set_aside_rig_test.cpp
    io_ring_disk_queue_test.cpp
    warm_test.cpp
    warm_rig_test.cpp
    dx_pool_rerun_rig_test.cpp
    dt_write_yield_test.cpp
    half_done_mutation_test.cpp
    wal_golden_log_test.cpp
    wal_shared_stream_test.cpp
    wal_recycle_premise_test.cpp
    inspect_test.cpp
    server_flags_test.cpp
)
target_link_libraries(kds_tests PRIVATE kds kds_sim kds_inspect GTest::gtest GTest::gtest_main Threads::Threads)

# TOOL-AA-001-S1: inspect_test.cpp runs the tool for its exit statuses.
# AUDIT_001 05-4, 05-5: server_flags_test.cpp runs the server's command line.
add_dependencies(kds_tests kds-inspect kds_server)
target_compile_definitions(kds_tests PRIVATE KDS_INSPECT_BIN="$<TARGET_FILE:kds-inspect>"
                                             KDS_SERVER_BIN="$<TARGET_FILE:kds_server>")

# A linked extension module's own cells (FP-S6, FP-R8): every
# `contrib/<id>/tests/*.cpp` of a module in KDS_EXTENSIONS joins kds_tests.
foreach(ext_id IN LISTS KDS_EXTENSIONS)
    file(GLOB ext_cells CONFIGURE_DEPENDS ${CMAKE_SOURCE_DIR}/contrib/${ext_id}/tests/*.cpp)
    target_sources(kds_tests PRIVATE ${ext_cells})
endforeach()

# The TLS and SCRAM contract suites exist exactly when their code does
# (both ride KDS_WITH_TLS's OpenSSL; the TLS test also uses the OpenSSL
# API directly to generate its throwaway certificate).
if(KDS_WITH_TLS)
    target_sources(kds_tests PRIVATE tls_channel_test.cpp scram_test.cpp)
endif()

# The V01 golden corpus is data, not source: the test reads it at run time
# so a corpus edit does not force a rebuild. The path is baked in rather
# than resolved relative to the working directory, because ctest and a
# directly-invoked binary do not agree on what that is.
target_compile_definitions(kds_tests
    PRIVATE KDS_PARSER_CORPUS="${CMAKE_CURRENT_SOURCE_DIR}/testdata/parser_corpus.txt")

# P16's golden byte sessions, the same data-not-source arrangement and for
# a sharper reason: the file *is* the wire's compatibility surface, so a
# change to it must be a deliberate edit in a change that moves the wire,
# never a rebuild artefact.
target_compile_definitions(kds_tests
    PRIVATE KDS_KWP_GOLDEN="${CMAKE_CURRENT_SOURCE_DIR}/testdata/kwp_golden.txt")

# PHY07's golden action traces, the same data-not-source arrangement for
# the same reasons - and stability of this file across runs and platforms
# is itself the acceptance (fixed-point determinism, PO10).
target_compile_definitions(kds_tests
    PRIVATE KDS_CABIN_TRACES="${CMAKE_CURRENT_SOURCE_DIR}/testdata/cabin_optimizer_traces.txt")

# V13's hygiene check greps the parser sources for productions that exist
# only to accept another dialect's spelling (spec I13). It reads them at
# run time, so it needs the repo root rather than the build tree.
target_compile_definitions(kds_tests PRIVATE KDS_SOURCE_DIR="${CMAKE_SOURCE_DIR}"
                                            KDS_BINARY_DIR="${CMAKE_BINARY_DIR}")

include(GoogleTest)

gtest_discover_tests(kds_tests)

# BS's cells (instructions/v3.4.0/workorder-bs-test-hardening.md §6.1) carry
# the ctest label `bs-nightly`: scripts/test.sh excludes it, so the push hook
# never runs one, and scripts/bs/nightly.sh runs them. A binary of their own,
# so a BS cell's operator new replacement or fork never reaches kds_tests.
add_executable(kds_bs_tests
    alloc_counter.cpp
    bs/alloc_sweep_test.cpp
    bs/history_test.cpp
)
target_include_directories(kds_bs_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(kds_bs_tests PRIVATE kds kds_sim GTest::gtest GTest::gtest_main
                                           Threads::Threads)
gtest_discover_tests(kds_bs_tests PROPERTIES LABELS bs-nightly)
