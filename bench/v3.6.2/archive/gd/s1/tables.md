Run started 2026-12-02 18:07:07 UTC, 974.3 s; K = 1000 statements a session, warm-up 200.

## Per statement, by shape

Every site of a window, listed below or not.

| cores | rows | shape | statements | frames a statement | other allocations a statement | all a statement | frame bytes a statement | all bytes a statement | bytes a statement at listed sites | frees on another thread | of them frames | frames not freed in the window |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| 1 | - | idle 2.0 s | 0 | 0 frames in all | 2 allocations in all | 2 in all | - | - | - | 0 frees | 0 frames | 0 frames |
| 1 | 1,000 | `point` | 1,000 | 4.01 frames | 59.05 allocations | 63.07 allocations | 3,653 B | 17,818 B | 9,602 B | 0 frees | 0 frames | 0 frames |
| 1 | 1,000 | `insert1` | 1,000 | 1.05 frames | 49.59 allocations | 50.64 allocations | 1,567 B | 8,662 B | 4,350 B | 0 frees | 0 frames | 0 frames |
| 1 | 1,000 | `named` | 800 | 1.06 frames | 42.24 allocations | 43.30 allocations | 1,571 B | 9,339 B | 4,184 B | 0 frees | 0 frames | 0 frames |
| 1 | 1,000 | `ixinsert` | 1,000 | 1.08 frames | 52.72 allocations | 53.80 allocations | 1,576 B | 9,213 B | 4,439 B | 0 frees | 0 frames | 0 frames |
| 1 | 1,000 | `update1` | 1,000 | 1.14 frames | 51.80 allocations | 52.94 allocations | 1,594 B | 12,630 B | 4,810 B | 0 frees | 0 frames | 0 frames |
| 1 | 1,000 | `named_point` | 1,000 | 4.03 frames | 57.08 allocations | 61.11 allocations | 3,657 B | 17,202 B | 9,667 B | 0 frees | 0 frames | 0 frames |
| 1 | 1,000 | `join_point` | 1,000 | 4.03 frames | 120.08 allocations | 124.11 allocations | 3,657 B | 24,316 B | 16,418 B | 0 frees | 0 frames | 0 frames |
| 1 | 1,000 | `range201` | 1,000 | 8.06 frames | 274.11 allocations | 282.17 allocations | 4,986 B | 69,239 B | 56,601 B | 0 frees | 0 frames | 0 frames |
| 1 | 10,000 | `point` | 1,000 | 4.03 frames | 59.10 allocations | 63.13 allocations | 3,657 B | 17,536 B | 9,604 B | 0 frees | 0 frames | 0 frames |
| 1 | 10,000 | `insert1` | 1,000 | 1.08 frames | 49.68 allocations | 50.76 allocations | 1,577 B | 9,278 B | 4,375 B | 0 frees | 0 frames | 0 frames |
| 1 | 10,000 | `named` | 1,000 | 1.14 frames | 42.32 allocations | 43.46 allocations | 1,593 B | 13,803 B | 6,239 B | 0 frees | 0 frames | 0 frames |
| 1 | 10,000 | `ixinsert` | 1,000 | 1.10 frames | 52.81 allocations | 53.90 allocations | 1,581 B | 10,380 B | 4,458 B | 0 frees | 0 frames | 0 frames |
| 1 | 10,000 | `update1` | 1,000 | 1.15 frames | 51.86 allocations | 53.01 allocations | 1,598 B | 13,300 B | 5,017 B | 0 frees | 0 frames | 0 frames |
| 1 | 10,000 | `named_point` | 1,000 | 4.02 frames | 57.10 allocations | 61.12 allocations | 3,653 B | 14,547 B | 9,678 B | 0 frees | 0 frames | 0 frames |
| 1 | 10,000 | `join_point` | 1,000 | 4.03 frames | 120.06 allocations | 124.08 allocations | 3,657 B | 24,019 B | 16,427 B | 0 frees | 0 frames | 0 frames |
| 1 | 10,000 | `range201` | 1,000 | 8.06 frames | 274.15 allocations | 282.21 allocations | 4,986 B | 69,724 B | 56,487 B | 0 frees | 0 frames | 0 frames |
| 1 | 1,000 | `update1_group` | 1,000 | 1.02 frames | 52.07 allocations | 53.09 allocations | 1,558 B | 13,495 B | 4,743 B | 0 frees | 0 frames | 0 frames |
| 4 | - | idle 2.0 s | 0 | 0 frames in all | 10 allocations in all | 10 in all | - | - | - | 0 frees | 0 frames | 0 frames |
| 4 | 1,000 | `point` | 8,000 | 4.01 frames | 58.57 allocations | 62.58 allocations | 3,653 B | 13,160 B | 9,595 B | 2,152 frees | 0 frames | 0 frames |
| 4 | 1,000 | `insert1` | 8,000 | 1.04 frames | 48.52 allocations | 49.56 allocations | 1,566 B | 7,321 B | 4,319 B | 4,365 frees | 0 frames | 0 frames |
| 4 | 1,000 | `named` | 752 | 1.03 frames | 41.25 allocations | 42.28 allocations | 1,566 B | 9,427 B | 4,136 B | 273 frees | 0 frames | 0 frames |
| 4 | 1,000 | `ixinsert` | 8,000 | 1.08 frames | 51.68 allocations | 52.76 allocations | 1,578 B | 9,009 B | 4,615 B | 5,174 frees | 0 frames | 0 frames |
| 4 | 1,000 | `update1` | 8,000 | 1.07 frames | 50.01 allocations | 51.08 allocations | 1,576 B | 8,281 B | 4,722 B | 6,167 frees | 0 frames | 0 frames |
| 4 | 1,000 | `named_point` | 8,000 | 4.01 frames | 56.74 allocations | 60.75 allocations | 3,654 B | 12,541 B | 9,662 B | 2,521 frees | 0 frames | 0 frames |
| 4 | 1,000 | `join_point` | 8,000 | 4.02 frames | 118.47 allocations | 122.49 allocations | 3,660 B | 21,634 B | 16,387 B | 5,632 frees | 0 frames | 0 frames |
| 4 | 1,000 | `range201` | 8,000 | 8.05 frames | 273.29 allocations | 281.34 allocations | 4,992 B | 64,326 B | 53,910 B | 1,295 frees | 0 frames | 0 frames |
| 4 | 10,000 | `point` | 8,000 | 4.01 frames | 58.62 allocations | 62.63 allocations | 3,654 B | 12,480 B | 9,598 B | 2,062 frees | 0 frames | 0 frames |
| 4 | 10,000 | `insert1` | 8,000 | 1.07 frames | 48.58 allocations | 49.65 allocations | 1,576 B | 8,112 B | 4,338 B | 7,160 frees | 0 frames | 0 frames |
| 4 | 10,000 | `named` | 8,000 | 1.06 frames | 40.56 allocations | 41.62 allocations | 1,572 B | 7,630 B | 4,339 B | 7,675 frees | 0 frames | 0 frames |
| 4 | 10,000 | `ixinsert` | 8,000 | 1.07 frames | 51.56 allocations | 52.63 allocations | 1,577 B | 9,040 B | 4,705 B | 3,365 frees | 0 frames | 0 frames |
| 4 | 10,000 | `update1` | 8,000 | 1.06 frames | 50.15 allocations | 51.21 allocations | 1,573 B | 8,735 B | 4,921 B | 4,588 frees | 0 frames | 0 frames |
| 4 | 10,000 | `named_point` | 8,000 | 4.01 frames | 56.70 allocations | 60.72 allocations | 3,655 B | 12,663 B | 9,670 B | 2,184 frees | 0 frames | 0 frames |
| 4 | 10,000 | `join_point` | 8,000 | 4.02 frames | 118.53 allocations | 122.55 allocations | 3,660 B | 21,677 B | 16,401 B | 6,001 frees | 0 frames | 0 frames |
| 4 | 10,000 | `range201` | 8,000 | 8.05 frames | 273.30 allocations | 281.35 allocations | 4,992 B | 64,373 B | 53,925 B | 1,300 frees | 0 frames | 0 frames |
| 4 | 1,000 | `update1_group` | 8,000 | 1.03 frames | 50.69 allocations | 51.72 allocations | 1,563 B | 8,282 B | 4,698 B | 4,480 frees | 0 frames | 0 frames |

## cores = 1, n = 0, idle (0 statements, 0 sessions, table overflow 0)

| kind | site | size | thread name | threads | allocs | / stmt | freed same thread | freed other thread | stacks |
|---|---|---|---|---|---|---|---|---|---|
| other | `kds::stats::PlanStats::Merge (plan_stats.cpp:481) <- __libcpp_operator_new` | 126,976 B | kds_alloc_censu | 1 | 2 | 2.000 | 2 | 0 | 1 |

## cores = 1, n = 1000, point (1000 statements, 1 sessions, table overflow 0)

| kind | site | size | thread name | threads | allocs | / stmt | freed same thread | freed other thread | stacks |
|---|---|---|---|---|---|---|---|---|---|
| frame | `kds::server::CommandDispatcher::DispatchAsync` | 1,552 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| frame | `kds::exec::ExecuteChain [ramp inlined]` | 1,304 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| frame | `kds::exec::ChainRunner::RunStep [ramp inlined]` | 416 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| frame | `kds::exec::ChainRunner::Run [ramp inlined]` | 376 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::StepPredicate* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 120 B | kds_alloc_censu | 1 | 2,000 | 2.000 | 2000 | 0 | 2 |
| other | `kds::exec::ChainRunner::Run (step_vm.cpp:302) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 2,000 | 2.000 | 2000 | 0 | 2 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 10 B | kds_alloc_censu | 1 | 1,600 | 1.600 | 1600 | 0 | 1 |
| other | `kds::server::CommandDispatcher::HandleSelect (command_dispatcher.cpp:13373) <- __libcpp_operator_new` | 2,448 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileBound (step_compiler.cpp:3722) <- __libcpp_operator_new` | 704 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::Condition* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 456 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:736) <- __libcpp_operator_new` | 312 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ChainRunner::Run (step_vm.cpp:303) <- __libcpp_operator_new` | 240 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::TcpServer::SubmitStatement (tcp_server.cpp:840) <- std::__ndk1::unique_ptr std::__ndk1::make_unique[abi:ne210000]` | 160 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::DescribeFields (command_dispatcher.cpp:9595) <- __libcpp_operator_new` | 120 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2646) <- __libcpp_operator_new` | 96 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileBlock (step_compiler.cpp:3096) <- __libcpp_operator_new` | 72 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:153) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ScanKernelTerm* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::WireResultSink::EncodeProjectedRow (kwp_session.cpp:302) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnExecute (kwp_session.cpp:829) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 999 | 0 | 1 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2646) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 46 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::WireResultSink::Seal (kwp_session.cpp:359) <- __libcpp_operator_new` | 38 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::WireResultSink::EncodeProjectedRow (kwp_session.cpp:292) <- __libcpp_operator_new` | 36 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::WireResultSink::Emit (kwp_session.cpp:350) <- __libcpp_operator_new` | 36 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ChainRunner::AcceptTupleAt (step_vm.cpp:3205) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:153) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::WireResultSink::Batch* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 26 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ChainRunner::AcceptTupleAt (step_vm.cpp:3120) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2646) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 20 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::DescribeStar (command_dispatcher.cpp:9643) <- __libcpp_operator_new` | 18 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:150) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::DescribeStar (command_dispatcher.cpp:9644) <- __libcpp_operator_new` | 12 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::DescribeStar (command_dispatcher.cpp:9645) <- __libcpp_operator_new` | 12 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 10 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 9 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::Parser::CheckDistinctBindings (parser.cpp:3435) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:149) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileBlock (step_compiler.cpp:3056) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ChainFrame::Open (chain_frame.hpp:48) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:688) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::ReadBorrow::Position (read_borrow.hpp:119) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:148) <- __libcpp_operator_new` | 4 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 4 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:146) <- __libcpp_operator_new` | 2 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileBound (step_compiler.cpp:4256) <- __libcpp_operator_new` | 2 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::catalog::Schema::FindColumn (schema.cpp:52) <- __libcpp_operator_new` | 2 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::SendReady (kwp_session.cpp:441) <- __libcpp_operator_new` | 1 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:146) <- __libcpp_operator_new` | 1 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:650) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 997 | 0.997 | 996 | 0 | 1 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:719) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 997 | 0.997 | 997 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 7 B | kds_alloc_censu | 1 | 800 | 0.800 | 800 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 514 | 0.514 | 514 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 47 B | kds_alloc_censu | 1 | 438 | 0.438 | 438 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 11 B | kds_alloc_censu | 1 | 400 | 0.400 | 400 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 200 | 0.200 | 200 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 46 B | kds_alloc_censu | 1 | 45 | 0.045 | 45 | 0 | 1 |

## cores = 1, n = 1000, insert1 (1000 statements, 1 sessions, table overflow 0)

| kind | site | size | thread name | threads | allocs | / stmt | freed same thread | freed other thread | stacks |
|---|---|---|---|---|---|---|---|---|---|
| frame | `kds::server::CommandDispatcher::DispatchAsync` | 1,552 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| frame | `kds::wal::Checkpointer::WriteOffReactor [ramp inlined]` | 312 B | kds_alloc_censu | 1 | 20 | 0.020 | 20 | 0 | 2 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 1 | 2,000 | 2.000 | 2000 | 0 | 2 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 1 | 2,000 | 2.000 | 2000 | 0 | 2 |
| other | `kds::catalog::Schema::FindColumn (schema.cpp:52) <- __libcpp_operator_new` | 2 B | kds_alloc_censu | 1 | 2,000 | 2.000 | 2000 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 10 B | kds_alloc_censu | 1 | 1,600 | 1.600 | 1600 | 0 | 1 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:736) <- __libcpp_operator_new` | 312 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::NormalizeInsertRows (command_dispatcher.cpp:8072) <- __libcpp_operator_new` | 240 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::TransactionManager::Begin (manager.cpp:146) <- make_unique` | 168 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::AstValue* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 160 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::TcpServer::SubmitStatement (tcp_server.cpp:840) <- std::__ndk1::unique_ptr std::__ndk1::make_unique[abi:ne210000]` | 160 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::catalog::LogCatRow (catalog.cpp:283) <- __libcpp_operator_new` | 128 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::AstValue* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::TrailEntry* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::IndexColumnRef* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::UndoLog::LogUndoWrite (undo_log.cpp:55) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::Parser::ParseDeclaredColumnList (parser.cpp:2095) <- (shared library)` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::CommandDispatcher::InsertOneRow::$_4::operator (command_dispatcher.cpp:11281) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::Parser::ParseDeclaredColumnList (parser.cpp:2125) <- (shared library)` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnStatementComplete (kwp_session.cpp:924) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::NormalizeInsertRows (command_dispatcher.cpp:8072) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::CommandDispatcher::InsertParsed (command_dispatcher.cpp:10525) <- (shared library)` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::storage::PageRef* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 2 |
| other | `kds::txn::InstanceVisibility::PublishCommit (instance_visibility.cpp:340) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 918 | 0 | 1 |
| other | `kds::parser::IndexColumnRef* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::UndoLog::LogUndoWrite (undo_log.cpp:52) <- __libcpp_operator_new` | 28 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::NormalizeInsertRows (command_dispatcher.cpp:8072) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::Parser::ParseInsert (parser.cpp:2751) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::EncodeRow (row_codec.cpp:981) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 9 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:688) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::ReadBorrow::Position (read_borrow.hpp:119) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 4 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::SendReady (kwp_session.cpp:441) <- __libcpp_operator_new` | 1 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::CommandDispatcher::LogInsert (command_dispatcher.cpp:9322) <- __libcpp_operator_new` | 44 B | kds_alloc_censu | 1 | 994 | 0.994 | 994 | 0 | 1 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:719) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 1 | 990 | 0.990 | 990 | 0 | 1 |
| other | `kds::server::KwpSession::OnExecute (kwp_session.cpp:829) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 1 | 990 | 0.990 | 989 | 0 | 1 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:650) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 1 | 990 | 0.990 | 989 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 57 B | kds_alloc_censu | 1 | 900 | 0.900 | 900 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 7 B | kds_alloc_censu | 1 | 800 | 0.800 | 800 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 92 B | kds_alloc_censu | 1 | 544 | 0.544 | 544 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 62 B | kds_alloc_censu | 1 | 544 | 0.544 | 544 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 46 B | kds_alloc_censu | 1 | 544 | 0.544 | 544 | 0 | 1 |
| other | `kds::wal::FileLogDevice::SyncTimed (file_log_device.cpp:767) <- __libcpp_operator_new` | 16 B | kds-wal-writer | 1 | 427 | 0.427 | 427 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 11 B | kds_alloc_censu | 1 | 400 | 0.400 | 400 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 94 B | kds_alloc_censu | 1 | 396 | 0.396 | 396 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 63 B | kds_alloc_censu | 1 | 396 | 0.396 | 396 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 47 B | kds_alloc_censu | 1 | 396 | 0.396 | 396 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 200 | 0.200 | 200 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 55 B | kds_alloc_censu | 1 | 90 | 0.090 | 90 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 90 B | kds_alloc_censu | 1 | 60 | 0.060 | 60 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 61 B | kds_alloc_censu | 1 | 60 | 0.060 | 60 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 45 B | kds_alloc_censu | 1 | 60 | 0.060 | 60 | 0 | 1 |
| other | `kds::storage::DevicePageStore::StageWriteBack (device_page_store.cpp:2431) <- __libcpp_operator_new` | 120 B | kds_alloc_censu | 1 | 20 | 0.020 | 20 | 0 | 1 |
| other | `kds::storage::PageStoreCheckpointTarget::StageWrite (page_store_checkpoint_target.hpp:58) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 1 | 20 | 0.020 | 20 | 0 | 1 |

## cores = 1, n = 1000, named (800 statements, 1 sessions, table overflow 0)

| kind | site | size | thread name | threads | allocs | / stmt | freed same thread | freed other thread | stacks |
|---|---|---|---|---|---|---|---|---|---|
| frame | `kds::server::CommandDispatcher::DispatchAsync` | 1,552 B | kds_alloc_censu | 1 | 800 | 1.000 | 800 | 0 | 1 |
| frame | `kds::wal::Checkpointer::WriteOffReactor [ramp inlined]` | 312 B | kds_alloc_censu | 1 | 20 | 0.025 | 20 | 0 | 2 |
| frame | `kds::wal::Checkpointer::ParkOnLog [ramp inlined]` | 280 B | kds_alloc_censu | 1 | 19 | 0.024 | 19 | 0 | 4 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 1 | 1,600 | 2.000 | 1600 | 0 | 2 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 1 | 1,600 | 2.000 | 1600 | 0 | 2 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 10 B | kds_alloc_censu | 1 | 1,600 | 2.000 | 1600 | 0 | 1 |
| other | `kds::parser::AstValue* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 320 B | kds_alloc_censu | 1 | 800 | 1.000 | 800 | 0 | 1 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:736) <- __libcpp_operator_new` | 312 B | kds_alloc_censu | 1 | 800 | 1.000 | 800 | 0 | 1 |
| other | `kds::txn::TransactionManager::Begin (manager.cpp:146) <- make_unique` | 168 B | kds_alloc_censu | 1 | 800 | 1.000 | 800 | 0 | 1 |
| other | `kds::parser::AstValue* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 160 B | kds_alloc_censu | 1 | 800 | 1.000 | 800 | 0 | 1 |
| other | `kds::server::CommandDispatcher::InsertOneRow (command_dispatcher.cpp:11130) <- __libcpp_operator_new` | 160 B | kds_alloc_censu | 1 | 800 | 1.000 | 800 | 0 | 1 |
| other | `kds::server::TcpServer::SubmitStatement (tcp_server.cpp:840) <- std::__ndk1::unique_ptr std::__ndk1::make_unique[abi:ne210000]` | 160 B | kds_alloc_censu | 1 | 800 | 1.000 | 800 | 0 | 1 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 1 | 800 | 1.000 | 800 | 0 | 1 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 1 | 800 | 1.000 | 800 | 0 | 1 |
| other | `kds::parser::AstValue* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 1 | 800 | 1.000 | 800 | 0 | 1 |
| other | `kds::txn::TrailEntry* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 1 | 800 | 1.000 | 800 | 0 | 1 |
| other | `kds::server::CommandDispatcher::InsertOneRow::$_4::operator (command_dispatcher.cpp:11281) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 800 | 1.000 | 800 | 0 | 1 |
| other | `kds::txn::UndoLog::LogUndoWrite (undo_log.cpp:55) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 800 | 1.000 | 800 | 0 | 1 |
| other | `kds::server::KwpSession::OnExecute (kwp_session.cpp:829) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 800 | 1.000 | 799 | 0 | 1 |
| other | `kds::server::KwpSession::OnStatementComplete (kwp_session.cpp:924) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 800 | 1.000 | 800 | 0 | 1 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:650) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 800 | 1.000 | 799 | 0 | 1 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:719) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 800 | 1.000 | 800 | 0 | 1 |
| other | `kds::storage::PageRef* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 800 | 1.000 | 800 | 0 | 2 |
| other | `kds::txn::InstanceVisibility::PublishCommit (instance_visibility.cpp:340) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 800 | 1.000 | 737 | 0 | 1 |
| other | `kds::txn::UndoLog::LogUndoWrite (undo_log.cpp:52) <- __libcpp_operator_new` | 28 B | kds_alloc_censu | 1 | 800 | 1.000 | 800 | 0 | 1 |
| other | `kds::exec::EncodeRow (row_codec.cpp:981) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 800 | 1.000 | 800 | 0 | 1 |
| other | `kds::parser::Parser::ParseInsert (parser.cpp:2751) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 800 | 1.000 | 800 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 1 | 800 | 1.000 | 800 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 9 B | kds_alloc_censu | 1 | 800 | 1.000 | 800 | 0 | 1 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:688) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 800 | 1.000 | 800 | 0 | 1 |
| other | `kds::server::ReadBorrow::Position (read_borrow.hpp:119) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 800 | 1.000 | 800 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 800 | 1.000 | 800 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 7 B | kds_alloc_censu | 1 | 800 | 1.000 | 800 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 4 B | kds_alloc_censu | 1 | 800 | 1.000 | 800 | 0 | 1 |
| other | `kds::server::KwpSession::SendReady (kwp_session.cpp:441) <- __libcpp_operator_new` | 1 B | kds_alloc_censu | 1 | 800 | 1.000 | 800 | 0 | 1 |
| other | `kds::server::CommandDispatcher::LogInsert (command_dispatcher.cpp:9322) <- __libcpp_operator_new` | 44 B | kds_alloc_censu | 1 | 797 | 0.996 | 797 | 0 | 1 |
| other | `kds::server::CommandDispatcher::InsertParsed (command_dispatcher.cpp:10525) <- (shared library)` | 48 B | kds_alloc_censu | 1 | 796 | 0.995 | 796 | 0 | 1 |
| other | `kds::btree::CollectKeyed (btree.cpp:769) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 498 | 0.623 | 498 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 50 B | kds_alloc_censu | 1 | 414 | 0.517 | 414 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 92 B | kds_alloc_censu | 1 | 389 | 0.486 | 389 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 62 B | kds_alloc_censu | 1 | 389 | 0.486 | 389 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 46 B | kds_alloc_censu | 1 | 389 | 0.486 | 389 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 49 B | kds_alloc_censu | 1 | 349 | 0.436 | 349 | 0 | 1 |
| other | `kds::wal::FileLogDevice::SyncTimed (file_log_device.cpp:767) <- __libcpp_operator_new` | 16 B | kds-wal-writer | 1 | 343 | 0.429 | 343 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 90 B | kds_alloc_censu | 1 | 261 | 0.326 | 261 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 61 B | kds_alloc_censu | 1 | 261 | 0.326 | 261 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 45 B | kds_alloc_censu | 1 | 261 | 0.326 | 261 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 94 B | kds_alloc_censu | 1 | 88 | 0.110 | 88 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 63 B | kds_alloc_censu | 1 | 88 | 0.110 | 88 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 47 B | kds_alloc_censu | 1 | 88 | 0.110 | 88 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 88 B | kds_alloc_censu | 1 | 57 | 0.071 | 57 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 60 B | kds_alloc_censu | 1 | 57 | 0.071 | 57 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 44 B | kds_alloc_censu | 1 | 57 | 0.071 | 57 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 33 | 0.041 | 33 | 0 | 1 |
| other | `kds::storage::DevicePageStore::StageWriteBack (device_page_store.cpp:2431) <- __libcpp_operator_new` | 120 B | kds_alloc_censu | 1 | 20 | 0.025 | 20 | 0 | 1 |
| other | `kds::storage::PageStoreCheckpointTarget::StageWrite (page_store_checkpoint_target.hpp:58) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 1 | 20 | 0.025 | 20 | 0 | 1 |

## cores = 1, n = 1000, ixinsert (1000 statements, 1 sessions, table overflow 0)

| kind | site | size | thread name | threads | allocs | / stmt | freed same thread | freed other thread | stacks |
|---|---|---|---|---|---|---|---|---|---|
| frame | `kds::server::CommandDispatcher::DispatchAsync` | 1,552 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| frame | `kds::wal::Checkpointer::WriteOffReactor [ramp inlined]` | 312 B | kds_alloc_censu | 1 | 35 | 0.035 | 35 | 0 | 2 |
| frame | `kds::wal::Checkpointer::ParkOnLog [ramp inlined]` | 280 B | kds_alloc_censu | 1 | 34 | 0.034 | 34 | 0 | 4 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 1 | 2,000 | 2.000 | 2000 | 0 | 2 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 1 | 2,000 | 2.000 | 2000 | 0 | 2 |
| other | `kds::storage::PageRef* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 2,000 | 2.000 | 2000 | 0 | 4 |
| other | `kds::catalog::Schema::FindColumn (schema.cpp:52) <- __libcpp_operator_new` | 2 B | kds_alloc_censu | 1 | 2,000 | 2.000 | 2000 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 10 B | kds_alloc_censu | 1 | 1,600 | 1.600 | 1600 | 0 | 1 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:736) <- __libcpp_operator_new` | 312 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::NormalizeInsertRows (command_dispatcher.cpp:8072) <- __libcpp_operator_new` | 240 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::TransactionManager::Begin (manager.cpp:146) <- make_unique` | 168 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::AstValue* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 160 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::TcpServer::SubmitStatement (tcp_server.cpp:840) <- std::__ndk1::unique_ptr std::__ndk1::make_unique[abi:ne210000]` | 160 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::catalog::LogCatRow (catalog.cpp:283) <- __libcpp_operator_new` | 128 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::AstValue* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::TrailEntry* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::IndexColumnRef* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 57 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:719) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnExecute (kwp_session.cpp:829) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 999 | 0 | 1 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:650) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 999 | 0 | 1 |
| other | `kds::txn::UndoLog::LogUndoWrite (undo_log.cpp:55) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::Parser::ParseDeclaredColumnList (parser.cpp:2095) <- (shared library)` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::CommandDispatcher::InsertOneRow::$_4::operator (command_dispatcher.cpp:11281) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::Parser::ParseDeclaredColumnList (parser.cpp:2125) <- (shared library)` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnStatementComplete (kwp_session.cpp:924) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::NormalizeInsertRows (command_dispatcher.cpp:8072) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::CommandDispatcher::InsertParsed (command_dispatcher.cpp:10525) <- (shared library)` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::InstanceVisibility::PublishCommit (instance_visibility.cpp:340) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 939 | 0 | 1 |
| other | `kds::parser::IndexColumnRef* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::UndoLog::LogUndoWrite (undo_log.cpp:52) <- __libcpp_operator_new` | 28 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::NormalizeInsertRows (command_dispatcher.cpp:8072) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::Parser::ParseInsert (parser.cpp:2751) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::EncodeRow (row_codec.cpp:981) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::AppendIndexEntry (index_maintain.cpp:255) <- __libcpp_operator_new` | 17 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 9 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:688) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::ReadBorrow::Position (read_borrow.hpp:119) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 4 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::SendReady (kwp_session.cpp:441) <- __libcpp_operator_new` | 1 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::CommandDispatcher::LogIndexWrite (command_dispatcher.cpp:9178) <- __libcpp_operator_new` | 21 B | kds_alloc_censu | 1 | 996 | 0.996 | 996 | 0 | 1 |
| other | `kds::server::CommandDispatcher::LogInsert (command_dispatcher.cpp:9322) <- __libcpp_operator_new` | 44 B | kds_alloc_censu | 1 | 994 | 0.994 | 994 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 7 B | kds_alloc_censu | 1 | 800 | 0.800 | 800 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 92 B | kds_alloc_censu | 1 | 544 | 0.544 | 544 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 62 B | kds_alloc_censu | 1 | 544 | 0.544 | 544 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 46 B | kds_alloc_censu | 1 | 544 | 0.544 | 544 | 0 | 1 |
| other | `kds::wal::FileLogDevice::SyncTimed (file_log_device.cpp:767) <- __libcpp_operator_new` | 16 B | kds-wal-writer | 1 | 456 | 0.456 | 455 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 11 B | kds_alloc_censu | 1 | 400 | 0.400 | 400 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 94 B | kds_alloc_censu | 1 | 396 | 0.396 | 396 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 63 B | kds_alloc_censu | 1 | 396 | 0.396 | 396 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 47 B | kds_alloc_censu | 1 | 396 | 0.396 | 396 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 200 | 0.200 | 200 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 90 B | kds_alloc_censu | 1 | 60 | 0.060 | 60 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 61 B | kds_alloc_censu | 1 | 60 | 0.060 | 60 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 45 B | kds_alloc_censu | 1 | 60 | 0.060 | 60 | 0 | 1 |
| other | `kds::storage::DevicePageStore::StageWriteBack (device_page_store.cpp:2431) <- __libcpp_operator_new` | 120 B | kds_alloc_censu | 1 | 35 | 0.035 | 35 | 0 | 1 |
| other | `kds::storage::PageStoreCheckpointTarget::StageWrite (page_store_checkpoint_target.hpp:58) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 1 | 35 | 0.035 | 35 | 0 | 1 |

## cores = 1, n = 1000, update1 (1000 statements, 1 sessions, table overflow 0)

| kind | site | size | thread name | threads | allocs | / stmt | freed same thread | freed other thread | stacks |
|---|---|---|---|---|---|---|---|---|---|
| frame | `kds::server::CommandDispatcher::DispatchAsync` | 1,552 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| frame | `kds::wal::Checkpointer::WriteOffReactor [ramp inlined]` | 312 B | kds_alloc_censu | 1 | 60 | 0.060 | 60 | 0 | 2 |
| frame | `kds::wal::Checkpointer::ParkOnLog [ramp inlined]` | 280 B | kds_alloc_censu | 1 | 58 | 0.058 | 58 | 0 | 4 |
| other | `kds::catalog::Schema::FindColumn (schema.cpp:52) <- __libcpp_operator_new` | 2 B | kds_alloc_censu | 1 | 4,000 | 4.000 | 4000 | 0 | 4 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 1 | 2,000 | 2.000 | 2000 | 0 | 2 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 1 | 2,000 | 2.000 | 2000 | 0 | 2 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 10 B | kds_alloc_censu | 1 | 1,600 | 1.600 | 1600 | 0 | 1 |
| other | `kds::parser::Condition* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 456 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:736) <- __libcpp_operator_new` | 312 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::CommandDispatcher::WriteWalk::WriteWalk (command_dispatcher.cpp:15895) <- __libcpp_operator_new` | 240 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::CommandDispatcher::UpdateParsed (command_dispatcher.cpp:16813) <- __libcpp_operator_new` | 240 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::TransactionManager::Begin (manager.cpp:146) <- make_unique` | 168 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::TcpServer::SubmitStatement (tcp_server.cpp:840) <- std::__ndk1::unique_ptr std::__ndk1::make_unique[abi:ne210000]` | 160 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::Assignment* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 128 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::StepPredicate* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 120 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileAssignments (step_compiler.cpp:2700) <- __libcpp_operator_new` | 104 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::CommandDispatcher::UpdateParsed (command_dispatcher.cpp:16776) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::UndoLog::LogUndoWrite (undo_log.cpp:55) <- __libcpp_operator_new` | 72 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::OneRelationScope (step_compiler.cpp:2796) <- __libcpp_operator_new` | 72 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::TrailEntry* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::UndoLog::LogUndoWrite (undo_log.cpp:52) <- __libcpp_operator_new` | 52 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::CommandDispatcher::UpdateParsed::$_6::operator (command_dispatcher.cpp:17149) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::CommandDispatcher::UpdateParsed::$_6::operator (command_dispatcher.cpp:17282) <- __libcpp_operator_new` | 44 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::InstanceVisibility::PublishCommit (instance_visibility.cpp:340) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 896 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 29 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 26 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::EncodeAssigned (row_codec.cpp:1032) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::CommandDispatcher::WriteWalk::Judge (command_dispatcher.cpp:15958) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::TransactionManager::NoteOverwrite (manager.cpp:241) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::CommandDispatcher::UpdateParsed (command_dispatcher.cpp:16777) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 13 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 9 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::ReadBorrow::Position (read_borrow.hpp:119) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:688) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileAssignments (step_compiler.cpp:2717) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ChainFrame::Open (chain_frame.hpp:48) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::CommandDispatcher::WriteWalk::WriteWalk (command_dispatcher.cpp:15894) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 4 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::SendReady (kwp_session.cpp:441) <- __libcpp_operator_new` | 1 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:719) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 1 | 911 | 0.911 | 911 | 0 | 1 |
| other | `kds::server::KwpSession::OnExecute (kwp_session.cpp:829) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 1 | 911 | 0.911 | 910 | 0 | 1 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:650) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 1 | 911 | 0.911 | 910 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 7 B | kds_alloc_censu | 1 | 800 | 0.800 | 800 | 0 | 1 |
| other | `kds::wal::FileLogDevice::SyncTimed (file_log_device.cpp:767) <- __libcpp_operator_new` | 16 B | kds-wal-writer | 1 | 515 | 0.515 | 515 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 55 B | kds_alloc_censu | 1 | 457 | 0.457 | 457 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 54 B | kds_alloc_censu | 1 | 454 | 0.454 | 454 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 11 B | kds_alloc_censu | 1 | 400 | 0.400 | 400 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 200 | 0.200 | 200 | 0 | 1 |
| other | `kds::server::KwpSession::OnExecute (kwp_session.cpp:829) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 89 | 0.089 | 89 | 0 | 1 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:650) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 89 | 0.089 | 89 | 0 | 1 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:719) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 89 | 0.089 | 89 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 53 B | kds_alloc_censu | 1 | 75 | 0.075 | 75 | 0 | 1 |
| other | `kds::storage::DevicePageStore::StageWriteBack (device_page_store.cpp:2431) <- __libcpp_operator_new` | 120 B | kds_alloc_censu | 1 | 60 | 0.060 | 60 | 0 | 1 |
| other | `kds::storage::PageStoreCheckpointTarget::StageWrite (page_store_checkpoint_target.hpp:58) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 1 | 60 | 0.060 | 60 | 0 | 1 |
| other | `kds::storage::DevicePageStore::WriteBack (device_page_store.cpp:2359) <- __libcpp_operator_new` | 128 B | kds_alloc_censu | 1 | 23 | 0.023 | 23 | 0 | 1 |

## cores = 1, n = 1000, named_point (1000 statements, 1 sessions, table overflow 0)

| kind | site | size | thread name | threads | allocs | / stmt | freed same thread | freed other thread | stacks |
|---|---|---|---|---|---|---|---|---|---|
| frame | `kds::server::CommandDispatcher::DispatchAsync` | 1,552 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| frame | `kds::exec::ExecuteChain [ramp inlined]` | 1,304 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| frame | `kds::exec::ChainRunner::RunStep [ramp inlined]` | 416 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| frame | `kds::exec::ChainRunner::Run [ramp inlined]` | 376 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ChainRunner::Run (step_vm.cpp:302) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 2,000 | 2.000 | 2000 | 0 | 2 |
| other | `kds::server::CommandDispatcher::HandleSelect (command_dispatcher.cpp:13373) <- __libcpp_operator_new` | 2,448 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::StepChain::StepChain (step_chain.hpp:1080) <- __libcpp_operator_new` | 704 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::SelectStmt::SelectStmt (ast.hpp:782) <- __libcpp_operator_new` | 456 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:736) <- __libcpp_operator_new` | 312 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ChainRunner::Run (step_vm.cpp:303) <- __libcpp_operator_new` | 240 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::Bind (kept_parse.cpp:256) <- __libcpp_operator_new` | 176 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::TcpServer::SubmitStatement (tcp_server.cpp:840) <- std::__ndk1::unique_ptr std::__ndk1::make_unique[abi:ne210000]` | 160 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::Step::Step (step_chain.hpp:677) <- __libcpp_operator_new` | 120 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::DescribeFields (command_dispatcher.cpp:9595) <- __libcpp_operator_new` | 120 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:714) <- __libcpp_operator_new` | 88 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::StepChain::StepChain (step_chain.hpp:1080) <- __libcpp_operator_new` | 72 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:153) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ScanKernelTerm* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:714) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::WireResultSink::EncodeProjectedRow (kwp_session.cpp:302) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 46 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::WireResultSink::Seal (kwp_session.cpp:359) <- __libcpp_operator_new` | 38 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::WireResultSink::EncodeProjectedRow (kwp_session.cpp:292) <- __libcpp_operator_new` | 36 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::WireResultSink::Emit (kwp_session.cpp:350) <- __libcpp_operator_new` | 36 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:714) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ChainRunner::AcceptTupleAt (step_vm.cpp:3205) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:153) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::WireResultSink::Batch* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::DecodeBindParams (row_codec.cpp:486) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 26 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ChainRunner::AcceptTupleAt (step_vm.cpp:3120) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::Bind (kept_parse.cpp:275) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::Bind (kept_parse.cpp:258) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 20 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::DescribeStar (command_dispatcher.cpp:9643) <- __libcpp_operator_new` | 18 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:150) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::DescribeStar (command_dispatcher.cpp:9644) <- __libcpp_operator_new` | 12 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::DescribeStar (command_dispatcher.cpp:9645) <- __libcpp_operator_new` | 12 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 10 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 9 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::KeptParse::Fill (kept_parse.cpp:242) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::ReadBorrow::Position (read_borrow.hpp:119) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:149) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ChainFrame::Open (chain_frame.hpp:48) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:148) <- __libcpp_operator_new` | 4 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 4 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::Step::Step (step_chain.hpp:677) <- __libcpp_operator_new` | 2 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:146) <- __libcpp_operator_new` | 2 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::Bind (kept_parse.cpp:260) <- __libcpp_operator_new` | 1 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::SendReady (kwp_session.cpp:441) <- __libcpp_operator_new` | 1 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:146) <- __libcpp_operator_new` | 1 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 51 B | kds_alloc_censu | 1 | 800 | 0.800 | 800 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 10 B | kds_alloc_censu | 1 | 800 | 0.800 | 800 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 7 B | kds_alloc_censu | 1 | 800 | 0.800 | 800 | 0 | 1 |
| other | `kds::server::KwpSession::OnExecute (kwp_session.cpp:829) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 1 | 514 | 0.514 | 513 | 0 | 1 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:718) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 1 | 514 | 0.514 | 514 | 0 | 1 |
| other | `kds::server::KwpSession::OnExecute (kwp_session.cpp:829) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 486 | 0.486 | 486 | 0 | 1 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:718) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 486 | 0.486 | 486 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 52 B | kds_alloc_censu | 1 | 200 | 0.200 | 200 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 11 B | kds_alloc_censu | 1 | 200 | 0.200 | 200 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 200 | 0.200 | 200 | 0 | 1 |

## cores = 1, n = 1000, join_point (1000 statements, 1 sessions, table overflow 0)

| kind | site | size | thread name | threads | allocs | / stmt | freed same thread | freed other thread | stacks |
|---|---|---|---|---|---|---|---|---|---|
| frame | `kds::server::CommandDispatcher::DispatchAsync` | 1,552 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| frame | `kds::exec::ExecuteChain [ramp inlined]` | 1,304 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| frame | `kds::exec::ChainRunner::RunStep [ramp inlined]` | 416 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| frame | `kds::exec::ChainRunner::Run [ramp inlined]` | 376 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::catalog::Schema::FindColumn (schema.cpp:52) <- __libcpp_operator_new` | 2 B | kds_alloc_censu | 1 | 8,000 | 8.000 | 8000 | 0 | 4 |
| other | `kds::exec::StepPredicate* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 120 B | kds_alloc_censu | 1 | 4,000 | 4.000 | 4000 | 0 | 2 |
| other | `kds::exec::CompileBound (step_compiler.cpp:3808) <- __libcpp_operator_new` | 6 B | kds_alloc_censu | 1 | 4,000 | 4.000 | 4000 | 0 | 2 |
| other | `kds::exec::CompileBound (step_compiler.cpp:3732) <- (shared library)` | 48 B | kds_alloc_censu | 1 | 3,000 | 3.000 | 3000 | 0 | 1 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 1 | 3,000 | 3.000 | 3000 | 0 | 1 |
| other | `kds::exec::CompileBound (step_compiler.cpp:4256) <- __libcpp_operator_new` | 2 B | kds_alloc_censu | 1 | 3,000 | 3.000 | 3000 | 0 | 1 |
| other | `kds::exec::ChainRunner::Run (step_vm.cpp:302) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 2,000 | 2.000 | 2000 | 0 | 2 |
| other | `kds::exec::ChainRunner::Run (step_vm.cpp:302) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 1 | 2,000 | 2.000 | 2000 | 0 | 2 |
| other | `kds::exec::CompileBound (step_compiler.cpp:3808) <- __libcpp_operator_new` | 12 B | kds_alloc_censu | 1 | 2,000 | 2.000 | 2000 | 0 | 1 |
| other | `kds::exec::ChainRunner::Run (step_vm.cpp:302) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 2,000 | 2.000 | 2000 | 0 | 2 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 10 B | kds_alloc_censu | 1 | 1,600 | 1.600 | 1600 | 0 | 1 |
| other | `kds::server::CommandDispatcher::HandleSelect (command_dispatcher.cpp:13373) <- __libcpp_operator_new` | 2,448 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileBound (step_compiler.cpp:3722) <- __libcpp_operator_new` | 2,112 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ChainRunner::Run (step_vm.cpp:303) <- __libcpp_operator_new` | 640 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::JoinClause* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 528 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::StepPredicate* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 480 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::Condition* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 456 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:736) <- __libcpp_operator_new` | 312 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::SelectItem* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 288 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileBlock (step_compiler.cpp:3096) <- __libcpp_operator_new` | 288 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::JoinClause* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 264 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::StepPredicate* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 240 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileBlock::$_2::operator (step_compiler.cpp:3147) <- __libcpp_operator_new` | 216 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::Parser::ParseSelect (parser.cpp:3616) <- __libcpp_operator_new` | 168 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 160 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::TcpServer::SubmitStatement (tcp_server.cpp:840) <- std::__ndk1::unique_ptr std::__ndk1::make_unique[abi:ne210000]` | 160 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileBlock (step_compiler.cpp:3096) <- __libcpp_operator_new` | 144 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::SelectItem* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 144 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ChainRunner::AcceptTupleAt (step_vm.cpp:3205) <- __libcpp_operator_new` | 128 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::DescribeFields (command_dispatcher.cpp:9595) <- __libcpp_operator_new` | 120 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2638) <- __libcpp_operator_new` | 96 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileBound (step_compiler.cpp:3808) <- __libcpp_operator_new` | 96 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:153) <- __libcpp_operator_new` | 88 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 73 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileBlock (step_compiler.cpp:3096) <- __libcpp_operator_new` | 72 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::SelectItem* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 72 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ScanKernelTerm* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ChainRunner::AcceptTupleAt (step_vm.cpp:3205) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2638) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::WireResultSink::EncodeProjectedRow (kwp_session.cpp:302) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileBound (step_compiler.cpp:3808) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 46 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:153) <- __libcpp_operator_new` | 44 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::WireResultSink::Seal (kwp_session.cpp:359) <- __libcpp_operator_new` | 38 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::WireResultSink::Emit (kwp_session.cpp:350) <- __libcpp_operator_new` | 36 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::WireResultSink::EncodeProjectedRow (kwp_session.cpp:292) <- __libcpp_operator_new` | 36 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileBlock (step_compiler.cpp:3057) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileBlock::$_2::operator (step_compiler.cpp:3155) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ChainRunner::AcceptTupleAt (step_vm.cpp:3205) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::Parser::CheckDistinctBindings (parser.cpp:3436) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::WireResultSink::Batch* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::ReadBorrow::Position (read_borrow.hpp:119) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 26 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileBlock (step_compiler.cpp:3171) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2638) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileBlock (step_compiler.cpp:3169) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ChainRunner::AcceptTupleAt (step_vm.cpp:3120) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2637) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileBound (step_compiler.cpp:3808) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ChainFrame::Open (chain_frame.hpp:48) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:150) <- __libcpp_operator_new` | 22 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 20 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileBlock (step_compiler.cpp:3057) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2640) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileBlock::$_2::operator (step_compiler.cpp:3155) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::Parser::CheckDistinctBindings (parser.cpp:3436) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::ReadBorrow::Position (read_borrow.hpp:119) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2641) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2637) <- __libcpp_operator_new` | 12 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:149) <- __libcpp_operator_new` | 11 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 10 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 9 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2640) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2641) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::Parser::CheckDistinctBindings (parser.cpp:3435) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileBlock::$_2::operator (step_compiler.cpp:3155) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileBlock (step_compiler.cpp:3056) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:688) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::ReadBorrow::Position (read_borrow.hpp:119) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2637) <- __libcpp_operator_new` | 6 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2641) <- __libcpp_operator_new` | 4 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:148) <- __libcpp_operator_new` | 4 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 4 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2640) <- __libcpp_operator_new` | 4 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:146) <- __libcpp_operator_new` | 2 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::SendReady (kwp_session.cpp:441) <- __libcpp_operator_new` | 1 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:146) <- __libcpp_operator_new` | 1 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:650) <- __libcpp_operator_new` | 192 B | kds_alloc_censu | 1 | 991 | 0.991 | 990 | 0 | 1 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:719) <- __libcpp_operator_new` | 192 B | kds_alloc_censu | 1 | 991 | 0.991 | 991 | 0 | 1 |
| other | `kds::server::KwpSession::OnExecute (kwp_session.cpp:829) <- __libcpp_operator_new` | 192 B | kds_alloc_censu | 1 | 991 | 0.991 | 990 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 191 B | kds_alloc_censu | 1 | 898 | 0.898 | 898 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 7 B | kds_alloc_censu | 1 | 800 | 0.800 | 800 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 11 B | kds_alloc_censu | 1 | 400 | 0.400 | 400 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 200 | 0.200 | 200 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 190 B | kds_alloc_censu | 1 | 89 | 0.089 | 89 | 0 | 1 |

## cores = 1, n = 1000, range201 (1000 statements, 1 sessions, table overflow 0)

| kind | site | size | thread name | threads | allocs | / stmt | freed same thread | freed other thread | stacks |
|---|---|---|---|---|---|---|---|---|---|
| frame | `kds::server::CommandDispatcher::DispatchAsync` | 1,552 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| frame | `kds::exec::ExecuteChain [ramp inlined]` | 1,304 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| frame | `kds::exec::ChainRunner::RunWalkStep [ramp inlined]` | 576 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| frame | `kds::exec::ChainRunner::RunStep [ramp inlined]` | 416 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| frame | `kds::exec::ChainRunner::Run [ramp inlined]` | 376 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| frame | `kds::server::CommandDispatcher::AwaitStatementWaits [ramp inlined]` | 352 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| frame | `kds::server::SelectRun::Execute [ramp inlined]` | 200 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| frame | `kds::server::CommandDispatcher::CompleteSelect [ramp inlined]` | 192 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::WireResultSink::EncodeProjectedRow (kwp_session.cpp:292) <- __libcpp_operator_new` | 36 B | kds_alloc_censu | 1 | 201,000 | 201.000 | 201000 | 0 | 1 |
| other | `kds::exec::StepPredicate* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 240 B | kds_alloc_censu | 1 | 2,000 | 2.000 | 2000 | 0 | 2 |
| other | `kds::exec::StepPredicate* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 120 B | kds_alloc_censu | 1 | 2,000 | 2.000 | 2000 | 0 | 2 |
| other | `kds::exec::ChainRunner::Run (step_vm.cpp:302) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 2,000 | 2.000 | 2000 | 0 | 2 |
| other | `kds::catalog::Schema::FindColumn (schema.cpp:52) <- __libcpp_operator_new` | 2 B | kds_alloc_censu | 1 | 2,000 | 2.000 | 2000 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 10 B | kds_alloc_censu | 1 | 1,600 | 1.600 | 1600 | 0 | 1 |
| other | `kds::server::WireResultSink::Emit (kwp_session.cpp:350) <- __libcpp_operator_new` | 9,216 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 7,246 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::WireResultSink::Seal (kwp_session.cpp:359) <- __libcpp_operator_new` | 7,238 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::WireResultSink::Emit (kwp_session.cpp:350) <- __libcpp_operator_new` | 4,608 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::CommandDispatcher::HandleSelect (command_dispatcher.cpp:13373) <- __libcpp_operator_new` | 2,448 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::WireResultSink::Emit (kwp_session.cpp:350) <- __libcpp_operator_new` | 2,304 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::WireResultSink::Emit (kwp_session.cpp:350) <- __libcpp_operator_new` | 1,152 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::BoolExpr* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 976 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::Condition* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 912 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileBound (step_compiler.cpp:3722) <- __libcpp_operator_new` | 704 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::WireResultSink::Emit (kwp_session.cpp:350) <- __libcpp_operator_new` | 576 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::BoolExpr* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 488 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::Condition* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 456 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:736) <- __libcpp_operator_new` | 312 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::WireResultSink::Emit (kwp_session.cpp:350) <- __libcpp_operator_new` | 288 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ChainRunner::Run (step_vm.cpp:303) <- __libcpp_operator_new` | 240 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::TcpServer::SubmitStatement (tcp_server.cpp:840) <- std::__ndk1::unique_ptr std::__ndk1::make_unique[abi:ne210000]` | 160 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::WireResultSink::Emit (kwp_session.cpp:350) <- __libcpp_operator_new` | 144 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ScanKernelTerm* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 128 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::DescribeFields (command_dispatcher.cpp:9595) <- __libcpp_operator_new` | 120 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2646) <- __libcpp_operator_new` | 96 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileBlock (step_compiler.cpp:3096) <- __libcpp_operator_new` | 72 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::WireResultSink::Emit (kwp_session.cpp:350) <- __libcpp_operator_new` | 72 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:153) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:719) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnExecute (kwp_session.cpp:829) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 999 | 0 | 1 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:650) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 999 | 0 | 1 |
| other | `kds::exec::ScanKernelTerm* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::WireResultSink::EncodeProjectedRow (kwp_session.cpp:302) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2646) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::WireResultSink::Emit (kwp_session.cpp:350) <- __libcpp_operator_new` | 36 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ChainRunner::AcceptTupleAt (step_vm.cpp:3205) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:153) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::WireResultSink::Batch* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 26 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2646) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ChainRunner::AcceptTupleAt (step_vm.cpp:3120) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 20 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::DescribeStar (command_dispatcher.cpp:9643) <- __libcpp_operator_new` | 18 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:150) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::DescribeStar (command_dispatcher.cpp:9644) <- __libcpp_operator_new` | 12 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::DescribeStar (command_dispatcher.cpp:9645) <- __libcpp_operator_new` | 12 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 10 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 9 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::Parser::CheckDistinctBindings (parser.cpp:3435) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:149) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileBlock (step_compiler.cpp:3056) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:688) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ChainFrame::Open (chain_frame.hpp:48) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::ReadBorrow::Position (read_borrow.hpp:119) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:148) <- __libcpp_operator_new` | 4 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 4 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:146) <- __libcpp_operator_new` | 2 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileBound (step_compiler.cpp:4256) <- __libcpp_operator_new` | 2 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::SendReady (kwp_session.cpp:441) <- __libcpp_operator_new` | 1 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:146) <- __libcpp_operator_new` | 1 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 7 B | kds_alloc_censu | 1 | 800 | 0.800 | 800 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 11 B | kds_alloc_censu | 1 | 400 | 0.400 | 400 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 67 B | kds_alloc_censu | 1 | 379 | 0.379 | 379 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 65 B | kds_alloc_censu | 1 | 306 | 0.306 | 306 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 66 B | kds_alloc_censu | 1 | 250 | 0.250 | 250 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 200 | 0.200 | 200 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 1 | 60 | 0.060 | 60 | 0 | 1 |
| other | `kds::stats::PlanStats::Merge (plan_stats.cpp:481) <- __libcpp_operator_new` | 126,976 B | kds_alloc_censu | 1 | 21 | 0.021 | 21 | 0 | 1 |

## cores = 1, n = 10000, point (1000 statements, 1 sessions, table overflow 0)

| kind | site | size | thread name | threads | allocs | / stmt | freed same thread | freed other thread | stacks |
|---|---|---|---|---|---|---|---|---|---|
| frame | `kds::server::CommandDispatcher::DispatchAsync` | 1,552 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| frame | `kds::exec::ExecuteChain [ramp inlined]` | 1,304 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| frame | `kds::exec::ChainRunner::RunStep [ramp inlined]` | 416 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| frame | `kds::exec::ChainRunner::Run [ramp inlined]` | 376 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::StepPredicate* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 120 B | kds_alloc_censu | 1 | 2,000 | 2.000 | 2000 | 0 | 2 |
| other | `kds::exec::ChainRunner::Run (step_vm.cpp:302) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 2,000 | 2.000 | 2000 | 0 | 2 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 10 B | kds_alloc_censu | 1 | 1,600 | 1.600 | 1600 | 0 | 1 |
| other | `kds::server::CommandDispatcher::HandleSelect (command_dispatcher.cpp:13373) <- __libcpp_operator_new` | 2,448 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileBound (step_compiler.cpp:3722) <- __libcpp_operator_new` | 704 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::Condition* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 456 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:736) <- __libcpp_operator_new` | 312 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ChainRunner::Run (step_vm.cpp:303) <- __libcpp_operator_new` | 240 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::TcpServer::SubmitStatement (tcp_server.cpp:840) <- std::__ndk1::unique_ptr std::__ndk1::make_unique[abi:ne210000]` | 160 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::DescribeFields (command_dispatcher.cpp:9595) <- __libcpp_operator_new` | 120 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2646) <- __libcpp_operator_new` | 96 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileBlock (step_compiler.cpp:3096) <- __libcpp_operator_new` | 72 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:153) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ScanKernelTerm* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::WireResultSink::EncodeProjectedRow (kwp_session.cpp:302) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnExecute (kwp_session.cpp:829) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 999 | 0 | 1 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2646) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:650) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 999 | 0 | 1 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:719) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 46 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::WireResultSink::Seal (kwp_session.cpp:359) <- __libcpp_operator_new` | 38 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::WireResultSink::EncodeProjectedRow (kwp_session.cpp:292) <- __libcpp_operator_new` | 36 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::WireResultSink::Emit (kwp_session.cpp:350) <- __libcpp_operator_new` | 36 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ChainRunner::AcceptTupleAt (step_vm.cpp:3205) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:153) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::WireResultSink::Batch* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 26 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ChainRunner::AcceptTupleAt (step_vm.cpp:3120) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2646) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 20 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::DescribeStar (command_dispatcher.cpp:9643) <- __libcpp_operator_new` | 18 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:150) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::DescribeStar (command_dispatcher.cpp:9644) <- __libcpp_operator_new` | 12 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::DescribeStar (command_dispatcher.cpp:9645) <- __libcpp_operator_new` | 12 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 10 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 9 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::Parser::CheckDistinctBindings (parser.cpp:3435) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:149) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileBlock (step_compiler.cpp:3056) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ChainFrame::Open (chain_frame.hpp:48) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:688) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::ReadBorrow::Position (read_borrow.hpp:119) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:148) <- __libcpp_operator_new` | 4 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 4 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:146) <- __libcpp_operator_new` | 2 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileBound (step_compiler.cpp:4256) <- __libcpp_operator_new` | 2 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::catalog::Schema::FindColumn (schema.cpp:52) <- __libcpp_operator_new` | 2 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::SendReady (kwp_session.cpp:441) <- __libcpp_operator_new` | 1 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:146) <- __libcpp_operator_new` | 1 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 7 B | kds_alloc_censu | 1 | 800 | 0.800 | 800 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 50 B | kds_alloc_censu | 1 | 517 | 0.517 | 517 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 49 B | kds_alloc_censu | 1 | 432 | 0.432 | 432 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 11 B | kds_alloc_censu | 1 | 400 | 0.400 | 400 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 200 | 0.200 | 200 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 45 | 0.045 | 45 | 0 | 1 |

## cores = 1, n = 10000, insert1 (1000 statements, 1 sessions, table overflow 0)

| kind | site | size | thread name | threads | allocs | / stmt | freed same thread | freed other thread | stacks |
|---|---|---|---|---|---|---|---|---|---|
| frame | `kds::server::CommandDispatcher::DispatchAsync` | 1,552 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| frame | `kds::wal::Checkpointer::WriteOffReactor [ramp inlined]` | 312 B | kds_alloc_censu | 1 | 37 | 0.037 | 37 | 0 | 2 |
| frame | `kds::wal::Checkpointer::ParkOnLog [ramp inlined]` | 280 B | kds_alloc_censu | 1 | 35 | 0.035 | 35 | 0 | 4 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 1 | 2,000 | 2.000 | 2000 | 0 | 2 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 1 | 2,000 | 2.000 | 2000 | 0 | 2 |
| other | `kds::catalog::Schema::FindColumn (schema.cpp:52) <- __libcpp_operator_new` | 2 B | kds_alloc_censu | 1 | 2,000 | 2.000 | 2000 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 10 B | kds_alloc_censu | 1 | 1,600 | 1.600 | 1600 | 0 | 1 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:736) <- __libcpp_operator_new` | 312 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::NormalizeInsertRows (command_dispatcher.cpp:8072) <- __libcpp_operator_new` | 240 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::TransactionManager::Begin (manager.cpp:146) <- make_unique` | 168 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::AstValue* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 160 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::TcpServer::SubmitStatement (tcp_server.cpp:840) <- std::__ndk1::unique_ptr std::__ndk1::make_unique[abi:ne210000]` | 160 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::catalog::LogCatRow (catalog.cpp:283) <- __libcpp_operator_new` | 128 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::AstValue* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::TrailEntry* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::IndexColumnRef* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:719) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnExecute (kwp_session.cpp:829) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 999 | 0 | 1 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:650) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 999 | 0 | 1 |
| other | `kds::txn::UndoLog::LogUndoWrite (undo_log.cpp:55) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::Parser::ParseDeclaredColumnList (parser.cpp:2095) <- (shared library)` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::CommandDispatcher::InsertOneRow::$_4::operator (command_dispatcher.cpp:11281) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::Parser::ParseDeclaredColumnList (parser.cpp:2125) <- (shared library)` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnStatementComplete (kwp_session.cpp:924) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::NormalizeInsertRows (command_dispatcher.cpp:8072) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::CommandDispatcher::InsertParsed (command_dispatcher.cpp:10525) <- (shared library)` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::storage::PageRef* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 2 |
| other | `kds::txn::InstanceVisibility::PublishCommit (instance_visibility.cpp:340) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 968 | 0 | 1 |
| other | `kds::parser::IndexColumnRef* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::UndoLog::LogUndoWrite (undo_log.cpp:52) <- __libcpp_operator_new` | 28 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::NormalizeInsertRows (command_dispatcher.cpp:8072) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::Parser::ParseInsert (parser.cpp:2751) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::EncodeRow (row_codec.cpp:981) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 9 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:688) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::ReadBorrow::Position (read_borrow.hpp:119) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 4 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::SendReady (kwp_session.cpp:441) <- __libcpp_operator_new` | 1 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::CommandDispatcher::LogInsert (command_dispatcher.cpp:9322) <- __libcpp_operator_new` | 44 B | kds_alloc_censu | 1 | 994 | 0.994 | 994 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 58 B | kds_alloc_censu | 1 | 900 | 0.900 | 900 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 7 B | kds_alloc_censu | 1 | 800 | 0.800 | 800 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 94 B | kds_alloc_censu | 1 | 544 | 0.544 | 544 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 63 B | kds_alloc_censu | 1 | 544 | 0.544 | 544 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 47 B | kds_alloc_censu | 1 | 544 | 0.544 | 544 | 0 | 1 |
| other | `kds::wal::FileLogDevice::SyncTimed (file_log_device.cpp:767) <- __libcpp_operator_new` | 16 B | kds-wal-writer | 1 | 439 | 0.439 | 439 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 11 B | kds_alloc_censu | 1 | 400 | 0.400 | 400 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 96 B | kds_alloc_censu | 1 | 396 | 0.396 | 396 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 1 | 396 | 0.396 | 396 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 396 | 0.396 | 396 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 200 | 0.200 | 200 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 1 | 90 | 0.090 | 90 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 92 B | kds_alloc_censu | 1 | 60 | 0.060 | 60 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 62 B | kds_alloc_censu | 1 | 60 | 0.060 | 60 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 46 B | kds_alloc_censu | 1 | 60 | 0.060 | 60 | 0 | 1 |
| other | `kds::storage::DevicePageStore::StageWriteBack (device_page_store.cpp:2431) <- __libcpp_operator_new` | 120 B | kds_alloc_censu | 1 | 37 | 0.037 | 37 | 0 | 1 |
| other | `kds::storage::PageStoreCheckpointTarget::StageWrite (page_store_checkpoint_target.hpp:58) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 1 | 37 | 0.037 | 37 | 0 | 1 |

## cores = 1, n = 10000, named (1000 statements, 1 sessions, table overflow 0)

| kind | site | size | thread name | threads | allocs | / stmt | freed same thread | freed other thread | stacks |
|---|---|---|---|---|---|---|---|---|---|
| frame | `kds::server::CommandDispatcher::DispatchAsync` | 1,552 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| frame | `kds::wal::Checkpointer::WriteOffReactor [ramp inlined]` | 312 B | kds_alloc_censu | 1 | 59 | 0.059 | 59 | 0 | 2 |
| frame | `kds::wal::Checkpointer::ParkOnLog [ramp inlined]` | 280 B | kds_alloc_censu | 1 | 54 | 0.054 | 54 | 0 | 4 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 1 | 2,000 | 2.000 | 2000 | 0 | 2 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 1 | 2,000 | 2.000 | 2000 | 0 | 2 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 10 B | kds_alloc_censu | 1 | 1,600 | 1.600 | 1600 | 0 | 1 |
| other | `kds::parser::AstValue* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 320 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:736) <- __libcpp_operator_new` | 312 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::TransactionManager::Begin (manager.cpp:146) <- make_unique` | 168 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::AstValue* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 160 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::CommandDispatcher::InsertOneRow (command_dispatcher.cpp:11130) <- __libcpp_operator_new` | 160 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::TcpServer::SubmitStatement (tcp_server.cpp:840) <- std::__ndk1::unique_ptr std::__ndk1::make_unique[abi:ne210000]` | 160 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::AstValue* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::TrailEntry* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::CommandDispatcher::InsertOneRow::$_4::operator (command_dispatcher.cpp:11281) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::UndoLog::LogUndoWrite (undo_log.cpp:55) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnExecute (kwp_session.cpp:829) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 999 | 0 | 1 |
| other | `kds::server::KwpSession::OnStatementComplete (kwp_session.cpp:924) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:650) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 999 | 0 | 1 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:719) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::CommandDispatcher::InsertParsed (command_dispatcher.cpp:10525) <- (shared library)` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::storage::PageRef* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 2 |
| other | `kds::txn::InstanceVisibility::PublishCommit (instance_visibility.cpp:340) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 987 | 0 | 1 |
| other | `kds::txn::UndoLog::LogUndoWrite (undo_log.cpp:52) <- __libcpp_operator_new` | 28 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::EncodeRow (row_codec.cpp:981) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::Parser::ParseInsert (parser.cpp:2751) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 9 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:688) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::ReadBorrow::Position (read_borrow.hpp:119) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 4 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::SendReady (kwp_session.cpp:441) <- __libcpp_operator_new` | 1 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::CommandDispatcher::LogInsert (command_dispatcher.cpp:9322) <- __libcpp_operator_new` | 44 B | kds_alloc_censu | 1 | 997 | 0.997 | 997 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 7 B | kds_alloc_censu | 1 | 800 | 0.800 | 800 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 52 B | kds_alloc_censu | 1 | 504 | 0.504 | 504 | 0 | 1 |
| other | `kds::btree::CollectKeyed (btree.cpp:769) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 498 | 0.498 | 498 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 92 B | kds_alloc_censu | 1 | 460 | 0.460 | 460 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 62 B | kds_alloc_censu | 1 | 460 | 0.460 | 460 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 46 B | kds_alloc_censu | 1 | 460 | 0.460 | 460 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 51 B | kds_alloc_censu | 1 | 454 | 0.454 | 454 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 94 B | kds_alloc_censu | 1 | 446 | 0.446 | 446 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 63 B | kds_alloc_censu | 1 | 446 | 0.446 | 446 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 47 B | kds_alloc_censu | 1 | 446 | 0.446 | 446 | 0 | 1 |
| other | `kds::wal::FileLogDevice::SyncTimed (file_log_device.cpp:767) <- __libcpp_operator_new` | 16 B | kds-wal-writer | 1 | 424 | 0.424 | 423 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 11 B | kds_alloc_censu | 1 | 400 | 0.400 | 400 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 200 | 0.200 | 200 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 90 B | kds_alloc_censu | 1 | 85 | 0.085 | 85 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 61 B | kds_alloc_censu | 1 | 85 | 0.085 | 85 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 45 B | kds_alloc_censu | 1 | 85 | 0.085 | 85 | 0 | 1 |
| other | `kds::storage::DevicePageStore::StageWriteBack (device_page_store.cpp:2431) <- __libcpp_operator_new` | 120 B | kds_alloc_censu | 1 | 59 | 0.059 | 59 | 0 | 1 |
| other | `kds::storage::PageStoreCheckpointTarget::StageWrite (page_store_checkpoint_target.hpp:58) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 1 | 59 | 0.059 | 59 | 0 | 1 |
| other | `kds::storage::DevicePageStore::WriteBack (device_page_store.cpp:2359) <- __libcpp_operator_new` | 128 B | kds_alloc_censu | 1 | 56 | 0.056 | 56 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 50 B | kds_alloc_censu | 1 | 39 | 0.039 | 39 | 0 | 1 |
| other | `kds::storage::DevicePageStore::WriteBack (device_page_store.cpp:2242) <- __libcpp_operator_new` | 65,536 B | kds_alloc_censu | 1 | 28 | 0.028 | 28 | 0 | 1 |
| other | `kds::storage::DevicePageStore::WriteBack (device_page_store.cpp:2242) <- __libcpp_operator_new` | 8,192 B | kds_alloc_censu | 1 | 22 | 0.022 | 22 | 0 | 1 |
| other | `kds::storage::DevicePageStore::WriteBack (device_page_store.cpp:2099) <- __libcpp_operator_new` | 256 B | kds_alloc_censu | 1 | 20 | 0.020 | 20 | 0 | 1 |

## cores = 1, n = 10000, ixinsert (1000 statements, 1 sessions, table overflow 0)

| kind | site | size | thread name | threads | allocs | / stmt | freed same thread | freed other thread | stacks |
|---|---|---|---|---|---|---|---|---|---|
| frame | `kds::server::CommandDispatcher::DispatchAsync` | 1,552 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| frame | `kds::wal::Checkpointer::WriteOffReactor [ramp inlined]` | 312 B | kds_alloc_censu | 1 | 44 | 0.044 | 44 | 0 | 2 |
| frame | `kds::wal::Checkpointer::ParkOnLog [ramp inlined]` | 280 B | kds_alloc_censu | 1 | 40 | 0.040 | 40 | 0 | 4 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 1 | 2,000 | 2.000 | 2000 | 0 | 2 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 1 | 2,000 | 2.000 | 2000 | 0 | 2 |
| other | `kds::storage::PageRef* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 2,000 | 2.000 | 2000 | 0 | 4 |
| other | `kds::catalog::Schema::FindColumn (schema.cpp:52) <- __libcpp_operator_new` | 2 B | kds_alloc_censu | 1 | 2,000 | 2.000 | 2000 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 10 B | kds_alloc_censu | 1 | 1,600 | 1.600 | 1600 | 0 | 1 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:736) <- __libcpp_operator_new` | 312 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::NormalizeInsertRows (command_dispatcher.cpp:8072) <- __libcpp_operator_new` | 240 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::TransactionManager::Begin (manager.cpp:146) <- make_unique` | 168 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::AstValue* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 160 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::TcpServer::SubmitStatement (tcp_server.cpp:840) <- std::__ndk1::unique_ptr std::__ndk1::make_unique[abi:ne210000]` | 160 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::catalog::LogCatRow (catalog.cpp:283) <- __libcpp_operator_new` | 128 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::AstValue* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::TrailEntry* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::IndexColumnRef* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 59 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:719) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnExecute (kwp_session.cpp:829) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 999 | 0 | 1 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:650) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 999 | 0 | 1 |
| other | `kds::txn::UndoLog::LogUndoWrite (undo_log.cpp:55) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::Parser::ParseDeclaredColumnList (parser.cpp:2095) <- (shared library)` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::CommandDispatcher::InsertOneRow::$_4::operator (command_dispatcher.cpp:11281) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::Parser::ParseDeclaredColumnList (parser.cpp:2125) <- (shared library)` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnStatementComplete (kwp_session.cpp:924) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::NormalizeInsertRows (command_dispatcher.cpp:8072) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::CommandDispatcher::InsertParsed (command_dispatcher.cpp:10525) <- (shared library)` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::InstanceVisibility::PublishCommit (instance_visibility.cpp:340) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 821 | 0 | 1 |
| other | `kds::parser::IndexColumnRef* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::UndoLog::LogUndoWrite (undo_log.cpp:52) <- __libcpp_operator_new` | 28 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::NormalizeInsertRows (command_dispatcher.cpp:8072) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::Parser::ParseInsert (parser.cpp:2751) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::EncodeRow (row_codec.cpp:981) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::AppendIndexEntry (index_maintain.cpp:255) <- __libcpp_operator_new` | 17 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 9 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:688) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::ReadBorrow::Position (read_borrow.hpp:119) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 4 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::SendReady (kwp_session.cpp:441) <- __libcpp_operator_new` | 1 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::CommandDispatcher::LogIndexWrite (command_dispatcher.cpp:9178) <- __libcpp_operator_new` | 21 B | kds_alloc_censu | 1 | 997 | 0.997 | 997 | 0 | 1 |
| other | `kds::server::CommandDispatcher::LogInsert (command_dispatcher.cpp:9322) <- __libcpp_operator_new` | 44 B | kds_alloc_censu | 1 | 994 | 0.994 | 994 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 7 B | kds_alloc_censu | 1 | 800 | 0.800 | 800 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 94 B | kds_alloc_censu | 1 | 544 | 0.544 | 544 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 63 B | kds_alloc_censu | 1 | 544 | 0.544 | 544 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 47 B | kds_alloc_censu | 1 | 544 | 0.544 | 544 | 0 | 1 |
| other | `kds::wal::FileLogDevice::SyncTimed (file_log_device.cpp:767) <- __libcpp_operator_new` | 16 B | kds-wal-writer | 1 | 443 | 0.443 | 443 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 11 B | kds_alloc_censu | 1 | 400 | 0.400 | 400 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 96 B | kds_alloc_censu | 1 | 396 | 0.396 | 396 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 1 | 396 | 0.396 | 396 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 396 | 0.396 | 396 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 200 | 0.200 | 200 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 92 B | kds_alloc_censu | 1 | 60 | 0.060 | 60 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 62 B | kds_alloc_censu | 1 | 60 | 0.060 | 60 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 46 B | kds_alloc_censu | 1 | 60 | 0.060 | 60 | 0 | 1 |
| other | `kds::storage::DevicePageStore::WriteBack (device_page_store.cpp:2359) <- __libcpp_operator_new` | 128 B | kds_alloc_censu | 1 | 52 | 0.052 | 52 | 0 | 1 |
| other | `kds::storage::DevicePageStore::StageWriteBack (device_page_store.cpp:2431) <- __libcpp_operator_new` | 120 B | kds_alloc_censu | 1 | 44 | 0.044 | 44 | 0 | 1 |
| other | `kds::storage::PageStoreCheckpointTarget::StageWrite (page_store_checkpoint_target.hpp:58) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 1 | 44 | 0.044 | 44 | 0 | 1 |

## cores = 1, n = 10000, update1 (1000 statements, 1 sessions, table overflow 0)

| kind | site | size | thread name | threads | allocs | / stmt | freed same thread | freed other thread | stacks |
|---|---|---|---|---|---|---|---|---|---|
| frame | `kds::server::CommandDispatcher::DispatchAsync` | 1,552 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| frame | `kds::wal::Checkpointer::WriteOffReactor [ramp inlined]` | 312 B | kds_alloc_censu | 1 | 66 | 0.066 | 66 | 0 | 2 |
| frame | `kds::wal::Checkpointer::ParkOnLog [ramp inlined]` | 280 B | kds_alloc_censu | 1 | 63 | 0.063 | 63 | 0 | 4 |
| other | `kds::catalog::Schema::FindColumn (schema.cpp:52) <- __libcpp_operator_new` | 2 B | kds_alloc_censu | 1 | 4,000 | 4.000 | 4000 | 0 | 4 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 1 | 2,000 | 2.000 | 2000 | 0 | 2 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 1 | 2,000 | 2.000 | 2000 | 0 | 2 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 10 B | kds_alloc_censu | 1 | 1,600 | 1.600 | 1600 | 0 | 1 |
| other | `kds::parser::Condition* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 456 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:736) <- __libcpp_operator_new` | 312 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::CommandDispatcher::WriteWalk::WriteWalk (command_dispatcher.cpp:15895) <- __libcpp_operator_new` | 240 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::CommandDispatcher::UpdateParsed (command_dispatcher.cpp:16813) <- __libcpp_operator_new` | 240 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::TransactionManager::Begin (manager.cpp:146) <- make_unique` | 168 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::TcpServer::SubmitStatement (tcp_server.cpp:840) <- std::__ndk1::unique_ptr std::__ndk1::make_unique[abi:ne210000]` | 160 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::Assignment* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 128 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::StepPredicate* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 120 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileAssignments (step_compiler.cpp:2700) <- __libcpp_operator_new` | 104 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::CommandDispatcher::UpdateParsed (command_dispatcher.cpp:16776) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::UndoLog::LogUndoWrite (undo_log.cpp:55) <- __libcpp_operator_new` | 72 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::OneRelationScope (step_compiler.cpp:2796) <- __libcpp_operator_new` | 72 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::TrailEntry* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::UndoLog::LogUndoWrite (undo_log.cpp:52) <- __libcpp_operator_new` | 52 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::CommandDispatcher::UpdateParsed::$_6::operator (command_dispatcher.cpp:17149) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::CommandDispatcher::UpdateParsed::$_6::operator (command_dispatcher.cpp:17282) <- __libcpp_operator_new` | 44 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::InstanceVisibility::PublishCommit (instance_visibility.cpp:340) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 949 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 29 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 26 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::EncodeAssigned (row_codec.cpp:1032) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::CommandDispatcher::WriteWalk::Judge (command_dispatcher.cpp:15958) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::TransactionManager::NoteOverwrite (manager.cpp:241) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::CommandDispatcher::UpdateParsed (command_dispatcher.cpp:16777) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 13 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 9 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::ReadBorrow::Position (read_borrow.hpp:119) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:688) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileAssignments (step_compiler.cpp:2717) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ChainFrame::Open (chain_frame.hpp:48) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::CommandDispatcher::WriteWalk::WriteWalk (command_dispatcher.cpp:15894) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 4 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::SendReady (kwp_session.cpp:441) <- __libcpp_operator_new` | 1 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:719) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 1 | 999 | 0.999 | 999 | 0 | 1 |
| other | `kds::server::KwpSession::OnExecute (kwp_session.cpp:829) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 1 | 999 | 0.999 | 998 | 0 | 1 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:650) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 1 | 999 | 0.999 | 998 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 7 B | kds_alloc_censu | 1 | 800 | 0.800 | 800 | 0 | 1 |
| other | `kds::wal::FileLogDevice::SyncTimed (file_log_device.cpp:767) <- __libcpp_operator_new` | 16 B | kds-wal-writer | 1 | 511 | 0.511 | 511 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 57 B | kds_alloc_censu | 1 | 463 | 0.463 | 463 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 1 | 440 | 0.440 | 440 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 11 B | kds_alloc_censu | 1 | 400 | 0.400 | 400 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 200 | 0.200 | 200 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 55 B | kds_alloc_censu | 1 | 82 | 0.082 | 82 | 0 | 1 |
| other | `kds::storage::DevicePageStore::StageWriteBack (device_page_store.cpp:2431) <- __libcpp_operator_new` | 120 B | kds_alloc_censu | 1 | 66 | 0.066 | 66 | 0 | 1 |
| other | `kds::storage::PageStoreCheckpointTarget::StageWrite (page_store_checkpoint_target.hpp:58) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 1 | 66 | 0.066 | 66 | 0 | 1 |
| other | `kds::storage::DevicePageStore::WriteBack (device_page_store.cpp:2359) <- __libcpp_operator_new` | 128 B | kds_alloc_censu | 1 | 42 | 0.042 | 42 | 0 | 1 |
| other | `kds::storage::DevicePageStore::WriteBack (device_page_store.cpp:2099) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 1 | 29 | 0.029 | 29 | 0 | 1 |
| other | `kds::storage::DevicePageStore::WriteBack (device_page_store.cpp:2242) <- __libcpp_operator_new` | 8,192 B | kds_alloc_censu | 1 | 24 | 0.024 | 24 | 0 | 1 |

## cores = 1, n = 10000, named_point (1000 statements, 1 sessions, table overflow 0)

| kind | site | size | thread name | threads | allocs | / stmt | freed same thread | freed other thread | stacks |
|---|---|---|---|---|---|---|---|---|---|
| frame | `kds::server::CommandDispatcher::DispatchAsync` | 1,552 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| frame | `kds::exec::ExecuteChain [ramp inlined]` | 1,304 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| frame | `kds::exec::ChainRunner::RunStep [ramp inlined]` | 416 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| frame | `kds::exec::ChainRunner::Run [ramp inlined]` | 376 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ChainRunner::Run (step_vm.cpp:302) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 2,000 | 2.000 | 2000 | 0 | 2 |
| other | `kds::server::CommandDispatcher::HandleSelect (command_dispatcher.cpp:13373) <- __libcpp_operator_new` | 2,448 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::StepChain::StepChain (step_chain.hpp:1080) <- __libcpp_operator_new` | 704 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::SelectStmt::SelectStmt (ast.hpp:782) <- __libcpp_operator_new` | 456 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:736) <- __libcpp_operator_new` | 312 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ChainRunner::Run (step_vm.cpp:303) <- __libcpp_operator_new` | 240 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::Bind (kept_parse.cpp:256) <- __libcpp_operator_new` | 176 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::TcpServer::SubmitStatement (tcp_server.cpp:840) <- std::__ndk1::unique_ptr std::__ndk1::make_unique[abi:ne210000]` | 160 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::Step::Step (step_chain.hpp:677) <- __libcpp_operator_new` | 120 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::DescribeFields (command_dispatcher.cpp:9595) <- __libcpp_operator_new` | 120 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:714) <- __libcpp_operator_new` | 88 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::StepChain::StepChain (step_chain.hpp:1080) <- __libcpp_operator_new` | 72 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:153) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ScanKernelTerm* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:714) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::WireResultSink::EncodeProjectedRow (kwp_session.cpp:302) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 46 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::WireResultSink::Seal (kwp_session.cpp:359) <- __libcpp_operator_new` | 38 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::WireResultSink::EncodeProjectedRow (kwp_session.cpp:292) <- __libcpp_operator_new` | 36 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::WireResultSink::Emit (kwp_session.cpp:350) <- __libcpp_operator_new` | 36 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:714) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ChainRunner::AcceptTupleAt (step_vm.cpp:3205) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:153) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::WireResultSink::Batch* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::DecodeBindParams (row_codec.cpp:486) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 26 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ChainRunner::AcceptTupleAt (step_vm.cpp:3120) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::Bind (kept_parse.cpp:275) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::Bind (kept_parse.cpp:258) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 20 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::DescribeStar (command_dispatcher.cpp:9643) <- __libcpp_operator_new` | 18 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:150) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::DescribeStar (command_dispatcher.cpp:9644) <- __libcpp_operator_new` | 12 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::DescribeStar (command_dispatcher.cpp:9645) <- __libcpp_operator_new` | 12 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 10 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 9 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::KeptParse::Fill (kept_parse.cpp:242) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::ReadBorrow::Position (read_borrow.hpp:119) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:149) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ChainFrame::Open (chain_frame.hpp:48) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:148) <- __libcpp_operator_new` | 4 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 4 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::Step::Step (step_chain.hpp:677) <- __libcpp_operator_new` | 2 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:146) <- __libcpp_operator_new` | 2 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::Bind (kept_parse.cpp:260) <- __libcpp_operator_new` | 1 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::SendReady (kwp_session.cpp:441) <- __libcpp_operator_new` | 1 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:146) <- __libcpp_operator_new` | 1 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnExecute (kwp_session.cpp:829) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 1 | 994 | 0.994 | 993 | 0 | 1 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:718) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 1 | 994 | 0.994 | 994 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 52 B | kds_alloc_censu | 1 | 800 | 0.800 | 800 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 10 B | kds_alloc_censu | 1 | 800 | 0.800 | 800 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 7 B | kds_alloc_censu | 1 | 800 | 0.800 | 800 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 53 B | kds_alloc_censu | 1 | 200 | 0.200 | 200 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 11 B | kds_alloc_censu | 1 | 200 | 0.200 | 200 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 200 | 0.200 | 200 | 0 | 1 |
| other | `kds::storage::DevicePageStore::WriteBack (device_page_store.cpp:2359) <- __libcpp_operator_new` | 128 B | kds_alloc_censu | 1 | 27 | 0.027 | 27 | 0 | 1 |

## cores = 1, n = 10000, join_point (1000 statements, 1 sessions, table overflow 0)

| kind | site | size | thread name | threads | allocs | / stmt | freed same thread | freed other thread | stacks |
|---|---|---|---|---|---|---|---|---|---|
| frame | `kds::server::CommandDispatcher::DispatchAsync` | 1,552 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| frame | `kds::exec::ExecuteChain [ramp inlined]` | 1,304 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| frame | `kds::exec::ChainRunner::RunStep [ramp inlined]` | 416 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| frame | `kds::exec::ChainRunner::Run [ramp inlined]` | 376 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::catalog::Schema::FindColumn (schema.cpp:52) <- __libcpp_operator_new` | 2 B | kds_alloc_censu | 1 | 8,000 | 8.000 | 8000 | 0 | 4 |
| other | `kds::exec::StepPredicate* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 120 B | kds_alloc_censu | 1 | 4,000 | 4.000 | 4000 | 0 | 2 |
| other | `kds::exec::CompileBound (step_compiler.cpp:3808) <- __libcpp_operator_new` | 6 B | kds_alloc_censu | 1 | 4,000 | 4.000 | 4000 | 0 | 2 |
| other | `kds::exec::CompileBound (step_compiler.cpp:3732) <- (shared library)` | 48 B | kds_alloc_censu | 1 | 3,000 | 3.000 | 3000 | 0 | 1 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 1 | 3,000 | 3.000 | 3000 | 0 | 1 |
| other | `kds::exec::CompileBound (step_compiler.cpp:4256) <- __libcpp_operator_new` | 2 B | kds_alloc_censu | 1 | 3,000 | 3.000 | 3000 | 0 | 1 |
| other | `kds::exec::ChainRunner::Run (step_vm.cpp:302) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 2,000 | 2.000 | 2000 | 0 | 2 |
| other | `kds::exec::ChainRunner::Run (step_vm.cpp:302) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 1 | 2,000 | 2.000 | 2000 | 0 | 2 |
| other | `kds::exec::CompileBound (step_compiler.cpp:3808) <- __libcpp_operator_new` | 12 B | kds_alloc_censu | 1 | 2,000 | 2.000 | 2000 | 0 | 1 |
| other | `kds::exec::ChainRunner::Run (step_vm.cpp:302) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 2,000 | 2.000 | 2000 | 0 | 2 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 10 B | kds_alloc_censu | 1 | 1,600 | 1.600 | 1600 | 0 | 1 |
| other | `kds::server::CommandDispatcher::HandleSelect (command_dispatcher.cpp:13373) <- __libcpp_operator_new` | 2,448 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileBound (step_compiler.cpp:3722) <- __libcpp_operator_new` | 2,112 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ChainRunner::Run (step_vm.cpp:303) <- __libcpp_operator_new` | 640 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::JoinClause* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 528 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::StepPredicate* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 480 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::Condition* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 456 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:736) <- __libcpp_operator_new` | 312 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::SelectItem* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 288 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileBlock (step_compiler.cpp:3096) <- __libcpp_operator_new` | 288 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::JoinClause* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 264 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::StepPredicate* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 240 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileBlock::$_2::operator (step_compiler.cpp:3147) <- __libcpp_operator_new` | 216 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:650) <- __libcpp_operator_new` | 192 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 999 | 0 | 1 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:719) <- __libcpp_operator_new` | 192 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnExecute (kwp_session.cpp:829) <- __libcpp_operator_new` | 192 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 999 | 0 | 1 |
| other | `kds::parser::Parser::ParseSelect (parser.cpp:3616) <- __libcpp_operator_new` | 168 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 160 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::TcpServer::SubmitStatement (tcp_server.cpp:840) <- std::__ndk1::unique_ptr std::__ndk1::make_unique[abi:ne210000]` | 160 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileBlock (step_compiler.cpp:3096) <- __libcpp_operator_new` | 144 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::SelectItem* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 144 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ChainRunner::AcceptTupleAt (step_vm.cpp:3205) <- __libcpp_operator_new` | 128 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::DescribeFields (command_dispatcher.cpp:9595) <- __libcpp_operator_new` | 120 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2638) <- __libcpp_operator_new` | 96 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileBound (step_compiler.cpp:3808) <- __libcpp_operator_new` | 96 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:153) <- __libcpp_operator_new` | 88 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 73 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileBlock (step_compiler.cpp:3096) <- __libcpp_operator_new` | 72 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::SelectItem* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 72 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ScanKernelTerm* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ChainRunner::AcceptTupleAt (step_vm.cpp:3205) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2638) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::WireResultSink::EncodeProjectedRow (kwp_session.cpp:302) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileBound (step_compiler.cpp:3808) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 46 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:153) <- __libcpp_operator_new` | 44 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::WireResultSink::Seal (kwp_session.cpp:359) <- __libcpp_operator_new` | 38 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::WireResultSink::Emit (kwp_session.cpp:350) <- __libcpp_operator_new` | 36 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::WireResultSink::EncodeProjectedRow (kwp_session.cpp:292) <- __libcpp_operator_new` | 36 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileBlock (step_compiler.cpp:3057) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileBlock::$_2::operator (step_compiler.cpp:3155) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ChainRunner::AcceptTupleAt (step_vm.cpp:3205) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::Parser::CheckDistinctBindings (parser.cpp:3436) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::WireResultSink::Batch* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::ReadBorrow::Position (read_borrow.hpp:119) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 26 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileBlock (step_compiler.cpp:3171) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2638) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileBlock (step_compiler.cpp:3169) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ChainRunner::AcceptTupleAt (step_vm.cpp:3120) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2637) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileBound (step_compiler.cpp:3808) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ChainFrame::Open (chain_frame.hpp:48) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:150) <- __libcpp_operator_new` | 22 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 20 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileBlock (step_compiler.cpp:3057) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2640) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileBlock::$_2::operator (step_compiler.cpp:3155) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::Parser::CheckDistinctBindings (parser.cpp:3436) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::ReadBorrow::Position (read_borrow.hpp:119) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2641) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2637) <- __libcpp_operator_new` | 12 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:149) <- __libcpp_operator_new` | 11 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 10 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 9 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2640) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2641) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::Parser::CheckDistinctBindings (parser.cpp:3435) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileBlock::$_2::operator (step_compiler.cpp:3155) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileBlock (step_compiler.cpp:3056) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:688) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::ReadBorrow::Position (read_borrow.hpp:119) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2637) <- __libcpp_operator_new` | 6 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2641) <- __libcpp_operator_new` | 4 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:148) <- __libcpp_operator_new` | 4 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 4 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2640) <- __libcpp_operator_new` | 4 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:146) <- __libcpp_operator_new` | 2 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::SendReady (kwp_session.cpp:441) <- __libcpp_operator_new` | 1 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:146) <- __libcpp_operator_new` | 1 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 195 B | kds_alloc_censu | 1 | 898 | 0.898 | 898 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 7 B | kds_alloc_censu | 1 | 800 | 0.800 | 800 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 11 B | kds_alloc_censu | 1 | 400 | 0.400 | 400 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 200 | 0.200 | 200 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 194 B | kds_alloc_censu | 1 | 91 | 0.091 | 91 | 0 | 1 |

## cores = 1, n = 10000, range201 (1000 statements, 1 sessions, table overflow 0)

| kind | site | size | thread name | threads | allocs | / stmt | freed same thread | freed other thread | stacks |
|---|---|---|---|---|---|---|---|---|---|
| frame | `kds::server::CommandDispatcher::DispatchAsync` | 1,552 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| frame | `kds::exec::ExecuteChain [ramp inlined]` | 1,304 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| frame | `kds::exec::ChainRunner::RunWalkStep [ramp inlined]` | 576 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| frame | `kds::exec::ChainRunner::RunStep [ramp inlined]` | 416 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| frame | `kds::exec::ChainRunner::Run [ramp inlined]` | 376 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| frame | `kds::server::CommandDispatcher::AwaitStatementWaits [ramp inlined]` | 352 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| frame | `kds::server::SelectRun::Execute [ramp inlined]` | 200 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| frame | `kds::server::CommandDispatcher::CompleteSelect [ramp inlined]` | 192 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::WireResultSink::EncodeProjectedRow (kwp_session.cpp:292) <- __libcpp_operator_new` | 36 B | kds_alloc_censu | 1 | 201,000 | 201.000 | 201000 | 0 | 1 |
| other | `kds::exec::StepPredicate* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 240 B | kds_alloc_censu | 1 | 2,000 | 2.000 | 2000 | 0 | 2 |
| other | `kds::exec::StepPredicate* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 120 B | kds_alloc_censu | 1 | 2,000 | 2.000 | 2000 | 0 | 2 |
| other | `kds::exec::ChainRunner::Run (step_vm.cpp:302) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 2,000 | 2.000 | 2000 | 0 | 2 |
| other | `kds::catalog::Schema::FindColumn (schema.cpp:52) <- __libcpp_operator_new` | 2 B | kds_alloc_censu | 1 | 2,000 | 2.000 | 2000 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 10 B | kds_alloc_censu | 1 | 1,600 | 1.600 | 1600 | 0 | 1 |
| other | `kds::server::WireResultSink::Emit (kwp_session.cpp:350) <- __libcpp_operator_new` | 9,216 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 7,246 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::WireResultSink::Seal (kwp_session.cpp:359) <- __libcpp_operator_new` | 7,238 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::WireResultSink::Emit (kwp_session.cpp:350) <- __libcpp_operator_new` | 4,608 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::CommandDispatcher::HandleSelect (command_dispatcher.cpp:13373) <- __libcpp_operator_new` | 2,448 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::WireResultSink::Emit (kwp_session.cpp:350) <- __libcpp_operator_new` | 2,304 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::WireResultSink::Emit (kwp_session.cpp:350) <- __libcpp_operator_new` | 1,152 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::BoolExpr* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 976 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::Condition* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 912 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileBound (step_compiler.cpp:3722) <- __libcpp_operator_new` | 704 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::WireResultSink::Emit (kwp_session.cpp:350) <- __libcpp_operator_new` | 576 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::BoolExpr* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 488 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::Condition* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 456 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:736) <- __libcpp_operator_new` | 312 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::WireResultSink::Emit (kwp_session.cpp:350) <- __libcpp_operator_new` | 288 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ChainRunner::Run (step_vm.cpp:303) <- __libcpp_operator_new` | 240 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::TcpServer::SubmitStatement (tcp_server.cpp:840) <- std::__ndk1::unique_ptr std::__ndk1::make_unique[abi:ne210000]` | 160 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::WireResultSink::Emit (kwp_session.cpp:350) <- __libcpp_operator_new` | 144 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ScanKernelTerm* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 128 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::DescribeFields (command_dispatcher.cpp:9595) <- __libcpp_operator_new` | 120 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2646) <- __libcpp_operator_new` | 96 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileBlock (step_compiler.cpp:3096) <- __libcpp_operator_new` | 72 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::WireResultSink::Emit (kwp_session.cpp:350) <- __libcpp_operator_new` | 72 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:153) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ScanKernelTerm* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::WireResultSink::EncodeProjectedRow (kwp_session.cpp:302) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2646) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::WireResultSink::Emit (kwp_session.cpp:350) <- __libcpp_operator_new` | 36 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ChainRunner::AcceptTupleAt (step_vm.cpp:3205) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:153) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::WireResultSink::Batch* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 26 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2646) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ChainRunner::AcceptTupleAt (step_vm.cpp:3120) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 20 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::DescribeStar (command_dispatcher.cpp:9643) <- __libcpp_operator_new` | 18 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:150) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::DescribeStar (command_dispatcher.cpp:9644) <- __libcpp_operator_new` | 12 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::DescribeStar (command_dispatcher.cpp:9645) <- __libcpp_operator_new` | 12 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 10 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 9 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::Parser::CheckDistinctBindings (parser.cpp:3435) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:149) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileBlock (step_compiler.cpp:3056) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:688) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ChainFrame::Open (chain_frame.hpp:48) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::ReadBorrow::Position (read_borrow.hpp:119) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:148) <- __libcpp_operator_new` | 4 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 4 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:146) <- __libcpp_operator_new` | 2 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileBound (step_compiler.cpp:4256) <- __libcpp_operator_new` | 2 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::SendReady (kwp_session.cpp:441) <- __libcpp_operator_new` | 1 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:146) <- __libcpp_operator_new` | 1 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 7 B | kds_alloc_censu | 1 | 800 | 0.800 | 800 | 0 | 1 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:650) <- __libcpp_operator_new` | 72 B | kds_alloc_censu | 1 | 511 | 0.511 | 511 | 0 | 1 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:719) <- __libcpp_operator_new` | 72 B | kds_alloc_censu | 1 | 511 | 0.511 | 511 | 0 | 1 |
| other | `kds::server::KwpSession::OnExecute (kwp_session.cpp:829) <- __libcpp_operator_new` | 72 B | kds_alloc_censu | 1 | 511 | 0.511 | 511 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 70 B | kds_alloc_censu | 1 | 511 | 0.511 | 511 | 0 | 1 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:719) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 1 | 489 | 0.489 | 489 | 0 | 1 |
| other | `kds::server::KwpSession::OnExecute (kwp_session.cpp:829) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 1 | 489 | 0.489 | 488 | 0 | 1 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:650) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 1 | 489 | 0.489 | 488 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 68 B | kds_alloc_censu | 1 | 421 | 0.421 | 421 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 11 B | kds_alloc_censu | 1 | 400 | 0.400 | 400 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 200 | 0.200 | 200 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 66 B | kds_alloc_censu | 1 | 27 | 0.027 | 27 | 0 | 1 |
| other | `kds::stats::PlanStats::Merge (plan_stats.cpp:481) <- __libcpp_operator_new` | 126,976 B | kds_alloc_censu | 1 | 20 | 0.020 | 20 | 0 | 1 |

## cores = 1, n = 1000, update1_group (1000 statements, 1 sessions, table overflow 0)

| kind | site | size | thread name | threads | allocs | / stmt | freed same thread | freed other thread | stacks |
|---|---|---|---|---|---|---|---|---|---|
| frame | `kds::server::CommandDispatcher::DispatchAsync` | 1,552 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::catalog::Schema::FindColumn (schema.cpp:52) <- __libcpp_operator_new` | 2 B | kds_alloc_censu | 1 | 4,000 | 4.000 | 4000 | 0 | 4 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 1 | 2,000 | 2.000 | 2000 | 0 | 2 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 1 | 2,000 | 2.000 | 2000 | 0 | 2 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 10 B | kds_alloc_censu | 1 | 1,600 | 1.600 | 1600 | 0 | 1 |
| other | `kds::parser::Condition* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 456 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:736) <- __libcpp_operator_new` | 312 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::CommandDispatcher::WriteWalk::WriteWalk (command_dispatcher.cpp:15895) <- __libcpp_operator_new` | 240 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::CommandDispatcher::UpdateParsed (command_dispatcher.cpp:16813) <- __libcpp_operator_new` | 240 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::TransactionManager::Begin (manager.cpp:146) <- make_unique` | 168 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::TcpServer::SubmitStatement (tcp_server.cpp:840) <- std::__ndk1::unique_ptr std::__ndk1::make_unique[abi:ne210000]` | 160 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::Assignment* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 128 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::StepPredicate* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 120 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileAssignments (step_compiler.cpp:2700) <- __libcpp_operator_new` | 104 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::CommandDispatcher::UpdateParsed (command_dispatcher.cpp:16776) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::UndoLog::LogUndoWrite (undo_log.cpp:55) <- __libcpp_operator_new` | 72 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::OneRelationScope (step_compiler.cpp:2796) <- __libcpp_operator_new` | 72 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::TrailEntry* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::UndoLog::LogUndoWrite (undo_log.cpp:52) <- __libcpp_operator_new` | 52 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnExecute (kwp_session.cpp:829) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 999 | 0 | 1 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:650) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 999 | 0 | 1 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:719) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::CommandDispatcher::UpdateParsed::$_6::operator (command_dispatcher.cpp:17149) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::CommandDispatcher::UpdateParsed::$_6::operator (command_dispatcher.cpp:17282) <- __libcpp_operator_new` | 44 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::InstanceVisibility::PublishCommit (instance_visibility.cpp:340) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 935 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 29 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 26 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::EncodeAssigned (row_codec.cpp:1032) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::CommandDispatcher::WriteWalk::Judge (command_dispatcher.cpp:15958) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::TransactionManager::NoteOverwrite (manager.cpp:241) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::CommandDispatcher::UpdateParsed (command_dispatcher.cpp:16777) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 13 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 9 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::ReadBorrow::Position (read_borrow.hpp:119) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileAssignments (step_compiler.cpp:2717) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ChainFrame::Open (chain_frame.hpp:48) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:688) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::CommandDispatcher::WriteWalk::WriteWalk (command_dispatcher.cpp:15894) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 4 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::SendReady (kwp_session.cpp:441) <- __libcpp_operator_new` | 1 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 7 B | kds_alloc_censu | 1 | 800 | 0.800 | 800 | 0 | 1 |
| other | `kds::wal::FileLogDevice::SyncTimed (file_log_device.cpp:767) <- __libcpp_operator_new` | 16 B | kds-wal-writer | 1 | 721 | 0.721 | 721 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 51 B | kds_alloc_censu | 1 | 457 | 0.457 | 457 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 50 B | kds_alloc_censu | 1 | 454 | 0.454 | 454 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 11 B | kds_alloc_censu | 1 | 400 | 0.400 | 400 | 0 | 1 |
| other | `kds::wal::FileLogDevice::SyncTimed (file_log_device.cpp:767) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 1 | 281 | 0.281 | 281 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 200 | 0.200 | 200 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 49 B | kds_alloc_censu | 1 | 75 | 0.075 | 75 | 0 | 1 |

## cores = 4, n = 0, idle (0 statements, 0 sessions, table overflow 0)

| kind | site | size | thread name | threads | allocs | / stmt | freed same thread | freed other thread | stacks |
|---|---|---|---|---|---|---|---|---|---|
| other | `kds::sched::Scheduler::RunReadyTasks::$_0::operator (scheduler.cpp:323) <- __libcpp_operator_new` | 4,096 B | kds_alloc_censu | 4 | 4 | 4.000 | 0 | 0 | 4 |
| other | `kds::sched::Scheduler::RunReadyTasks::$_0::operator (scheduler.cpp:323) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 4 | 4 | 4.000 | 0 | 0 | 4 |
| other | `kds::stats::PlanStats::Merge (plan_stats.cpp:481) <- __libcpp_operator_new` | 126,976 B | kds_alloc_censu | 1 | 2 | 2.000 | 2 | 0 | 1 |

## cores = 4, n = 1000, point (8000 statements, 8 sessions, table overflow 0)

| kind | site | size | thread name | threads | allocs | / stmt | freed same thread | freed other thread | stacks |
|---|---|---|---|---|---|---|---|---|---|
| frame | `kds::server::CommandDispatcher::DispatchAsync` | 1,552 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| frame | `kds::exec::ExecuteChain [ramp inlined]` | 1,304 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 7 |
| frame | `kds::exec::ChainRunner::RunStep [ramp inlined]` | 416 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 7 |
| frame | `kds::exec::ChainRunner::Run [ramp inlined]` | 376 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 7 |
| other | `kds::exec::StepPredicate* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 120 B | kds_alloc_censu | 4 | 16,000 | 2.000 | 16000 | 0 | 8 |
| other | `kds::exec::ChainRunner::Run (step_vm.cpp:302) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 16,000 | 2.000 | 16000 | 0 | 14 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 10 B | kds_alloc_censu | 4 | 12,800 | 1.600 | 12800 | 0 | 4 |
| other | `kds::server::CommandDispatcher::HandleSelect (command_dispatcher.cpp:13373) <- __libcpp_operator_new` | 2,448 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 7 |
| other | `kds::exec::CompileBound (step_compiler.cpp:3722) <- __libcpp_operator_new` | 704 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::parser::Condition* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 456 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 7 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:736) <- __libcpp_operator_new` | 312 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 7984 | 16 | 4 |
| other | `kds::exec::ChainRunner::Run (step_vm.cpp:303) <- __libcpp_operator_new` | 240 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 7 |
| other | `kds::server::TcpServer::SubmitStatement (tcp_server.cpp:840) <- std::__ndk1::unique_ptr std::__ndk1::make_unique[abi:ne210000]` | 160 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::DescribeFields (command_dispatcher.cpp:9595) <- __libcpp_operator_new` | 120 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 7 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2646) <- __libcpp_operator_new` | 96 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::exec::CompileBlock (step_compiler.cpp:3096) <- __libcpp_operator_new` | 72 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 7 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:153) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 7 |
| other | `kds::exec::ScanKernelTerm* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 7 |
| other | `kds::server::WireResultSink::EncodeProjectedRow (kwp_session.cpp:302) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::KwpSession::OnExecute (kwp_session.cpp:829) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 7976 | 16 | 4 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2646) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 46 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 7 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::WireResultSink::Seal (kwp_session.cpp:359) <- __libcpp_operator_new` | 38 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 7 |
| other | `kds::server::WireResultSink::Emit (kwp_session.cpp:350) <- __libcpp_operator_new` | 36 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::WireResultSink::EncodeProjectedRow (kwp_session.cpp:292) <- __libcpp_operator_new` | 36 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::WireResultSink::Batch* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 7 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:153) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 7 |
| other | `kds::exec::ChainRunner::AcceptTupleAt (step_vm.cpp:3205) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 26 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 7 |
| other | `kds::exec::ChainRunner::AcceptTupleAt (step_vm.cpp:3120) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2646) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 20 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 7 |
| other | `kds::server::DescribeStar (command_dispatcher.cpp:9643) <- __libcpp_operator_new` | 18 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 7 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:150) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 7 |
| other | `kds::server::DescribeStar (command_dispatcher.cpp:9644) <- __libcpp_operator_new` | 12 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 7 |
| other | `kds::server::DescribeStar (command_dispatcher.cpp:9645) <- __libcpp_operator_new` | 12 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 7 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 10 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 7 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 9 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 7 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::exec::ChainFrame::Open (chain_frame.hpp:48) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 7 |
| other | `kds::parser::Parser::CheckDistinctBindings (parser.cpp:3435) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 7 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:149) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 7 |
| other | `kds::server::ReadBorrow::Position (read_borrow.hpp:119) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 7 |
| other | `kds::exec::CompileBlock (step_compiler.cpp:3056) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 7 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:688) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 4 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 7 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:148) <- __libcpp_operator_new` | 4 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 7 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:146) <- __libcpp_operator_new` | 2 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 7 |
| other | `kds::exec::CompileBound (step_compiler.cpp:4256) <- __libcpp_operator_new` | 2 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 7 |
| other | `kds::catalog::Schema::FindColumn (schema.cpp:52) <- __libcpp_operator_new` | 2 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:146) <- __libcpp_operator_new` | 1 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 7 |
| other | `kds::server::KwpSession::SendReady (kwp_session.cpp:441) <- __libcpp_operator_new` | 1 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 7 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:650) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 7,973 | 0.997 | 7949 | 16 | 4 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:719) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 7,973 | 0.997 | 7957 | 16 | 4 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 7 B | kds_alloc_censu | 4 | 6,400 | 0.800 | 6400 | 0 | 7 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 4,008 | 0.501 | 4008 | 0 | 4 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 47 B | kds_alloc_censu | 4 | 3,585 | 0.448 | 3585 | 0 | 4 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 11 B | kds_alloc_censu | 4 | 3,200 | 0.400 | 3200 | 0 | 4 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 4 | 2,822 | 0.353 | 1859 | 963 | 4 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 1,600 | 0.200 | 1600 | 0 | 7 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 4 | 963 | 0.120 | 233 | 730 | 4 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 160 B | kds_alloc_censu | 4 | 500 | 0.062 | 137 | 363 | 4 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 46 B | kds_alloc_censu | 4 | 380 | 0.048 | 380 | 0 | 4 |

## cores = 4, n = 1000, insert1 (8000 statements, 8 sessions, table overflow 0)

| kind | site | size | thread name | threads | allocs | / stmt | freed same thread | freed other thread | stacks |
|---|---|---|---|---|---|---|---|---|---|
| frame | `kds::server::CommandDispatcher::DispatchAsync` | 1,552 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 4 | 16,000 | 2.000 | 16000 | 0 | 8 |
| other | `kds::catalog::Schema::FindColumn (schema.cpp:52) <- __libcpp_operator_new` | 2 B | kds_alloc_censu | 4 | 16,000 | 2.000 | 16000 | 0 | 8 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 10 B | kds_alloc_censu | 4 | 12,800 | 1.600 | 12800 | 0 | 4 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 4 | 11,379 | 1.422 | 11197 | 182 | 8 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:736) <- __libcpp_operator_new` | 312 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 7977 | 23 | 4 |
| other | `kds::server::NormalizeInsertRows (command_dispatcher.cpp:8072) <- __libcpp_operator_new` | 240 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::txn::TransactionManager::Begin (manager.cpp:146) <- make_unique` | 168 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::TcpServer::SubmitStatement (tcp_server.cpp:840) <- std::__ndk1::unique_ptr std::__ndk1::make_unique[abi:ne210000]` | 160 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::parser::AstValue* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 160 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::catalog::LogCatRow (catalog.cpp:283) <- __libcpp_operator_new` | 128 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::parser::AstValue* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::txn::TrailEntry* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::parser::IndexColumnRef* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::txn::UndoLog::LogUndoWrite (undo_log.cpp:55) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::parser::Parser::ParseDeclaredColumnList (parser.cpp:2095) <- (shared library)` | 48 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::CommandDispatcher::InsertParsed (command_dispatcher.cpp:10525) <- (shared library)` | 48 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::KwpSession::OnStatementComplete (kwp_session.cpp:924) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::parser::Parser::ParseDeclaredColumnList (parser.cpp:2125) <- (shared library)` | 48 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::CommandDispatcher::InsertOneRow::$_4::operator (command_dispatcher.cpp:11281) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::NormalizeInsertRows (command_dispatcher.cpp:8072) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::storage::PageRef* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 16 |
| other | `kds::txn::InstanceVisibility::PublishCommit (instance_visibility.cpp:340) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 1546 | 1641 | 4 |
| other | `kds::parser::IndexColumnRef* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::txn::UndoLog::LogUndoWrite (undo_log.cpp:52) <- __libcpp_operator_new` | 28 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::NormalizeInsertRows (command_dispatcher.cpp:8072) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::parser::Parser::ParseInsert (parser.cpp:2751) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::EncodeRow (row_codec.cpp:981) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 9 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::ReadBorrow::Position (read_borrow.hpp:119) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:688) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 4 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::KwpSession::SendReady (kwp_session.cpp:441) <- __libcpp_operator_new` | 1 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::CommandDispatcher::LogInsert (command_dispatcher.cpp:9322) <- __libcpp_operator_new` | 44 B | kds_alloc_censu | 4 | 7,947 | 0.993 | 7947 | 0 | 8 |
| other | `kds::server::KwpSession::OnExecute (kwp_session.cpp:829) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 4 | 7,920 | 0.990 | 7892 | 20 | 4 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:650) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 4 | 7,920 | 0.990 | 7892 | 20 | 4 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:719) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 4 | 7,920 | 0.990 | 7900 | 20 | 4 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 57 B | kds_alloc_censu | 4 | 7,200 | 0.900 | 7200 | 0 | 4 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 7 B | kds_alloc_censu | 4 | 6,400 | 0.800 | 6400 | 0 | 8 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 92 B | kds_alloc_censu | 4 | 3,534 | 0.442 | 3534 | 0 | 8 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 62 B | kds_alloc_censu | 4 | 3,534 | 0.442 | 3534 | 0 | 8 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 46 B | kds_alloc_censu | 4 | 3,534 | 0.442 | 3534 | 0 | 8 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 94 B | kds_alloc_censu | 4 | 3,437 | 0.430 | 3437 | 0 | 8 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 63 B | kds_alloc_censu | 4 | 3,437 | 0.430 | 3437 | 0 | 8 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 47 B | kds_alloc_censu | 4 | 3,437 | 0.430 | 3437 | 0 | 8 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 4 | 3,379 | 0.422 | 2256 | 1123 | 8 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 11 B | kds_alloc_censu | 4 | 3,200 | 0.400 | 3200 | 0 | 4 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 1,600 | 0.200 | 1600 | 0 | 7 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 160 B | kds_alloc_censu | 4 | 1,222 | 0.153 | 388 | 834 | 8 |
| other | `kds::btree::CollectKeyed (btree.cpp:769) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 4 | 1,162 | 0.145 | 1162 | 0 | 4 |
| other | `kds::wal::FileLogDevice::SyncTimed (file_log_device.cpp:767) <- __libcpp_operator_new` | 16 B | kds-wal-writer | 1 | 1,105 | 0.138 | 1105 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 55 B | kds_alloc_censu | 4 | 720 | 0.090 | 720 | 0 | 4 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 96 B | kds_alloc_censu | 4 | 636 | 0.080 | 636 | 0 | 6 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 4 | 636 | 0.080 | 636 | 0 | 6 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 636 | 0.080 | 636 | 0 | 6 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 320 B | kds_alloc_censu | 4 | 608 | 0.076 | 161 | 447 | 8 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 90 B | kds_alloc_censu | 4 | 393 | 0.049 | 393 | 0 | 8 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 61 B | kds_alloc_censu | 4 | 393 | 0.049 | 393 | 0 | 8 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 45 B | kds_alloc_censu | 4 | 393 | 0.049 | 393 | 0 | 8 |

## cores = 4, n = 1000, named (752 statements, 8 sessions, table overflow 0)

| kind | site | size | thread name | threads | allocs | / stmt | freed same thread | freed other thread | stacks |
|---|---|---|---|---|---|---|---|---|---|
| frame | `kds::server::CommandDispatcher::DispatchAsync` | 1,552 B | kds_alloc_censu | 4 | 752 | 1.000 | 752 | 0 | 7 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 4 | 1,504 | 2.000 | 1504 | 0 | 8 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 4 | 1,174 | 1.561 | 1159 | 15 | 8 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 9 B | kds_alloc_censu | 4 | 1,104 | 1.468 | 1104 | 0 | 4 |
| other | `kds::parser::AstValue* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 320 B | kds_alloc_censu | 4 | 752 | 1.000 | 752 | 0 | 8 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:736) <- __libcpp_operator_new` | 312 B | kds_alloc_censu | 4 | 752 | 1.000 | 741 | 11 | 4 |
| other | `kds::txn::TransactionManager::Begin (manager.cpp:146) <- make_unique` | 168 B | kds_alloc_censu | 4 | 752 | 1.000 | 752 | 0 | 8 |
| other | `kds::server::TcpServer::SubmitStatement (tcp_server.cpp:840) <- std::__ndk1::unique_ptr std::__ndk1::make_unique[abi:ne210000]` | 160 B | kds_alloc_censu | 4 | 752 | 1.000 | 752 | 0 | 7 |
| other | `kds::parser::AstValue* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 160 B | kds_alloc_censu | 4 | 752 | 1.000 | 752 | 0 | 8 |
| other | `kds::server::CommandDispatcher::InsertOneRow (command_dispatcher.cpp:11130) <- __libcpp_operator_new` | 160 B | kds_alloc_censu | 4 | 752 | 1.000 | 752 | 0 | 8 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 4 | 752 | 1.000 | 752 | 0 | 4 |
| other | `kds::parser::AstValue* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 4 | 752 | 1.000 | 752 | 0 | 8 |
| other | `kds::txn::TrailEntry* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 4 | 752 | 1.000 | 752 | 0 | 8 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:650) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 752 | 1.000 | 733 | 11 | 4 |
| other | `kds::txn::UndoLog::LogUndoWrite (undo_log.cpp:55) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 752 | 1.000 | 752 | 0 | 4 |
| other | `kds::server::CommandDispatcher::InsertOneRow::$_4::operator (command_dispatcher.cpp:11281) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 752 | 1.000 | 752 | 0 | 8 |
| other | `kds::server::KwpSession::OnStatementComplete (kwp_session.cpp:924) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 752 | 1.000 | 752 | 0 | 8 |
| other | `kds::server::KwpSession::OnExecute (kwp_session.cpp:829) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 752 | 1.000 | 733 | 11 | 4 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:719) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 752 | 1.000 | 741 | 11 | 4 |
| other | `kds::storage::PageRef* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 4 | 752 | 1.000 | 752 | 0 | 9 |
| other | `kds::txn::InstanceVisibility::PublishCommit (instance_visibility.cpp:340) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 4 | 752 | 1.000 | 68 | 23 | 4 |
| other | `kds::txn::UndoLog::LogUndoWrite (undo_log.cpp:52) <- __libcpp_operator_new` | 28 B | kds_alloc_censu | 4 | 752 | 1.000 | 752 | 0 | 4 |
| other | `kds::exec::EncodeRow (row_codec.cpp:981) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 4 | 752 | 1.000 | 752 | 0 | 8 |
| other | `kds::parser::Parser::ParseInsert (parser.cpp:2751) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 4 | 752 | 1.000 | 752 | 0 | 8 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 4 | 752 | 1.000 | 752 | 0 | 4 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 9 B | kds_alloc_censu | 4 | 752 | 1.000 | 752 | 0 | 8 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 752 | 1.000 | 752 | 0 | 4 |
| other | `kds::server::ReadBorrow::Position (read_borrow.hpp:119) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 752 | 1.000 | 752 | 0 | 8 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:688) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 752 | 1.000 | 752 | 0 | 4 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 4 B | kds_alloc_censu | 4 | 752 | 1.000 | 752 | 0 | 8 |
| other | `kds::server::KwpSession::SendReady (kwp_session.cpp:441) <- __libcpp_operator_new` | 1 B | kds_alloc_censu | 4 | 752 | 1.000 | 752 | 0 | 8 |
| other | `kds::server::CommandDispatcher::LogInsert (command_dispatcher.cpp:9322) <- __libcpp_operator_new` | 44 B | kds_alloc_censu | 4 | 749 | 0.996 | 749 | 0 | 8 |
| other | `kds::server::CommandDispatcher::InsertParsed (command_dispatcher.cpp:10525) <- (shared library)` | 48 B | kds_alloc_censu | 4 | 748 | 0.995 | 748 | 0 | 8 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 6 B | kds_alloc_censu | 4 | 552 | 0.734 | 552 | 0 | 8 |
| other | `kds::btree::CollectKeyed (btree.cpp:769) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 498 | 0.662 | 498 | 0 | 1 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 4 | 422 | 0.561 | 341 | 81 | 8 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 10 B | kds_alloc_censu | 3 | 400 | 0.532 | 400 | 0 | 3 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 50 B | kds_alloc_censu | 4 | 388 | 0.516 | 388 | 0 | 4 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 92 B | kds_alloc_censu | 4 | 357 | 0.475 | 357 | 0 | 8 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 62 B | kds_alloc_censu | 4 | 357 | 0.475 | 357 | 0 | 8 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 46 B | kds_alloc_censu | 4 | 357 | 0.475 | 357 | 0 | 8 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 49 B | kds_alloc_censu | 4 | 330 | 0.439 | 330 | 0 | 4 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 90 B | kds_alloc_censu | 4 | 241 | 0.320 | 241 | 0 | 8 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 61 B | kds_alloc_censu | 4 | 241 | 0.320 | 241 | 0 | 8 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 45 B | kds_alloc_censu | 4 | 241 | 0.320 | 241 | 0 | 8 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 7 B | kds_alloc_censu | 3 | 200 | 0.266 | 200 | 0 | 4 |
| other | `kds::wal::FileLogDevice::SyncTimed (file_log_device.cpp:767) <- __libcpp_operator_new` | 16 B | kds-wal-writer | 1 | 103 | 0.137 | 103 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 94 B | kds_alloc_censu | 4 | 95 | 0.126 | 95 | 0 | 8 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 63 B | kds_alloc_censu | 4 | 95 | 0.126 | 95 | 0 | 8 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 47 B | kds_alloc_censu | 4 | 95 | 0.126 | 95 | 0 | 8 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 160 B | kds_alloc_censu | 4 | 86 | 0.114 | 17 | 69 | 8 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 88 B | kds_alloc_censu | 4 | 53 | 0.070 | 53 | 0 | 8 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 60 B | kds_alloc_censu | 4 | 53 | 0.070 | 53 | 0 | 8 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 44 B | kds_alloc_censu | 4 | 53 | 0.070 | 53 | 0 | 8 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 30 | 0.040 | 30 | 0 | 4 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 320 B | kds_alloc_censu | 4 | 28 | 0.037 | 8 | 20 | 8 |

## cores = 4, n = 1000, ixinsert (8000 statements, 8 sessions, table overflow 0)

| kind | site | size | thread name | threads | allocs | / stmt | freed same thread | freed other thread | stacks |
|---|---|---|---|---|---|---|---|---|---|
| frame | `kds::server::CommandDispatcher::DispatchAsync` | 1,552 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 7 |
| frame | `kds::wal::Checkpointer::WriteOffReactor [ramp inlined]` | 312 B | kds_alloc_censu | 4 | 245 | 0.031 | 245 | 0 | 8 |
| frame | `kds::wal::Checkpointer::ParkOnLog [ramp inlined]` | 280 B | kds_alloc_censu | 4 | 237 | 0.030 | 237 | 0 | 16 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 4 | 16,000 | 2.000 | 16000 | 0 | 8 |
| other | `kds::storage::PageRef* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 4 | 16,000 | 2.000 | 16000 | 0 | 23 |
| other | `kds::catalog::Schema::FindColumn (schema.cpp:52) <- __libcpp_operator_new` | 2 B | kds_alloc_censu | 4 | 16,000 | 2.000 | 16000 | 0 | 7 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 10 B | kds_alloc_censu | 4 | 12,800 | 1.600 | 12800 | 0 | 4 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 4 | 11,140 | 1.393 | 10998 | 142 | 8 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:736) <- __libcpp_operator_new` | 312 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 7987 | 13 | 4 |
| other | `kds::server::NormalizeInsertRows (command_dispatcher.cpp:8072) <- __libcpp_operator_new` | 240 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 7 |
| other | `kds::txn::TransactionManager::Begin (manager.cpp:146) <- make_unique` | 168 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 7 |
| other | `kds::server::TcpServer::SubmitStatement (tcp_server.cpp:840) <- std::__ndk1::unique_ptr std::__ndk1::make_unique[abi:ne210000]` | 160 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 7 |
| other | `kds::parser::AstValue* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 160 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 7 |
| other | `kds::catalog::LogCatRow (catalog.cpp:283) <- __libcpp_operator_new` | 128 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 7 |
| other | `kds::parser::AstValue* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 7 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::txn::TrailEntry* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 7 |
| other | `kds::parser::IndexColumnRef* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 57 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::KwpSession::OnExecute (kwp_session.cpp:829) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 7979 | 13 | 4 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:650) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 7979 | 13 | 4 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:719) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 7987 | 13 | 4 |
| other | `kds::txn::UndoLog::LogUndoWrite (undo_log.cpp:55) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::parser::Parser::ParseDeclaredColumnList (parser.cpp:2095) <- (shared library)` | 48 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::CommandDispatcher::InsertParsed (command_dispatcher.cpp:10525) <- (shared library)` | 48 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 7 |
| other | `kds::server::KwpSession::OnStatementComplete (kwp_session.cpp:924) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 7 |
| other | `kds::parser::Parser::ParseDeclaredColumnList (parser.cpp:2125) <- (shared library)` | 48 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::CommandDispatcher::InsertOneRow::$_4::operator (command_dispatcher.cpp:11281) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 7 |
| other | `kds::server::NormalizeInsertRows (command_dispatcher.cpp:8072) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 7 |
| other | `kds::txn::InstanceVisibility::PublishCommit (instance_visibility.cpp:340) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 529 | 3143 | 4 |
| other | `kds::parser::IndexColumnRef* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::txn::UndoLog::LogUndoWrite (undo_log.cpp:52) <- __libcpp_operator_new` | 28 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::NormalizeInsertRows (command_dispatcher.cpp:8072) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 7 |
| other | `kds::parser::Parser::ParseInsert (parser.cpp:2751) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 7 |
| other | `kds::exec::EncodeRow (row_codec.cpp:981) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 7 |
| other | `kds::exec::AppendIndexEntry (index_maintain.cpp:255) <- __libcpp_operator_new` | 17 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 9 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 7 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::ReadBorrow::Position (read_borrow.hpp:119) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 7 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:688) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 4 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 7 |
| other | `kds::server::KwpSession::SendReady (kwp_session.cpp:441) <- __libcpp_operator_new` | 1 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 7 |
| other | `kds::server::CommandDispatcher::LogIndexWrite (command_dispatcher.cpp:9178) <- __libcpp_operator_new` | 21 B | kds_alloc_censu | 4 | 7,972 | 0.997 | 7972 | 0 | 4 |
| other | `kds::server::CommandDispatcher::LogInsert (command_dispatcher.cpp:9322) <- __libcpp_operator_new` | 44 B | kds_alloc_censu | 4 | 7,945 | 0.993 | 7945 | 0 | 7 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 7 B | kds_alloc_censu | 4 | 6,400 | 0.800 | 6400 | 0 | 7 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 92 B | kds_alloc_censu | 4 | 3,532 | 0.442 | 3532 | 0 | 7 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 62 B | kds_alloc_censu | 4 | 3,532 | 0.442 | 3532 | 0 | 7 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 46 B | kds_alloc_censu | 4 | 3,532 | 0.442 | 3532 | 0 | 7 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 94 B | kds_alloc_censu | 4 | 3,436 | 0.429 | 3436 | 0 | 7 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 63 B | kds_alloc_censu | 4 | 3,436 | 0.429 | 3436 | 0 | 7 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 47 B | kds_alloc_censu | 4 | 3,436 | 0.429 | 3436 | 0 | 7 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 11 B | kds_alloc_censu | 4 | 3,200 | 0.400 | 3200 | 0 | 4 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 4 | 3,140 | 0.393 | 2373 | 767 | 8 |
| other | `kds::btree::CollectKeyed (btree.cpp:769) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 4 | 2,158 | 0.270 | 2158 | 0 | 4 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 1,600 | 0.200 | 1600 | 0 | 7 |
| other | `kds::wal::FileLogDevice::SyncTimed (file_log_device.cpp:767) <- __libcpp_operator_new` | 16 B | kds-wal-writer | 1 | 1,258 | 0.157 | 1258 | 0 | 1 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 160 B | kds_alloc_censu | 4 | 869 | 0.109 | 212 | 657 | 8 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 96 B | kds_alloc_censu | 4 | 637 | 0.080 | 637 | 0 | 7 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 4 | 637 | 0.080 | 637 | 0 | 7 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 637 | 0.080 | 637 | 0 | 7 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 320 B | kds_alloc_censu | 4 | 530 | 0.066 | 143 | 387 | 8 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 90 B | kds_alloc_censu | 4 | 395 | 0.049 | 395 | 0 | 7 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 61 B | kds_alloc_censu | 4 | 395 | 0.049 | 395 | 0 | 7 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 45 B | kds_alloc_censu | 4 | 395 | 0.049 | 395 | 0 | 7 |
| other | `kds::storage::DevicePageStore::WriteBack (device_page_store.cpp:2359) <- __libcpp_operator_new` | 128 B | kds_alloc_censu | 4 | 267 | 0.033 | 267 | 0 | 4 |
| other | `kds::storage::DevicePageStore::StageWriteBack (device_page_store.cpp:2431) <- __libcpp_operator_new` | 120 B | kds_alloc_censu | 4 | 245 | 0.031 | 245 | 0 | 4 |
| other | `kds::storage::PageStoreCheckpointTarget::StageWrite (page_store_checkpoint_target.hpp:58) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 4 | 245 | 0.031 | 245 | 0 | 4 |
| other | `kds::storage::DevicePageStore::WriteBack (device_page_store.cpp:2242) <- __libcpp_operator_new` | 8,192 B | kds_alloc_censu | 4 | 202 | 0.025 | 202 | 0 | 4 |

## cores = 4, n = 1000, update1 (8000 statements, 8 sessions, table overflow 0)

| kind | site | size | thread name | threads | allocs | / stmt | freed same thread | freed other thread | stacks |
|---|---|---|---|---|---|---|---|---|---|
| frame | `kds::server::CommandDispatcher::DispatchAsync` | 1,552 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| frame | `kds::wal::Checkpointer::WriteOffReactor [ramp inlined]` | 312 B | kds_alloc_censu | 4 | 235 | 0.029 | 235 | 0 | 8 |
| frame | `kds::wal::Checkpointer::ParkOnLog [ramp inlined]` | 280 B | kds_alloc_censu | 4 | 228 | 0.029 | 228 | 0 | 16 |
| other | `kds::catalog::Schema::FindColumn (schema.cpp:52) <- __libcpp_operator_new` | 2 B | kds_alloc_censu | 4 | 32,000 | 4.000 | 32000 | 0 | 24 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 4 | 16,000 | 2.000 | 16000 | 0 | 8 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 10 B | kds_alloc_censu | 4 | 12,800 | 1.600 | 12800 | 0 | 4 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 4 | 10,115 | 1.264 | 9479 | 636 | 8 |
| other | `kds::parser::Condition* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 456 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:736) <- __libcpp_operator_new` | 312 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 7983 | 17 | 4 |
| other | `kds::server::CommandDispatcher::UpdateParsed (command_dispatcher.cpp:16813) <- __libcpp_operator_new` | 240 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::CommandDispatcher::WriteWalk::WriteWalk (command_dispatcher.cpp:15895) <- __libcpp_operator_new` | 240 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::txn::TransactionManager::Begin (manager.cpp:146) <- make_unique` | 168 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::TcpServer::SubmitStatement (tcp_server.cpp:840) <- std::__ndk1::unique_ptr std::__ndk1::make_unique[abi:ne210000]` | 160 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::parser::Assignment* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 128 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::exec::StepPredicate* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 120 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::exec::CompileAssignments (step_compiler.cpp:2700) <- __libcpp_operator_new` | 104 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::CommandDispatcher::UpdateParsed (command_dispatcher.cpp:16776) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::txn::UndoLog::LogUndoWrite (undo_log.cpp:55) <- __libcpp_operator_new` | 72 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::exec::OneRelationScope (step_compiler.cpp:2796) <- __libcpp_operator_new` | 72 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::txn::TrailEntry* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::txn::UndoLog::LogUndoWrite (undo_log.cpp:52) <- __libcpp_operator_new` | 52 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::CommandDispatcher::UpdateParsed::$_6::operator (command_dispatcher.cpp:17149) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::CommandDispatcher::UpdateParsed::$_6::operator (command_dispatcher.cpp:17282) <- __libcpp_operator_new` | 44 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::txn::InstanceVisibility::PublishCommit (instance_visibility.cpp:340) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 483 | 4135 | 4 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 29 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 26 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::EncodeAssigned (row_codec.cpp:1032) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::CommandDispatcher::WriteWalk::Judge (command_dispatcher.cpp:15958) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::txn::TransactionManager::NoteOverwrite (manager.cpp:241) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::CommandDispatcher::UpdateParsed (command_dispatcher.cpp:16777) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 13 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 9 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::exec::ChainFrame::Open (chain_frame.hpp:48) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::CompileAssignments (step_compiler.cpp:2717) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::CommandDispatcher::WriteWalk::WriteWalk (command_dispatcher.cpp:15894) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::ReadBorrow::Position (read_borrow.hpp:119) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:688) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 4 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::KwpSession::SendReady (kwp_session.cpp:441) <- __libcpp_operator_new` | 1 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::KwpSession::OnExecute (kwp_session.cpp:829) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 4 | 7,195 | 0.899 | 7175 | 12 | 4 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:650) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 4 | 7,195 | 0.899 | 7175 | 12 | 4 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:719) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 4 | 7,195 | 0.899 | 7183 | 12 | 4 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 7 B | kds_alloc_censu | 4 | 6,400 | 0.800 | 6400 | 0 | 8 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 54 B | kds_alloc_censu | 4 | 3,601 | 0.450 | 3601 | 0 | 4 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 55 B | kds_alloc_censu | 4 | 3,594 | 0.449 | 3594 | 0 | 4 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 11 B | kds_alloc_censu | 4 | 3,200 | 0.400 | 3200 | 0 | 4 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 4 | 2,115 | 0.264 | 1671 | 444 | 8 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 1,600 | 0.200 | 1600 | 0 | 7 |
| other | `kds::wal::FileLogDevice::SyncTimed (file_log_device.cpp:767) <- __libcpp_operator_new` | 16 B | kds-wal-writer | 1 | 1,301 | 0.163 | 1301 | 0 | 1 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:650) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 805 | 0.101 | 800 | 5 | 4 |
| other | `kds::server::KwpSession::OnExecute (kwp_session.cpp:829) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 805 | 0.101 | 800 | 5 | 4 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:719) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 805 | 0.101 | 800 | 5 | 4 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 160 B | kds_alloc_censu | 4 | 768 | 0.096 | 205 | 563 | 8 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 53 B | kds_alloc_censu | 4 | 703 | 0.088 | 703 | 0 | 4 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 320 B | kds_alloc_censu | 4 | 370 | 0.046 | 83 | 287 | 8 |
| other | `kds::storage::DevicePageStore::StageWriteBack (device_page_store.cpp:2431) <- __libcpp_operator_new` | 120 B | kds_alloc_censu | 4 | 235 | 0.029 | 235 | 0 | 4 |
| other | `kds::storage::PageStoreCheckpointTarget::StageWrite (page_store_checkpoint_target.hpp:58) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 4 | 235 | 0.029 | 235 | 0 | 4 |
| other | `kds::storage::DevicePageStore::WriteBack (device_page_store.cpp:2359) <- __libcpp_operator_new` | 128 B | kds_alloc_censu | 4 | 172 | 0.021 | 172 | 0 | 4 |

## cores = 4, n = 1000, named_point (8000 statements, 8 sessions, table overflow 0)

| kind | site | size | thread name | threads | allocs | / stmt | freed same thread | freed other thread | stacks |
|---|---|---|---|---|---|---|---|---|---|
| frame | `kds::server::CommandDispatcher::DispatchAsync` | 1,552 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| frame | `kds::exec::ExecuteChain [ramp inlined]` | 1,304 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| frame | `kds::exec::ChainRunner::RunStep [ramp inlined]` | 416 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| frame | `kds::exec::ChainRunner::Run [ramp inlined]` | 376 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::ChainRunner::Run (step_vm.cpp:302) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 16,000 | 2.000 | 16000 | 0 | 16 |
| other | `kds::server::CommandDispatcher::HandleSelect (command_dispatcher.cpp:13373) <- __libcpp_operator_new` | 2,448 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::parser::SelectStmt::SelectStmt (ast.hpp:782) <- __libcpp_operator_new` | 456 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:736) <- __libcpp_operator_new` | 312 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 7977 | 23 | 4 |
| other | `kds::exec::ChainRunner::Run (step_vm.cpp:303) <- __libcpp_operator_new` | 240 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::parser::Bind (kept_parse.cpp:256) <- __libcpp_operator_new` | 176 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 7977 | 23 | 4 |
| other | `kds::server::TcpServer::SubmitStatement (tcp_server.cpp:840) <- std::__ndk1::unique_ptr std::__ndk1::make_unique[abi:ne210000]` | 160 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::Step::Step (step_chain.hpp:677) <- __libcpp_operator_new` | 120 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 7977 | 16 | 8 |
| other | `kds::server::DescribeFields (command_dispatcher.cpp:9595) <- __libcpp_operator_new` | 120 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:714) <- __libcpp_operator_new` | 88 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 7977 | 23 | 4 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:153) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::ScanKernelTerm* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:714) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 7977 | 23 | 4 |
| other | `kds::server::WireResultSink::EncodeProjectedRow (kwp_session.cpp:302) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 46 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::WireResultSink::Seal (kwp_session.cpp:359) <- __libcpp_operator_new` | 38 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::WireResultSink::Emit (kwp_session.cpp:350) <- __libcpp_operator_new` | 36 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::WireResultSink::EncodeProjectedRow (kwp_session.cpp:292) <- __libcpp_operator_new` | 36 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::WireResultSink::Batch* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:153) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:714) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::exec::ChainRunner::AcceptTupleAt (step_vm.cpp:3205) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::wire::DecodeBindParams (row_codec.cpp:486) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 26 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::parser::Bind (kept_parse.cpp:258) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 7977 | 23 | 4 |
| other | `kds::parser::Bind (kept_parse.cpp:275) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 7977 | 23 | 4 |
| other | `kds::exec::ChainRunner::AcceptTupleAt (step_vm.cpp:3120) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 20 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::DescribeStar (command_dispatcher.cpp:9643) <- __libcpp_operator_new` | 18 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:150) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::DescribeStar (command_dispatcher.cpp:9644) <- __libcpp_operator_new` | 12 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::DescribeStar (command_dispatcher.cpp:9645) <- __libcpp_operator_new` | 12 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 10 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 9 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::parser::KeptParse::Fill (kept_parse.cpp:242) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::ChainFrame::Open (chain_frame.hpp:48) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:149) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::ReadBorrow::Position (read_borrow.hpp:119) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 4 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:148) <- __libcpp_operator_new` | 4 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::Step::Step (step_chain.hpp:677) <- __libcpp_operator_new` | 2 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 7977 | 16 | 8 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:146) <- __libcpp_operator_new` | 2 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::parser::Bind (kept_parse.cpp:260) <- __libcpp_operator_new` | 1 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::KwpSession::SendReady (kwp_session.cpp:441) <- __libcpp_operator_new` | 1 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:146) <- __libcpp_operator_new` | 1 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::StepChain::StepChain (step_chain.hpp:1080) <- __libcpp_operator_new` | 704 B | kds_alloc_censu | 4 | 7,977 | 0.997 | 7977 | 0 | 8 |
| other | `kds::exec::StepChain::StepChain (step_chain.hpp:1080) <- __libcpp_operator_new` | 72 B | kds_alloc_censu | 4 | 7,977 | 0.997 | 7977 | 0 | 8 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 51 B | kds_alloc_censu | 4 | 6,400 | 0.800 | 6400 | 0 | 4 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 10 B | kds_alloc_censu | 4 | 6,400 | 0.800 | 6400 | 0 | 4 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 7 B | kds_alloc_censu | 4 | 6,400 | 0.800 | 6400 | 0 | 8 |
| other | `kds::server::KwpSession::OnExecute (kwp_session.cpp:829) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 4 | 4,008 | 0.501 | 3992 | 13 | 4 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:718) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 4 | 4,008 | 0.501 | 3995 | 13 | 4 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:718) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 3,992 | 0.499 | 3982 | 10 | 4 |
| other | `kds::server::KwpSession::OnExecute (kwp_session.cpp:829) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 3,992 | 0.499 | 3977 | 10 | 4 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 4 | 3,780 | 0.472 | 2710 | 1070 | 4 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 52 B | kds_alloc_censu | 4 | 1,600 | 0.200 | 1600 | 0 | 4 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 11 B | kds_alloc_censu | 4 | 1,600 | 0.200 | 1600 | 0 | 4 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 1,600 | 0.200 | 1600 | 0 | 7 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 4 | 1,070 | 0.134 | 255 | 815 | 4 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 160 B | kds_alloc_censu | 4 | 387 | 0.048 | 93 | 294 | 4 |

## cores = 4, n = 1000, join_point (8000 statements, 8 sessions, table overflow 0)

| kind | site | size | thread name | threads | allocs | / stmt | freed same thread | freed other thread | stacks |
|---|---|---|---|---|---|---|---|---|---|
| frame | `kds::server::CommandDispatcher::DispatchAsync` | 1,552 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| frame | `kds::exec::ExecuteChain [ramp inlined]` | 1,304 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| frame | `kds::exec::ChainRunner::RunStep [ramp inlined]` | 416 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| frame | `kds::exec::ChainRunner::Run [ramp inlined]` | 376 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::catalog::Schema::FindColumn (schema.cpp:52) <- __libcpp_operator_new` | 2 B | kds_alloc_censu | 4 | 64,000 | 8.000 | 64000 | 0 | 16 |
| other | `kds::exec::StepPredicate* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 120 B | kds_alloc_censu | 4 | 32,000 | 4.000 | 32000 | 0 | 8 |
| other | `kds::exec::CompileBound (step_compiler.cpp:3808) <- __libcpp_operator_new` | 6 B | kds_alloc_censu | 4 | 32,000 | 4.000 | 32000 | 0 | 8 |
| other | `kds::exec::CompileBound (step_compiler.cpp:3732) <- (shared library)` | 48 B | kds_alloc_censu | 4 | 24,000 | 3.000 | 24000 | 0 | 4 |
| other | `kds::exec::CompileBound (step_compiler.cpp:4256) <- __libcpp_operator_new` | 2 B | kds_alloc_censu | 4 | 24,000 | 3.000 | 24000 | 0 | 4 |
| other | `kds::exec::ChainRunner::Run (step_vm.cpp:302) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 4 | 16,000 | 2.000 | 16000 | 0 | 16 |
| other | `kds::exec::ChainRunner::Run (step_vm.cpp:302) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 4 | 16,000 | 2.000 | 16000 | 0 | 16 |
| other | `kds::exec::CompileBound (step_compiler.cpp:3808) <- __libcpp_operator_new` | 12 B | kds_alloc_censu | 4 | 16,000 | 2.000 | 16000 | 0 | 4 |
| other | `kds::exec::ChainRunner::Run (step_vm.cpp:302) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 16,000 | 2.000 | 16000 | 0 | 16 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 10 B | kds_alloc_censu | 4 | 12,800 | 1.600 | 12800 | 0 | 4 |
| other | `kds::server::CommandDispatcher::HandleSelect (command_dispatcher.cpp:13373) <- __libcpp_operator_new` | 2,448 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::CompileBound (step_compiler.cpp:3722) <- __libcpp_operator_new` | 2,112 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::exec::ChainRunner::Run (step_vm.cpp:303) <- __libcpp_operator_new` | 640 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::parser::JoinClause* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 528 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::StepPredicate* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 480 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::parser::Condition* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 456 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:736) <- __libcpp_operator_new` | 312 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 7978 | 22 | 4 |
| other | `kds::exec::CompileBlock (step_compiler.cpp:3096) <- __libcpp_operator_new` | 288 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::parser::SelectItem* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 288 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::parser::JoinClause* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 264 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::StepPredicate* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 240 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::exec::CompileBlock::$_2::operator (step_compiler.cpp:3147) <- __libcpp_operator_new` | 216 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::parser::Parser::ParseSelect (parser.cpp:3616) <- __libcpp_operator_new` | 168 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 160 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::TcpServer::SubmitStatement (tcp_server.cpp:840) <- std::__ndk1::unique_ptr std::__ndk1::make_unique[abi:ne210000]` | 160 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::parser::SelectItem* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 144 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::CompileBlock (step_compiler.cpp:3096) <- __libcpp_operator_new` | 144 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::ChainRunner::AcceptTupleAt (step_vm.cpp:3205) <- __libcpp_operator_new` | 128 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::DescribeFields (command_dispatcher.cpp:9595) <- __libcpp_operator_new` | 120 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2638) <- __libcpp_operator_new` | 96 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::exec::CompileBound (step_compiler.cpp:3808) <- __libcpp_operator_new` | 96 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:153) <- __libcpp_operator_new` | 88 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 73 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::parser::SelectItem* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 72 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::CompileBlock (step_compiler.cpp:3096) <- __libcpp_operator_new` | 72 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::ScanKernelTerm* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::exec::ChainRunner::AcceptTupleAt (step_vm.cpp:3205) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2638) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::WireResultSink::EncodeProjectedRow (kwp_session.cpp:302) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::exec::CompileBound (step_compiler.cpp:3808) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 46 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:153) <- __libcpp_operator_new` | 44 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::WireResultSink::Seal (kwp_session.cpp:359) <- __libcpp_operator_new` | 38 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::WireResultSink::EncodeProjectedRow (kwp_session.cpp:292) <- __libcpp_operator_new` | 36 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::WireResultSink::Emit (kwp_session.cpp:350) <- __libcpp_operator_new` | 36 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::WireResultSink::Batch* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::CompileBlock (step_compiler.cpp:3057) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::ChainRunner::AcceptTupleAt (step_vm.cpp:3205) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::parser::Parser::CheckDistinctBindings (parser.cpp:3436) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::CompileBlock::$_2::operator (step_compiler.cpp:3155) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::ReadBorrow::Position (read_borrow.hpp:119) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 26 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::CompileBlock (step_compiler.cpp:3171) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::ChainFrame::Open (chain_frame.hpp:48) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2638) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::exec::CompileBlock (step_compiler.cpp:3169) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::ChainRunner::AcceptTupleAt (step_vm.cpp:3120) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2637) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::exec::CompileBound (step_compiler.cpp:3808) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:150) <- __libcpp_operator_new` | 22 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 20 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::exec::CompileBlock (step_compiler.cpp:3057) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::ReadBorrow::Position (read_borrow.hpp:119) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::parser::Parser::CheckDistinctBindings (parser.cpp:3436) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2640) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::exec::CompileBlock::$_2::operator (step_compiler.cpp:3155) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2641) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2637) <- __libcpp_operator_new` | 12 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:149) <- __libcpp_operator_new` | 11 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 10 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 9 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2640) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2641) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::parser::Parser::CheckDistinctBindings (parser.cpp:3435) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::CompileBlock::$_2::operator (step_compiler.cpp:3155) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::ReadBorrow::Position (read_borrow.hpp:119) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::CompileBlock (step_compiler.cpp:3056) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:688) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2637) <- __libcpp_operator_new` | 6 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 4 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:148) <- __libcpp_operator_new` | 4 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2640) <- __libcpp_operator_new` | 4 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2641) <- __libcpp_operator_new` | 4 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:146) <- __libcpp_operator_new` | 2 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::KwpSession::SendReady (kwp_session.cpp:441) <- __libcpp_operator_new` | 1 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:146) <- __libcpp_operator_new` | 1 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::KwpSession::OnExecute (kwp_session.cpp:829) <- __libcpp_operator_new` | 192 B | kds_alloc_censu | 4 | 7,927 | 0.991 | 7897 | 22 | 4 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:650) <- __libcpp_operator_new` | 192 B | kds_alloc_censu | 4 | 7,927 | 0.991 | 7897 | 22 | 4 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:719) <- __libcpp_operator_new` | 192 B | kds_alloc_censu | 4 | 7,927 | 0.991 | 7905 | 22 | 4 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 4 | 7,575 | 0.947 | 5090 | 2485 | 4 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 191 B | kds_alloc_censu | 4 | 7,169 | 0.896 | 7169 | 0 | 4 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 7 B | kds_alloc_censu | 4 | 6,400 | 0.800 | 6400 | 0 | 8 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 11 B | kds_alloc_censu | 4 | 3,200 | 0.400 | 3200 | 0 | 4 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 4 | 2,485 | 0.311 | 487 | 1998 | 4 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 1,600 | 0.200 | 1600 | 0 | 6 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 160 B | kds_alloc_censu | 4 | 1,308 | 0.164 | 289 | 1019 | 4 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 190 B | kds_alloc_censu | 4 | 747 | 0.093 | 747 | 0 | 4 |

## cores = 4, n = 1000, range201 (8000 statements, 8 sessions, table overflow 0)

| kind | site | size | thread name | threads | allocs | / stmt | freed same thread | freed other thread | stacks |
|---|---|---|---|---|---|---|---|---|---|
| frame | `kds::server::CommandDispatcher::DispatchAsync` | 1,552 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| frame | `kds::exec::ExecuteChain [ramp inlined]` | 1,304 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| frame | `kds::exec::ChainRunner::RunWalkStep [ramp inlined]` | 576 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| frame | `kds::exec::ChainRunner::RunStep [ramp inlined]` | 416 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| frame | `kds::exec::ChainRunner::Run [ramp inlined]` | 376 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| frame | `kds::server::CommandDispatcher::AwaitStatementWaits [ramp inlined]` | 352 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| frame | `kds::server::SelectRun::Execute [ramp inlined]` | 200 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| frame | `kds::server::CommandDispatcher::CompleteSelect [ramp inlined]` | 192 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::WireResultSink::EncodeProjectedRow (kwp_session.cpp:292) <- __libcpp_operator_new` | 36 B | kds_alloc_censu | 4 | 1,608,000 | 201.000 | 1608000 | 0 | 8 |
| other | `kds::exec::StepPredicate* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 240 B | kds_alloc_censu | 4 | 16,000 | 2.000 | 16000 | 0 | 8 |
| other | `kds::exec::StepPredicate* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 120 B | kds_alloc_censu | 4 | 16,000 | 2.000 | 16000 | 0 | 8 |
| other | `kds::exec::ChainRunner::Run (step_vm.cpp:302) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 16,000 | 2.000 | 16000 | 0 | 16 |
| other | `kds::catalog::Schema::FindColumn (schema.cpp:52) <- __libcpp_operator_new` | 2 B | kds_alloc_censu | 4 | 16,000 | 2.000 | 16000 | 0 | 4 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 10 B | kds_alloc_censu | 4 | 12,800 | 1.600 | 12800 | 0 | 4 |
| other | `kds::server::WireResultSink::Emit (kwp_session.cpp:350) <- __libcpp_operator_new` | 9,216 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 7,246 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::WireResultSink::Seal (kwp_session.cpp:359) <- __libcpp_operator_new` | 7,238 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::WireResultSink::Emit (kwp_session.cpp:350) <- __libcpp_operator_new` | 4,608 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::CommandDispatcher::HandleSelect (command_dispatcher.cpp:13373) <- __libcpp_operator_new` | 2,448 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::WireResultSink::Emit (kwp_session.cpp:350) <- __libcpp_operator_new` | 2,304 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::WireResultSink::Emit (kwp_session.cpp:350) <- __libcpp_operator_new` | 1,152 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::parser::BoolExpr* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 976 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::parser::Condition* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 912 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::exec::CompileBound (step_compiler.cpp:3722) <- __libcpp_operator_new` | 704 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::WireResultSink::Emit (kwp_session.cpp:350) <- __libcpp_operator_new` | 576 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::parser::BoolExpr* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 488 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::parser::Condition* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 456 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:736) <- __libcpp_operator_new` | 312 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 7972 | 28 | 4 |
| other | `kds::server::WireResultSink::Emit (kwp_session.cpp:350) <- __libcpp_operator_new` | 288 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::ChainRunner::Run (step_vm.cpp:303) <- __libcpp_operator_new` | 240 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::TcpServer::SubmitStatement (tcp_server.cpp:840) <- std::__ndk1::unique_ptr std::__ndk1::make_unique[abi:ne210000]` | 160 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::WireResultSink::Emit (kwp_session.cpp:350) <- __libcpp_operator_new` | 144 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::ScanKernelTerm* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 128 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::DescribeFields (command_dispatcher.cpp:9595) <- __libcpp_operator_new` | 120 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2646) <- __libcpp_operator_new` | 96 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::WireResultSink::Emit (kwp_session.cpp:350) <- __libcpp_operator_new` | 72 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::CompileBlock (step_compiler.cpp:3096) <- __libcpp_operator_new` | 72 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:153) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:650) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 7964 | 28 | 4 |
| other | `kds::exec::ScanKernelTerm* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:719) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 7972 | 28 | 4 |
| other | `kds::server::KwpSession::OnExecute (kwp_session.cpp:829) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 7964 | 28 | 4 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2646) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::WireResultSink::EncodeProjectedRow (kwp_session.cpp:302) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::WireResultSink::Emit (kwp_session.cpp:350) <- __libcpp_operator_new` | 36 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::WireResultSink::Batch* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:153) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::ChainRunner::AcceptTupleAt (step_vm.cpp:3205) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 26 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::ChainRunner::AcceptTupleAt (step_vm.cpp:3120) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2646) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 20 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::DescribeStar (command_dispatcher.cpp:9643) <- __libcpp_operator_new` | 18 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:150) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::DescribeStar (command_dispatcher.cpp:9644) <- __libcpp_operator_new` | 12 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::DescribeStar (command_dispatcher.cpp:9645) <- __libcpp_operator_new` | 12 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 10 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 9 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::parser::Parser::CheckDistinctBindings (parser.cpp:3435) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::ChainFrame::Open (chain_frame.hpp:48) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:149) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::ReadBorrow::Position (read_borrow.hpp:119) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::CompileBlock (step_compiler.cpp:3056) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:688) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 4 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:148) <- __libcpp_operator_new` | 4 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:146) <- __libcpp_operator_new` | 2 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::CompileBound (step_compiler.cpp:4256) <- __libcpp_operator_new` | 2 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::KwpSession::SendReady (kwp_session.cpp:441) <- __libcpp_operator_new` | 1 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:146) <- __libcpp_operator_new` | 1 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 7 B | kds_alloc_censu | 4 | 6,400 | 0.800 | 6400 | 0 | 8 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 11 B | kds_alloc_censu | 4 | 3,200 | 0.400 | 3200 | 0 | 4 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 67 B | kds_alloc_censu | 4 | 2,991 | 0.374 | 2991 | 0 | 4 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 65 B | kds_alloc_censu | 4 | 2,527 | 0.316 | 2527 | 0 | 4 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 66 B | kds_alloc_censu | 4 | 1,984 | 0.248 | 1984 | 0 | 4 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 1,600 | 0.200 | 1600 | 0 | 8 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 4 | 749 | 0.094 | 284 | 465 | 4 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 4 | 467 | 0.058 | 467 | 0 | 4 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 4 | 465 | 0.058 | 66 | 399 | 4 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 160 B | kds_alloc_censu | 4 | 355 | 0.044 | 90 | 265 | 4 |

## cores = 4, n = 10000, point (8000 statements, 8 sessions, table overflow 0)

| kind | site | size | thread name | threads | allocs | / stmt | freed same thread | freed other thread | stacks |
|---|---|---|---|---|---|---|---|---|---|
| frame | `kds::server::CommandDispatcher::DispatchAsync` | 1,552 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| frame | `kds::exec::ExecuteChain [ramp inlined]` | 1,304 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| frame | `kds::exec::ChainRunner::RunStep [ramp inlined]` | 416 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| frame | `kds::exec::ChainRunner::Run [ramp inlined]` | 376 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::StepPredicate* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 120 B | kds_alloc_censu | 4 | 16,000 | 2.000 | 16000 | 0 | 8 |
| other | `kds::exec::ChainRunner::Run (step_vm.cpp:302) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 16,000 | 2.000 | 16000 | 0 | 16 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 10 B | kds_alloc_censu | 4 | 12,800 | 1.600 | 12800 | 0 | 4 |
| other | `kds::server::CommandDispatcher::HandleSelect (command_dispatcher.cpp:13373) <- __libcpp_operator_new` | 2,448 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::CompileBound (step_compiler.cpp:3722) <- __libcpp_operator_new` | 704 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::parser::Condition* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 456 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:736) <- __libcpp_operator_new` | 312 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 7984 | 16 | 4 |
| other | `kds::exec::ChainRunner::Run (step_vm.cpp:303) <- __libcpp_operator_new` | 240 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::TcpServer::SubmitStatement (tcp_server.cpp:840) <- std::__ndk1::unique_ptr std::__ndk1::make_unique[abi:ne210000]` | 160 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::DescribeFields (command_dispatcher.cpp:9595) <- __libcpp_operator_new` | 120 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2646) <- __libcpp_operator_new` | 96 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::exec::CompileBlock (step_compiler.cpp:3096) <- __libcpp_operator_new` | 72 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:153) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::ScanKernelTerm* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:650) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 7976 | 16 | 4 |
| other | `kds::server::WireResultSink::EncodeProjectedRow (kwp_session.cpp:302) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::KwpSession::OnExecute (kwp_session.cpp:829) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 7976 | 16 | 4 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2646) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:719) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 7984 | 16 | 4 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 46 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::WireResultSink::Seal (kwp_session.cpp:359) <- __libcpp_operator_new` | 38 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::WireResultSink::Emit (kwp_session.cpp:350) <- __libcpp_operator_new` | 36 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::WireResultSink::EncodeProjectedRow (kwp_session.cpp:292) <- __libcpp_operator_new` | 36 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::WireResultSink::Batch* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:153) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::ChainRunner::AcceptTupleAt (step_vm.cpp:3205) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 26 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::ChainRunner::AcceptTupleAt (step_vm.cpp:3120) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2646) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 20 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::DescribeStar (command_dispatcher.cpp:9643) <- __libcpp_operator_new` | 18 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:150) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::DescribeStar (command_dispatcher.cpp:9644) <- __libcpp_operator_new` | 12 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::DescribeStar (command_dispatcher.cpp:9645) <- __libcpp_operator_new` | 12 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 10 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 9 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::exec::ChainFrame::Open (chain_frame.hpp:48) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::parser::Parser::CheckDistinctBindings (parser.cpp:3435) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:149) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::ReadBorrow::Position (read_borrow.hpp:119) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::CompileBlock (step_compiler.cpp:3056) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:688) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 4 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:148) <- __libcpp_operator_new` | 4 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:146) <- __libcpp_operator_new` | 2 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::CompileBound (step_compiler.cpp:4256) <- __libcpp_operator_new` | 2 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::catalog::Schema::FindColumn (schema.cpp:52) <- __libcpp_operator_new` | 2 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::KwpSession::SendReady (kwp_session.cpp:441) <- __libcpp_operator_new` | 1 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:146) <- __libcpp_operator_new` | 1 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 7 B | kds_alloc_censu | 4 | 6,400 | 0.800 | 6400 | 0 | 8 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 50 B | kds_alloc_censu | 4 | 3,991 | 0.499 | 3991 | 0 | 4 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 49 B | kds_alloc_censu | 4 | 3,608 | 0.451 | 3608 | 0 | 4 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 4 | 3,359 | 0.420 | 2418 | 941 | 4 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 11 B | kds_alloc_censu | 4 | 3,200 | 0.400 | 3200 | 0 | 4 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 1,600 | 0.200 | 1600 | 0 | 7 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 4 | 941 | 0.118 | 225 | 716 | 4 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 160 B | kds_alloc_censu | 4 | 399 | 0.050 | 90 | 309 | 4 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 367 | 0.046 | 367 | 0 | 4 |

## cores = 4, n = 10000, insert1 (8000 statements, 8 sessions, table overflow 0)

| kind | site | size | thread name | threads | allocs | / stmt | freed same thread | freed other thread | stacks |
|---|---|---|---|---|---|---|---|---|---|
| frame | `kds::server::CommandDispatcher::DispatchAsync` | 1,552 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| frame | `kds::wal::Checkpointer::WriteOffReactor [ramp inlined]` | 312 B | kds_alloc_censu | 4 | 233 | 0.029 | 233 | 0 | 8 |
| frame | `kds::wal::Checkpointer::ParkOnLog [ramp inlined]` | 280 B | kds_alloc_censu | 4 | 226 | 0.028 | 226 | 0 | 16 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 4 | 16,000 | 2.000 | 16000 | 0 | 8 |
| other | `kds::catalog::Schema::FindColumn (schema.cpp:52) <- __libcpp_operator_new` | 2 B | kds_alloc_censu | 4 | 16,000 | 2.000 | 16000 | 0 | 8 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 10 B | kds_alloc_censu | 4 | 12,800 | 1.600 | 12800 | 0 | 4 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 4 | 11,666 | 1.458 | 11540 | 126 | 8 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:736) <- __libcpp_operator_new` | 312 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 7983 | 17 | 4 |
| other | `kds::server::NormalizeInsertRows (command_dispatcher.cpp:8072) <- __libcpp_operator_new` | 240 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::txn::TransactionManager::Begin (manager.cpp:146) <- make_unique` | 168 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::TcpServer::SubmitStatement (tcp_server.cpp:840) <- std::__ndk1::unique_ptr std::__ndk1::make_unique[abi:ne210000]` | 160 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::parser::AstValue* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 160 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::catalog::LogCatRow (catalog.cpp:283) <- __libcpp_operator_new` | 128 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::parser::AstValue* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::txn::TrailEntry* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::parser::IndexColumnRef* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::KwpSession::OnExecute (kwp_session.cpp:829) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 7975 | 17 | 4 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:650) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 7975 | 17 | 4 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:719) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 7983 | 17 | 4 |
| other | `kds::txn::UndoLog::LogUndoWrite (undo_log.cpp:55) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::parser::Parser::ParseDeclaredColumnList (parser.cpp:2095) <- (shared library)` | 48 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::CommandDispatcher::InsertParsed (command_dispatcher.cpp:10525) <- (shared library)` | 48 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::KwpSession::OnStatementComplete (kwp_session.cpp:924) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::parser::Parser::ParseDeclaredColumnList (parser.cpp:2125) <- (shared library)` | 48 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::CommandDispatcher::InsertOneRow::$_4::operator (command_dispatcher.cpp:11281) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::NormalizeInsertRows (command_dispatcher.cpp:8072) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::storage::PageRef* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 15 |
| other | `kds::txn::InstanceVisibility::PublishCommit (instance_visibility.cpp:340) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 725 | 5183 | 4 |
| other | `kds::parser::IndexColumnRef* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::txn::UndoLog::LogUndoWrite (undo_log.cpp:52) <- __libcpp_operator_new` | 28 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::NormalizeInsertRows (command_dispatcher.cpp:8072) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::parser::Parser::ParseInsert (parser.cpp:2751) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::EncodeRow (row_codec.cpp:981) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 9 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::ReadBorrow::Position (read_borrow.hpp:119) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:688) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 4 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::KwpSession::SendReady (kwp_session.cpp:441) <- __libcpp_operator_new` | 1 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::CommandDispatcher::LogInsert (command_dispatcher.cpp:9322) <- __libcpp_operator_new` | 44 B | kds_alloc_censu | 4 | 7,942 | 0.993 | 7942 | 0 | 8 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 58 B | kds_alloc_censu | 4 | 7,200 | 0.900 | 7200 | 0 | 4 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 7 B | kds_alloc_censu | 4 | 6,400 | 0.800 | 6400 | 0 | 8 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 94 B | kds_alloc_censu | 4 | 4,327 | 0.541 | 4327 | 0 | 8 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 63 B | kds_alloc_censu | 4 | 4,327 | 0.541 | 4327 | 0 | 8 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 47 B | kds_alloc_censu | 4 | 4,327 | 0.541 | 4327 | 0 | 8 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 4 | 3,666 | 0.458 | 2867 | 799 | 8 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 11 B | kds_alloc_censu | 4 | 3,200 | 0.400 | 3200 | 0 | 4 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 96 B | kds_alloc_censu | 4 | 3,180 | 0.398 | 3180 | 0 | 8 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 4 | 3,180 | 0.398 | 3180 | 0 | 8 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 3,180 | 0.398 | 3180 | 0 | 8 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 1,600 | 0.200 | 1600 | 0 | 6 |
| other | `kds::btree::CollectKeyed (btree.cpp:769) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 3 | 1,162 | 0.145 | 1162 | 0 | 3 |
| other | `kds::wal::FileLogDevice::SyncTimed (file_log_device.cpp:767) <- __libcpp_operator_new` | 16 B | kds-wal-writer | 1 | 1,120 | 0.140 | 1119 | 0 | 1 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 160 B | kds_alloc_censu | 4 | 882 | 0.110 | 249 | 633 | 8 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 4 | 720 | 0.090 | 720 | 0 | 4 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 92 B | kds_alloc_censu | 4 | 493 | 0.062 | 493 | 0 | 8 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 62 B | kds_alloc_censu | 4 | 493 | 0.062 | 493 | 0 | 8 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 46 B | kds_alloc_censu | 4 | 493 | 0.062 | 493 | 0 | 8 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 320 B | kds_alloc_censu | 4 | 440 | 0.055 | 122 | 318 | 8 |
| other | `kds::storage::DevicePageStore::StageWriteBack (device_page_store.cpp:2431) <- __libcpp_operator_new` | 120 B | kds_alloc_censu | 4 | 233 | 0.029 | 233 | 0 | 4 |
| other | `kds::storage::PageStoreCheckpointTarget::StageWrite (page_store_checkpoint_target.hpp:58) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 4 | 233 | 0.029 | 233 | 0 | 4 |

## cores = 4, n = 10000, named (8000 statements, 8 sessions, table overflow 0)

| kind | site | size | thread name | threads | allocs | / stmt | freed same thread | freed other thread | stacks |
|---|---|---|---|---|---|---|---|---|---|
| frame | `kds::server::CommandDispatcher::DispatchAsync` | 1,552 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| frame | `kds::wal::Checkpointer::WriteOffReactor [ramp inlined]` | 312 B | kds_alloc_censu | 4 | 210 | 0.026 | 210 | 0 | 8 |
| frame | `kds::wal::Checkpointer::ParkOnLog [ramp inlined]` | 280 B | kds_alloc_censu | 4 | 192 | 0.024 | 192 | 0 | 16 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 4 | 16,000 | 2.000 | 16000 | 0 | 8 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 10 B | kds_alloc_censu | 4 | 12,800 | 1.600 | 12800 | 0 | 4 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 4 | 11,857 | 1.482 | 11653 | 204 | 8 |
| other | `kds::parser::AstValue* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 320 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:736) <- __libcpp_operator_new` | 312 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 7980 | 20 | 4 |
| other | `kds::txn::TransactionManager::Begin (manager.cpp:146) <- make_unique` | 168 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::TcpServer::SubmitStatement (tcp_server.cpp:840) <- std::__ndk1::unique_ptr std::__ndk1::make_unique[abi:ne210000]` | 160 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::parser::AstValue* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 160 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::CommandDispatcher::InsertOneRow (command_dispatcher.cpp:11130) <- __libcpp_operator_new` | 160 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::parser::AstValue* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::txn::TrailEntry* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:650) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 7972 | 20 | 4 |
| other | `kds::txn::UndoLog::LogUndoWrite (undo_log.cpp:55) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::CommandDispatcher::InsertOneRow::$_4::operator (command_dispatcher.cpp:11281) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::KwpSession::OnStatementComplete (kwp_session.cpp:924) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::KwpSession::OnExecute (kwp_session.cpp:829) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 7972 | 20 | 4 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:719) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 7980 | 20 | 4 |
| other | `kds::storage::PageRef* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 10 |
| other | `kds::txn::InstanceVisibility::PublishCommit (instance_visibility.cpp:340) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 678 | 5429 | 4 |
| other | `kds::txn::UndoLog::LogUndoWrite (undo_log.cpp:52) <- __libcpp_operator_new` | 28 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::exec::EncodeRow (row_codec.cpp:981) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::parser::Parser::ParseInsert (parser.cpp:2751) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 9 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::ReadBorrow::Position (read_borrow.hpp:119) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:688) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 4 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::KwpSession::SendReady (kwp_session.cpp:441) <- __libcpp_operator_new` | 1 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::CommandDispatcher::InsertParsed (command_dispatcher.cpp:10525) <- (shared library)` | 48 B | kds_alloc_censu | 4 | 7,996 | 1.000 | 7996 | 0 | 8 |
| other | `kds::server::CommandDispatcher::LogInsert (command_dispatcher.cpp:9322) <- __libcpp_operator_new` | 44 B | kds_alloc_censu | 4 | 7,996 | 1.000 | 7996 | 0 | 8 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 7 B | kds_alloc_censu | 4 | 6,400 | 0.800 | 6400 | 0 | 8 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 52 B | kds_alloc_censu | 4 | 4,006 | 0.501 | 4006 | 0 | 4 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 4 | 3,857 | 0.482 | 2991 | 866 | 8 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 94 B | kds_alloc_censu | 4 | 3,618 | 0.452 | 3618 | 0 | 8 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 63 B | kds_alloc_censu | 4 | 3,618 | 0.452 | 3618 | 0 | 8 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 47 B | kds_alloc_censu | 4 | 3,618 | 0.452 | 3618 | 0 | 8 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 51 B | kds_alloc_censu | 4 | 3,582 | 0.448 | 3582 | 0 | 4 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 11 B | kds_alloc_censu | 4 | 3,200 | 0.400 | 3200 | 0 | 4 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 92 B | kds_alloc_censu | 4 | 2,899 | 0.362 | 2899 | 0 | 8 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 62 B | kds_alloc_censu | 4 | 2,899 | 0.362 | 2899 | 0 | 8 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 46 B | kds_alloc_censu | 4 | 2,899 | 0.362 | 2899 | 0 | 8 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 1,600 | 0.200 | 1600 | 0 | 6 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 160 B | kds_alloc_censu | 4 | 991 | 0.124 | 248 | 743 | 8 |
| other | `kds::wal::FileLogDevice::SyncTimed (file_log_device.cpp:767) <- __libcpp_operator_new` | 16 B | kds-wal-writer | 1 | 967 | 0.121 | 967 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 96 B | kds_alloc_censu | 4 | 870 | 0.109 | 870 | 0 | 8 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 4 | 870 | 0.109 | 870 | 0 | 8 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 870 | 0.109 | 870 | 0 | 8 |
| other | `kds::btree::CollectKeyed (btree.cpp:769) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 2 | 664 | 0.083 | 664 | 0 | 2 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 90 B | kds_alloc_censu | 4 | 550 | 0.069 | 550 | 0 | 8 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 61 B | kds_alloc_censu | 4 | 550 | 0.069 | 550 | 0 | 8 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 45 B | kds_alloc_censu | 4 | 550 | 0.069 | 550 | 0 | 8 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 320 B | kds_alloc_censu | 4 | 390 | 0.049 | 75 | 315 | 8 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 50 B | kds_alloc_censu | 4 | 371 | 0.046 | 371 | 0 | 4 |
| other | `kds::storage::DevicePageStore::WriteBack (device_page_store.cpp:2359) <- __libcpp_operator_new` | 128 B | kds_alloc_censu | 4 | 320 | 0.040 | 320 | 0 | 4 |
| other | `kds::storage::DevicePageStore::StageWriteBack (device_page_store.cpp:2431) <- __libcpp_operator_new` | 120 B | kds_alloc_censu | 4 | 210 | 0.026 | 210 | 0 | 4 |
| other | `kds::storage::PageStoreCheckpointTarget::StageWrite (page_store_checkpoint_target.hpp:58) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 4 | 210 | 0.026 | 210 | 0 | 4 |
| other | `kds::storage::DevicePageStore::WriteBack (device_page_store.cpp:2242) <- __libcpp_operator_new` | 8,192 B | kds_alloc_censu | 4 | 178 | 0.022 | 178 | 0 | 4 |
| other | `kds::storage::DevicePageStore::WriteBack (device_page_store.cpp:2099) <- __libcpp_operator_new` | 256 B | kds_alloc_censu | 4 | 171 | 0.021 | 171 | 0 | 4 |

## cores = 4, n = 10000, ixinsert (8000 statements, 8 sessions, table overflow 0)

| kind | site | size | thread name | threads | allocs | / stmt | freed same thread | freed other thread | stacks |
|---|---|---|---|---|---|---|---|---|---|
| frame | `kds::server::CommandDispatcher::DispatchAsync` | 1,552 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| frame | `kds::wal::Checkpointer::WriteOffReactor [ramp inlined]` | 312 B | kds_alloc_censu | 4 | 238 | 0.030 | 238 | 0 | 8 |
| frame | `kds::wal::Checkpointer::ParkOnLog [ramp inlined]` | 280 B | kds_alloc_censu | 4 | 230 | 0.029 | 230 | 0 | 16 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 4 | 16,000 | 2.000 | 16000 | 0 | 8 |
| other | `kds::storage::PageRef* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 4 | 16,000 | 2.000 | 16000 | 0 | 23 |
| other | `kds::catalog::Schema::FindColumn (schema.cpp:52) <- __libcpp_operator_new` | 2 B | kds_alloc_censu | 4 | 16,000 | 2.000 | 16000 | 0 | 8 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 10 B | kds_alloc_censu | 4 | 12,800 | 1.600 | 12800 | 0 | 4 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 4 | 11,230 | 1.404 | 11073 | 157 | 8 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:736) <- __libcpp_operator_new` | 312 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 7990 | 10 | 4 |
| other | `kds::server::NormalizeInsertRows (command_dispatcher.cpp:8072) <- __libcpp_operator_new` | 240 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::txn::TransactionManager::Begin (manager.cpp:146) <- make_unique` | 168 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::TcpServer::SubmitStatement (tcp_server.cpp:840) <- std::__ndk1::unique_ptr std::__ndk1::make_unique[abi:ne210000]` | 160 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::parser::AstValue* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 160 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::catalog::LogCatRow (catalog.cpp:283) <- __libcpp_operator_new` | 128 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::parser::AstValue* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::txn::TrailEntry* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::parser::IndexColumnRef* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 59 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::KwpSession::OnExecute (kwp_session.cpp:829) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 7982 | 10 | 4 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:650) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 7982 | 10 | 4 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:719) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 7990 | 10 | 4 |
| other | `kds::txn::UndoLog::LogUndoWrite (undo_log.cpp:55) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::parser::Parser::ParseDeclaredColumnList (parser.cpp:2095) <- (shared library)` | 48 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::CommandDispatcher::InsertParsed (command_dispatcher.cpp:10525) <- (shared library)` | 48 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::KwpSession::OnStatementComplete (kwp_session.cpp:924) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::parser::Parser::ParseDeclaredColumnList (parser.cpp:2125) <- (shared library)` | 48 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::CommandDispatcher::InsertOneRow::$_4::operator (command_dispatcher.cpp:11281) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::NormalizeInsertRows (command_dispatcher.cpp:8072) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::txn::InstanceVisibility::PublishCommit (instance_visibility.cpp:340) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 673 | 1327 | 4 |
| other | `kds::parser::IndexColumnRef* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::txn::UndoLog::LogUndoWrite (undo_log.cpp:52) <- __libcpp_operator_new` | 28 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::NormalizeInsertRows (command_dispatcher.cpp:8072) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::parser::Parser::ParseInsert (parser.cpp:2751) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::EncodeRow (row_codec.cpp:981) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::AppendIndexEntry (index_maintain.cpp:255) <- __libcpp_operator_new` | 17 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 9 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::ReadBorrow::Position (read_borrow.hpp:119) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:688) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 4 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::KwpSession::SendReady (kwp_session.cpp:441) <- __libcpp_operator_new` | 1 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::CommandDispatcher::LogIndexWrite (command_dispatcher.cpp:9178) <- __libcpp_operator_new` | 21 B | kds_alloc_censu | 4 | 7,979 | 0.997 | 7979 | 0 | 4 |
| other | `kds::server::CommandDispatcher::LogInsert (command_dispatcher.cpp:9322) <- __libcpp_operator_new` | 44 B | kds_alloc_censu | 4 | 7,938 | 0.992 | 7938 | 0 | 8 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 7 B | kds_alloc_censu | 4 | 6,400 | 0.800 | 6400 | 0 | 8 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 96 B | kds_alloc_censu | 4 | 4,324 | 0.540 | 4324 | 0 | 8 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 4 | 4,324 | 0.540 | 4324 | 0 | 8 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 4,324 | 0.540 | 4324 | 0 | 8 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 4 | 3,230 | 0.404 | 2477 | 753 | 8 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 11 B | kds_alloc_censu | 4 | 3,200 | 0.400 | 3200 | 0 | 4 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 98 B | kds_alloc_censu | 4 | 3,178 | 0.397 | 3178 | 0 | 8 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 65 B | kds_alloc_censu | 4 | 3,178 | 0.397 | 3178 | 0 | 8 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 49 B | kds_alloc_censu | 4 | 3,178 | 0.397 | 3178 | 0 | 8 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 1,600 | 0.200 | 1600 | 0 | 7 |
| other | `kds::wal::FileLogDevice::SyncTimed (file_log_device.cpp:767) <- __libcpp_operator_new` | 16 B | kds-wal-writer | 1 | 1,199 | 0.150 | 1199 | 0 | 1 |
| other | `kds::btree::CollectKeyed (btree.cpp:769) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 3 | 996 | 0.124 | 996 | 0 | 3 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 160 B | kds_alloc_censu | 4 | 846 | 0.106 | 179 | 667 | 8 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 320 B | kds_alloc_censu | 4 | 541 | 0.068 | 140 | 401 | 8 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 94 B | kds_alloc_censu | 4 | 498 | 0.062 | 498 | 0 | 8 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 63 B | kds_alloc_censu | 4 | 498 | 0.062 | 498 | 0 | 8 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 47 B | kds_alloc_censu | 4 | 498 | 0.062 | 498 | 0 | 8 |
| other | `kds::storage::DevicePageStore::WriteBack (device_page_store.cpp:2359) <- __libcpp_operator_new` | 128 B | kds_alloc_censu | 4 | 319 | 0.040 | 319 | 0 | 4 |
| other | `kds::storage::DevicePageStore::WriteBack (device_page_store.cpp:2242) <- __libcpp_operator_new` | 8,192 B | kds_alloc_censu | 4 | 283 | 0.035 | 283 | 0 | 4 |
| other | `kds::storage::DevicePageStore::StageWriteBack (device_page_store.cpp:2431) <- __libcpp_operator_new` | 120 B | kds_alloc_censu | 4 | 238 | 0.030 | 238 | 0 | 4 |
| other | `kds::storage::PageStoreCheckpointTarget::StageWrite (page_store_checkpoint_target.hpp:58) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 4 | 238 | 0.030 | 238 | 0 | 4 |

## cores = 4, n = 10000, update1 (8000 statements, 8 sessions, table overflow 0)

| kind | site | size | thread name | threads | allocs | / stmt | freed same thread | freed other thread | stacks |
|---|---|---|---|---|---|---|---|---|---|
| frame | `kds::server::CommandDispatcher::DispatchAsync` | 1,552 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| frame | `kds::wal::Checkpointer::WriteOffReactor [ramp inlined]` | 312 B | kds_alloc_censu | 4 | 190 | 0.024 | 190 | 0 | 8 |
| frame | `kds::wal::Checkpointer::ParkOnLog [ramp inlined]` | 280 B | kds_alloc_censu | 4 | 176 | 0.022 | 176 | 0 | 16 |
| other | `kds::catalog::Schema::FindColumn (schema.cpp:52) <- __libcpp_operator_new` | 2 B | kds_alloc_censu | 4 | 32,000 | 4.000 | 32000 | 0 | 24 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 4 | 16,000 | 2.000 | 16000 | 0 | 8 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 10 B | kds_alloc_censu | 4 | 12,800 | 1.600 | 12800 | 0 | 4 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 4 | 10,722 | 1.340 | 10005 | 717 | 8 |
| other | `kds::parser::Condition* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 456 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:736) <- __libcpp_operator_new` | 312 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 7988 | 12 | 4 |
| other | `kds::server::CommandDispatcher::UpdateParsed (command_dispatcher.cpp:16813) <- __libcpp_operator_new` | 240 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::CommandDispatcher::WriteWalk::WriteWalk (command_dispatcher.cpp:15895) <- __libcpp_operator_new` | 240 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::txn::TransactionManager::Begin (manager.cpp:146) <- make_unique` | 168 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::TcpServer::SubmitStatement (tcp_server.cpp:840) <- std::__ndk1::unique_ptr std::__ndk1::make_unique[abi:ne210000]` | 160 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::parser::Assignment* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 128 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::exec::StepPredicate* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 120 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::exec::CompileAssignments (step_compiler.cpp:2700) <- __libcpp_operator_new` | 104 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::CommandDispatcher::UpdateParsed (command_dispatcher.cpp:16776) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::txn::UndoLog::LogUndoWrite (undo_log.cpp:55) <- __libcpp_operator_new` | 72 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::exec::OneRelationScope (step_compiler.cpp:2796) <- __libcpp_operator_new` | 72 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::txn::TrailEntry* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::txn::UndoLog::LogUndoWrite (undo_log.cpp:52) <- __libcpp_operator_new` | 52 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::CommandDispatcher::UpdateParsed::$_6::operator (command_dispatcher.cpp:17149) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::CommandDispatcher::UpdateParsed::$_6::operator (command_dispatcher.cpp:17282) <- __libcpp_operator_new` | 44 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::txn::InstanceVisibility::PublishCommit (instance_visibility.cpp:340) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 596 | 2449 | 4 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 29 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 26 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::EncodeAssigned (row_codec.cpp:1032) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::CommandDispatcher::WriteWalk::Judge (command_dispatcher.cpp:15958) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::txn::TransactionManager::NoteOverwrite (manager.cpp:241) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::CommandDispatcher::UpdateParsed (command_dispatcher.cpp:16777) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 13 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 9 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::exec::ChainFrame::Open (chain_frame.hpp:48) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::CompileAssignments (step_compiler.cpp:2717) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::CommandDispatcher::WriteWalk::WriteWalk (command_dispatcher.cpp:15894) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::ReadBorrow::Position (read_borrow.hpp:119) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:688) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 4 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::KwpSession::SendReady (kwp_session.cpp:441) <- __libcpp_operator_new` | 1 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::KwpSession::OnExecute (kwp_session.cpp:829) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 4 | 7,990 | 0.999 | 7970 | 12 | 4 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:650) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 4 | 7,990 | 0.999 | 7970 | 12 | 4 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:719) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 4 | 7,990 | 0.999 | 7978 | 12 | 4 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 7 B | kds_alloc_censu | 4 | 6,400 | 0.800 | 6400 | 0 | 8 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 4 | 3,598 | 0.450 | 3598 | 0 | 4 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 57 B | kds_alloc_censu | 4 | 3,593 | 0.449 | 3593 | 0 | 4 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 11 B | kds_alloc_censu | 4 | 3,200 | 0.400 | 3200 | 0 | 4 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 4 | 2,722 | 0.340 | 2330 | 392 | 8 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 1,600 | 0.200 | 1600 | 0 | 6 |
| other | `kds::wal::FileLogDevice::SyncTimed (file_log_device.cpp:767) <- __libcpp_operator_new` | 16 B | kds-wal-writer | 1 | 1,119 | 0.140 | 1119 | 0 | 1 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 160 B | kds_alloc_censu | 4 | 843 | 0.105 | 175 | 668 | 8 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 55 B | kds_alloc_censu | 4 | 706 | 0.088 | 706 | 0 | 4 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 320 B | kds_alloc_censu | 4 | 362 | 0.045 | 71 | 291 | 8 |
| other | `kds::storage::DevicePageStore::WriteBack (device_page_store.cpp:2359) <- __libcpp_operator_new` | 128 B | kds_alloc_censu | 4 | 270 | 0.034 | 270 | 0 | 4 |
| other | `kds::storage::DevicePageStore::StageWriteBack (device_page_store.cpp:2431) <- __libcpp_operator_new` | 120 B | kds_alloc_censu | 4 | 190 | 0.024 | 190 | 0 | 4 |
| other | `kds::storage::PageStoreCheckpointTarget::StageWrite (page_store_checkpoint_target.hpp:58) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 4 | 190 | 0.024 | 190 | 0 | 4 |
| other | `kds::storage::DevicePageStore::WriteBack (device_page_store.cpp:2242) <- __libcpp_operator_new` | 8,192 B | kds_alloc_censu | 4 | 183 | 0.023 | 183 | 0 | 4 |

## cores = 4, n = 10000, named_point (8000 statements, 8 sessions, table overflow 0)

| kind | site | size | thread name | threads | allocs | / stmt | freed same thread | freed other thread | stacks |
|---|---|---|---|---|---|---|---|---|---|
| frame | `kds::server::CommandDispatcher::DispatchAsync` | 1,552 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 7 |
| frame | `kds::exec::ExecuteChain [ramp inlined]` | 1,304 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| frame | `kds::exec::ChainRunner::RunStep [ramp inlined]` | 416 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| frame | `kds::exec::ChainRunner::Run [ramp inlined]` | 376 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::ChainRunner::Run (step_vm.cpp:302) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 16,000 | 2.000 | 16000 | 0 | 16 |
| other | `kds::server::CommandDispatcher::HandleSelect (command_dispatcher.cpp:13373) <- __libcpp_operator_new` | 2,448 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::parser::SelectStmt::SelectStmt (ast.hpp:782) <- __libcpp_operator_new` | 456 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:736) <- __libcpp_operator_new` | 312 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 7989 | 11 | 4 |
| other | `kds::exec::ChainRunner::Run (step_vm.cpp:303) <- __libcpp_operator_new` | 240 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::parser::Bind (kept_parse.cpp:256) <- __libcpp_operator_new` | 176 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 7989 | 11 | 4 |
| other | `kds::server::TcpServer::SubmitStatement (tcp_server.cpp:840) <- std::__ndk1::unique_ptr std::__ndk1::make_unique[abi:ne210000]` | 160 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 7 |
| other | `kds::exec::Step::Step (step_chain.hpp:677) <- __libcpp_operator_new` | 120 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 7989 | 6 | 7 |
| other | `kds::server::DescribeFields (command_dispatcher.cpp:9595) <- __libcpp_operator_new` | 120 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:714) <- __libcpp_operator_new` | 88 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 7989 | 11 | 4 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:153) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::ScanKernelTerm* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:714) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 7989 | 11 | 4 |
| other | `kds::server::WireResultSink::EncodeProjectedRow (kwp_session.cpp:302) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 46 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::WireResultSink::Seal (kwp_session.cpp:359) <- __libcpp_operator_new` | 38 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::WireResultSink::Emit (kwp_session.cpp:350) <- __libcpp_operator_new` | 36 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::WireResultSink::EncodeProjectedRow (kwp_session.cpp:292) <- __libcpp_operator_new` | 36 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::WireResultSink::Batch* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:153) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:714) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::exec::ChainRunner::AcceptTupleAt (step_vm.cpp:3205) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::wire::DecodeBindParams (row_codec.cpp:486) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 26 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::parser::Bind (kept_parse.cpp:258) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 7989 | 11 | 4 |
| other | `kds::parser::Bind (kept_parse.cpp:275) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 7989 | 11 | 4 |
| other | `kds::exec::ChainRunner::AcceptTupleAt (step_vm.cpp:3120) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 20 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::DescribeStar (command_dispatcher.cpp:9643) <- __libcpp_operator_new` | 18 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:150) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::DescribeStar (command_dispatcher.cpp:9644) <- __libcpp_operator_new` | 12 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::DescribeStar (command_dispatcher.cpp:9645) <- __libcpp_operator_new` | 12 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 10 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 9 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::parser::KeptParse::Fill (kept_parse.cpp:242) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::ChainFrame::Open (chain_frame.hpp:48) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:149) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::ReadBorrow::Position (read_borrow.hpp:119) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 4 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:148) <- __libcpp_operator_new` | 4 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::Step::Step (step_chain.hpp:677) <- __libcpp_operator_new` | 2 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 7989 | 6 | 7 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:146) <- __libcpp_operator_new` | 2 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::parser::Bind (kept_parse.cpp:260) <- __libcpp_operator_new` | 1 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::KwpSession::SendReady (kwp_session.cpp:441) <- __libcpp_operator_new` | 1 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:146) <- __libcpp_operator_new` | 1 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::StepChain::StepChain (step_chain.hpp:1080) <- __libcpp_operator_new` | 704 B | kds_alloc_censu | 4 | 7,989 | 0.999 | 7989 | 0 | 8 |
| other | `kds::exec::StepChain::StepChain (step_chain.hpp:1080) <- __libcpp_operator_new` | 72 B | kds_alloc_censu | 4 | 7,989 | 0.999 | 7989 | 0 | 8 |
| other | `kds::server::KwpSession::OnExecute (kwp_session.cpp:829) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 4 | 7,966 | 0.996 | 7947 | 11 | 4 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:718) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 4 | 7,966 | 0.996 | 7955 | 11 | 4 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 52 B | kds_alloc_censu | 4 | 6,400 | 0.800 | 6400 | 0 | 4 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 10 B | kds_alloc_censu | 4 | 6,400 | 0.800 | 6400 | 0 | 4 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 7 B | kds_alloc_censu | 4 | 6,400 | 0.800 | 6400 | 0 | 8 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 4 | 3,798 | 0.475 | 2817 | 981 | 4 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 53 B | kds_alloc_censu | 4 | 1,600 | 0.200 | 1600 | 0 | 4 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 11 B | kds_alloc_censu | 4 | 1,600 | 0.200 | 1600 | 0 | 4 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 1,600 | 0.200 | 1600 | 0 | 7 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 4 | 981 | 0.123 | 209 | 772 | 4 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 160 B | kds_alloc_censu | 4 | 349 | 0.044 | 70 | 279 | 4 |

## cores = 4, n = 10000, join_point (8000 statements, 8 sessions, table overflow 0)

| kind | site | size | thread name | threads | allocs | / stmt | freed same thread | freed other thread | stacks |
|---|---|---|---|---|---|---|---|---|---|
| frame | `kds::server::CommandDispatcher::DispatchAsync` | 1,552 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| frame | `kds::exec::ExecuteChain [ramp inlined]` | 1,304 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| frame | `kds::exec::ChainRunner::RunStep [ramp inlined]` | 416 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| frame | `kds::exec::ChainRunner::Run [ramp inlined]` | 376 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::catalog::Schema::FindColumn (schema.cpp:52) <- __libcpp_operator_new` | 2 B | kds_alloc_censu | 4 | 64,000 | 8.000 | 64000 | 0 | 16 |
| other | `kds::exec::StepPredicate* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 120 B | kds_alloc_censu | 4 | 32,000 | 4.000 | 32000 | 0 | 8 |
| other | `kds::exec::CompileBound (step_compiler.cpp:3808) <- __libcpp_operator_new` | 6 B | kds_alloc_censu | 4 | 32,000 | 4.000 | 32000 | 0 | 8 |
| other | `kds::exec::CompileBound (step_compiler.cpp:3732) <- (shared library)` | 48 B | kds_alloc_censu | 4 | 24,000 | 3.000 | 24000 | 0 | 4 |
| other | `kds::exec::CompileBound (step_compiler.cpp:4256) <- __libcpp_operator_new` | 2 B | kds_alloc_censu | 4 | 24,000 | 3.000 | 24000 | 0 | 4 |
| other | `kds::exec::ChainRunner::Run (step_vm.cpp:302) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 4 | 16,000 | 2.000 | 16000 | 0 | 16 |
| other | `kds::exec::ChainRunner::Run (step_vm.cpp:302) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 4 | 16,000 | 2.000 | 16000 | 0 | 16 |
| other | `kds::exec::CompileBound (step_compiler.cpp:3808) <- __libcpp_operator_new` | 12 B | kds_alloc_censu | 4 | 16,000 | 2.000 | 16000 | 0 | 4 |
| other | `kds::exec::ChainRunner::Run (step_vm.cpp:302) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 16,000 | 2.000 | 16000 | 0 | 16 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 10 B | kds_alloc_censu | 4 | 12,800 | 1.600 | 12800 | 0 | 4 |
| other | `kds::server::CommandDispatcher::HandleSelect (command_dispatcher.cpp:13373) <- __libcpp_operator_new` | 2,448 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::CompileBound (step_compiler.cpp:3722) <- __libcpp_operator_new` | 2,112 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::exec::ChainRunner::Run (step_vm.cpp:303) <- __libcpp_operator_new` | 640 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::parser::JoinClause* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 528 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::StepPredicate* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 480 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::parser::Condition* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 456 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:736) <- __libcpp_operator_new` | 312 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 7979 | 21 | 4 |
| other | `kds::exec::CompileBlock (step_compiler.cpp:3096) <- __libcpp_operator_new` | 288 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::parser::SelectItem* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 288 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::parser::JoinClause* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 264 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::StepPredicate* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 240 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::exec::CompileBlock::$_2::operator (step_compiler.cpp:3147) <- __libcpp_operator_new` | 216 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::KwpSession::OnExecute (kwp_session.cpp:829) <- __libcpp_operator_new` | 192 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 7971 | 21 | 4 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:650) <- __libcpp_operator_new` | 192 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 7971 | 21 | 4 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:719) <- __libcpp_operator_new` | 192 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 7979 | 21 | 4 |
| other | `kds::parser::Parser::ParseSelect (parser.cpp:3616) <- __libcpp_operator_new` | 168 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 160 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::TcpServer::SubmitStatement (tcp_server.cpp:840) <- std::__ndk1::unique_ptr std::__ndk1::make_unique[abi:ne210000]` | 160 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::parser::SelectItem* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 144 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::CompileBlock (step_compiler.cpp:3096) <- __libcpp_operator_new` | 144 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::ChainRunner::AcceptTupleAt (step_vm.cpp:3205) <- __libcpp_operator_new` | 128 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::DescribeFields (command_dispatcher.cpp:9595) <- __libcpp_operator_new` | 120 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2638) <- __libcpp_operator_new` | 96 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::exec::CompileBound (step_compiler.cpp:3808) <- __libcpp_operator_new` | 96 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:153) <- __libcpp_operator_new` | 88 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 73 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::parser::SelectItem* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 72 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::CompileBlock (step_compiler.cpp:3096) <- __libcpp_operator_new` | 72 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::ScanKernelTerm* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::exec::ChainRunner::AcceptTupleAt (step_vm.cpp:3205) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2638) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::WireResultSink::EncodeProjectedRow (kwp_session.cpp:302) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::exec::CompileBound (step_compiler.cpp:3808) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 46 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:153) <- __libcpp_operator_new` | 44 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::WireResultSink::Seal (kwp_session.cpp:359) <- __libcpp_operator_new` | 38 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::WireResultSink::EncodeProjectedRow (kwp_session.cpp:292) <- __libcpp_operator_new` | 36 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::WireResultSink::Emit (kwp_session.cpp:350) <- __libcpp_operator_new` | 36 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::WireResultSink::Batch* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::CompileBlock (step_compiler.cpp:3057) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::ChainRunner::AcceptTupleAt (step_vm.cpp:3205) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::parser::Parser::CheckDistinctBindings (parser.cpp:3436) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::CompileBlock::$_2::operator (step_compiler.cpp:3155) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::ReadBorrow::Position (read_borrow.hpp:119) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 26 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::CompileBlock (step_compiler.cpp:3171) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::ChainFrame::Open (chain_frame.hpp:48) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2638) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::exec::CompileBlock (step_compiler.cpp:3169) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::ChainRunner::AcceptTupleAt (step_vm.cpp:3120) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2637) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::exec::CompileBound (step_compiler.cpp:3808) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:150) <- __libcpp_operator_new` | 22 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 20 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::exec::CompileBlock (step_compiler.cpp:3057) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::ReadBorrow::Position (read_borrow.hpp:119) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::parser::Parser::CheckDistinctBindings (parser.cpp:3436) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2640) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::exec::CompileBlock::$_2::operator (step_compiler.cpp:3155) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2641) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2637) <- __libcpp_operator_new` | 12 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:149) <- __libcpp_operator_new` | 11 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 10 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 9 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2640) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2641) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::parser::Parser::CheckDistinctBindings (parser.cpp:3435) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::CompileBlock::$_2::operator (step_compiler.cpp:3155) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::ReadBorrow::Position (read_borrow.hpp:119) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::CompileBlock (step_compiler.cpp:3056) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:688) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2637) <- __libcpp_operator_new` | 6 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 4 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:148) <- __libcpp_operator_new` | 4 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2640) <- __libcpp_operator_new` | 4 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2641) <- __libcpp_operator_new` | 4 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:146) <- __libcpp_operator_new` | 2 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::KwpSession::SendReady (kwp_session.cpp:441) <- __libcpp_operator_new` | 1 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:146) <- __libcpp_operator_new` | 1 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 4 | 7,680 | 0.960 | 5038 | 2642 | 4 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 195 B | kds_alloc_censu | 4 | 7,163 | 0.895 | 7163 | 0 | 4 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 7 B | kds_alloc_censu | 4 | 6,400 | 0.800 | 6400 | 0 | 8 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 11 B | kds_alloc_censu | 4 | 3,200 | 0.400 | 3200 | 0 | 4 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 4 | 2,642 | 0.330 | 558 | 2084 | 4 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 1,600 | 0.200 | 1600 | 0 | 6 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 160 B | kds_alloc_censu | 4 | 1,451 | 0.181 | 302 | 1149 | 4 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 194 B | kds_alloc_censu | 4 | 757 | 0.095 | 757 | 0 | 4 |

## cores = 4, n = 10000, range201 (8000 statements, 8 sessions, table overflow 0)

| kind | site | size | thread name | threads | allocs | / stmt | freed same thread | freed other thread | stacks |
|---|---|---|---|---|---|---|---|---|---|
| frame | `kds::server::CommandDispatcher::DispatchAsync` | 1,552 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| frame | `kds::exec::ExecuteChain [ramp inlined]` | 1,304 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| frame | `kds::exec::ChainRunner::RunWalkStep [ramp inlined]` | 576 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| frame | `kds::exec::ChainRunner::RunStep [ramp inlined]` | 416 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| frame | `kds::exec::ChainRunner::Run [ramp inlined]` | 376 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| frame | `kds::server::CommandDispatcher::AwaitStatementWaits [ramp inlined]` | 352 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| frame | `kds::server::SelectRun::Execute [ramp inlined]` | 200 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| frame | `kds::server::CommandDispatcher::CompleteSelect [ramp inlined]` | 192 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::WireResultSink::EncodeProjectedRow (kwp_session.cpp:292) <- __libcpp_operator_new` | 36 B | kds_alloc_censu | 4 | 1,608,000 | 201.000 | 1608000 | 0 | 8 |
| other | `kds::exec::StepPredicate* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 240 B | kds_alloc_censu | 4 | 16,000 | 2.000 | 16000 | 0 | 8 |
| other | `kds::exec::StepPredicate* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 120 B | kds_alloc_censu | 4 | 16,000 | 2.000 | 16000 | 0 | 8 |
| other | `kds::exec::ChainRunner::Run (step_vm.cpp:302) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 16,000 | 2.000 | 16000 | 0 | 16 |
| other | `kds::catalog::Schema::FindColumn (schema.cpp:52) <- __libcpp_operator_new` | 2 B | kds_alloc_censu | 4 | 16,000 | 2.000 | 16000 | 0 | 4 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 10 B | kds_alloc_censu | 4 | 12,800 | 1.600 | 12800 | 0 | 4 |
| other | `kds::server::WireResultSink::Emit (kwp_session.cpp:350) <- __libcpp_operator_new` | 9,216 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 7,246 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::WireResultSink::Seal (kwp_session.cpp:359) <- __libcpp_operator_new` | 7,238 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::WireResultSink::Emit (kwp_session.cpp:350) <- __libcpp_operator_new` | 4,608 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::CommandDispatcher::HandleSelect (command_dispatcher.cpp:13373) <- __libcpp_operator_new` | 2,448 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::WireResultSink::Emit (kwp_session.cpp:350) <- __libcpp_operator_new` | 2,304 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::WireResultSink::Emit (kwp_session.cpp:350) <- __libcpp_operator_new` | 1,152 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::parser::BoolExpr* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 976 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::parser::Condition* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 912 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::exec::CompileBound (step_compiler.cpp:3722) <- __libcpp_operator_new` | 704 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::WireResultSink::Emit (kwp_session.cpp:350) <- __libcpp_operator_new` | 576 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::parser::BoolExpr* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 488 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::parser::Condition* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 456 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:736) <- __libcpp_operator_new` | 312 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 7985 | 15 | 4 |
| other | `kds::server::WireResultSink::Emit (kwp_session.cpp:350) <- __libcpp_operator_new` | 288 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::ChainRunner::Run (step_vm.cpp:303) <- __libcpp_operator_new` | 240 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::TcpServer::SubmitStatement (tcp_server.cpp:840) <- std::__ndk1::unique_ptr std::__ndk1::make_unique[abi:ne210000]` | 160 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::WireResultSink::Emit (kwp_session.cpp:350) <- __libcpp_operator_new` | 144 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::ScanKernelTerm* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 128 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::DescribeFields (command_dispatcher.cpp:9595) <- __libcpp_operator_new` | 120 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2646) <- __libcpp_operator_new` | 96 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::WireResultSink::Emit (kwp_session.cpp:350) <- __libcpp_operator_new` | 72 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::CompileBlock (step_compiler.cpp:3096) <- __libcpp_operator_new` | 72 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:153) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::ScanKernelTerm* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2646) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::WireResultSink::EncodeProjectedRow (kwp_session.cpp:302) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::WireResultSink::Emit (kwp_session.cpp:350) <- __libcpp_operator_new` | 36 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::WireResultSink::Batch* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:153) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::ChainRunner::AcceptTupleAt (step_vm.cpp:3205) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 26 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::ChainRunner::AcceptTupleAt (step_vm.cpp:3120) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2646) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 20 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::DescribeStar (command_dispatcher.cpp:9643) <- __libcpp_operator_new` | 18 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:150) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::DescribeStar (command_dispatcher.cpp:9644) <- __libcpp_operator_new` | 12 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::DescribeStar (command_dispatcher.cpp:9645) <- __libcpp_operator_new` | 12 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 10 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 9 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::parser::Parser::CheckDistinctBindings (parser.cpp:3435) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::ChainFrame::Open (chain_frame.hpp:48) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:149) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::ReadBorrow::Position (read_borrow.hpp:119) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::CompileBlock (step_compiler.cpp:3056) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:688) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 4 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:148) <- __libcpp_operator_new` | 4 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:146) <- __libcpp_operator_new` | 2 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::CompileBound (step_compiler.cpp:4256) <- __libcpp_operator_new` | 2 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::KwpSession::SendReady (kwp_session.cpp:441) <- __libcpp_operator_new` | 1 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:146) <- __libcpp_operator_new` | 1 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 7 B | kds_alloc_censu | 4 | 6,400 | 0.800 | 6400 | 0 | 8 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:650) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 4 | 4,095 | 0.512 | 4081 | 9 | 4 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:719) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 4 | 4,095 | 0.512 | 4086 | 9 | 4 |
| other | `kds::server::KwpSession::OnExecute (kwp_session.cpp:829) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 4 | 4,095 | 0.512 | 4081 | 9 | 4 |
| other | `kds::server::KwpSession::OnExecute (kwp_session.cpp:829) <- __libcpp_operator_new` | 72 B | kds_alloc_censu | 4 | 3,905 | 0.488 | 3896 | 6 | 4 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:650) <- __libcpp_operator_new` | 72 B | kds_alloc_censu | 4 | 3,905 | 0.488 | 3896 | 6 | 4 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:719) <- __libcpp_operator_new` | 72 B | kds_alloc_censu | 4 | 3,905 | 0.488 | 3899 | 6 | 4 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 70 B | kds_alloc_censu | 4 | 3,905 | 0.488 | 3905 | 0 | 4 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 68 B | kds_alloc_censu | 4 | 3,523 | 0.440 | 3523 | 0 | 4 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 11 B | kds_alloc_censu | 4 | 3,200 | 0.400 | 3200 | 0 | 4 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 1,600 | 0.200 | 1600 | 0 | 7 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 4 | 838 | 0.105 | 325 | 513 | 4 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 4 | 513 | 0.064 | 89 | 424 | 4 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 160 B | kds_alloc_censu | 4 | 354 | 0.044 | 80 | 274 | 4 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 66 B | kds_alloc_censu | 4 | 206 | 0.026 | 206 | 0 | 4 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 67 B | kds_alloc_censu | 4 | 169 | 0.021 | 169 | 0 | 4 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 69 B | kds_alloc_censu | 4 | 163 | 0.020 | 163 | 0 | 4 |

## cores = 4, n = 1000, update1_group (8000 statements, 8 sessions, table overflow 0)

| kind | site | size | thread name | threads | allocs | / stmt | freed same thread | freed other thread | stacks |
|---|---|---|---|---|---|---|---|---|---|
| frame | `kds::server::CommandDispatcher::DispatchAsync` | 1,552 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 7 |
| other | `kds::catalog::Schema::FindColumn (schema.cpp:52) <- __libcpp_operator_new` | 2 B | kds_alloc_censu | 4 | 32,000 | 4.000 | 32000 | 0 | 24 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 4 | 16,000 | 2.000 | 16000 | 0 | 8 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 10 B | kds_alloc_censu | 4 | 12,800 | 1.600 | 12800 | 0 | 4 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 4 | 10,902 | 1.363 | 10138 | 764 | 8 |
| other | `kds::parser::Condition* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 456 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:736) <- __libcpp_operator_new` | 312 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 7991 | 9 | 4 |
| other | `kds::server::CommandDispatcher::UpdateParsed (command_dispatcher.cpp:16813) <- __libcpp_operator_new` | 240 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::CommandDispatcher::WriteWalk::WriteWalk (command_dispatcher.cpp:15895) <- __libcpp_operator_new` | 240 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::txn::TransactionManager::Begin (manager.cpp:146) <- make_unique` | 168 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::TcpServer::SubmitStatement (tcp_server.cpp:840) <- std::__ndk1::unique_ptr std::__ndk1::make_unique[abi:ne210000]` | 160 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 7 |
| other | `kds::parser::Assignment* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 128 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::exec::StepPredicate* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 120 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::exec::CompileAssignments (step_compiler.cpp:2700) <- __libcpp_operator_new` | 104 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::CommandDispatcher::UpdateParsed (command_dispatcher.cpp:16776) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::txn::UndoLog::LogUndoWrite (undo_log.cpp:55) <- __libcpp_operator_new` | 72 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::exec::OneRelationScope (step_compiler.cpp:2796) <- __libcpp_operator_new` | 72 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::txn::TrailEntry* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::txn::UndoLog::LogUndoWrite (undo_log.cpp:52) <- __libcpp_operator_new` | 52 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::CommandDispatcher::UpdateParsed::$_6::operator (command_dispatcher.cpp:17149) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:650) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 7983 | 9 | 4 |
| other | `kds::server::KwpSession::OnExecute (kwp_session.cpp:829) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 7983 | 9 | 4 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:719) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 7991 | 9 | 4 |
| other | `kds::server::CommandDispatcher::UpdateParsed::$_6::operator (command_dispatcher.cpp:17282) <- __libcpp_operator_new` | 44 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::txn::InstanceVisibility::PublishCommit (instance_visibility.cpp:340) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 1941 | 2075 | 4 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 29 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 26 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::EncodeAssigned (row_codec.cpp:1032) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::CommandDispatcher::WriteWalk::Judge (command_dispatcher.cpp:15958) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::txn::TransactionManager::NoteOverwrite (manager.cpp:241) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::CommandDispatcher::UpdateParsed (command_dispatcher.cpp:16777) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 13 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 9 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:688) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::exec::ChainFrame::Open (chain_frame.hpp:48) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::exec::CompileAssignments (step_compiler.cpp:2717) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::CommandDispatcher::WriteWalk::WriteWalk (command_dispatcher.cpp:15894) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::ReadBorrow::Position (read_borrow.hpp:119) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 4 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::KwpSession::SendReady (kwp_session.cpp:441) <- __libcpp_operator_new` | 1 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 7 B | kds_alloc_censu | 4 | 6,400 | 0.800 | 6400 | 0 | 8 |
| other | `kds::wal::FileLogDevice::SyncTimed (file_log_device.cpp:767) <- __libcpp_operator_new` | 16 B | kds-wal-writer | 1 | 5,583 | 0.698 | 5583 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 50 B | kds_alloc_censu | 4 | 3,601 | 0.450 | 3601 | 0 | 4 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 51 B | kds_alloc_censu | 4 | 3,594 | 0.449 | 3594 | 0 | 4 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 11 B | kds_alloc_censu | 4 | 3,200 | 0.400 | 3200 | 0 | 4 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 4 | 2,902 | 0.363 | 2387 | 515 | 8 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 1,600 | 0.200 | 1600 | 0 | 7 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 160 B | kds_alloc_censu | 4 | 977 | 0.122 | 217 | 760 | 8 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 49 B | kds_alloc_censu | 4 | 703 | 0.088 | 703 | 0 | 4 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 320 B | kds_alloc_censu | 4 | 401 | 0.050 | 90 | 311 | 8 |
