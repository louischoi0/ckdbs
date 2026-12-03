Run started 2026-12-03 04:32:22 UTC, 572.1 s; K = 1000 statements a session, warm-up 200.

## Per statement, by shape

Every site of a window, listed below or not.

| cores | rows | shape | statements | frames a statement | other allocations a statement | all a statement | frame bytes a statement | all bytes a statement | bytes a statement at listed sites | frees on another thread | of them frames | frames not freed in the window |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| 1 | - | idle 2.0 s | 0 | 0 frames in all | 2 allocations in all | 2 in all | - | - | - | 0 frees | 0 frames | 0 frames |
| 1 | 1,000 | `point` | 1,000 | 0.00 frames | 59.05 allocations | 59.05 allocations | 2 B | 13,914 B | 5,956 B | 0 frees | 0 frames | 4 frames |
| 1 | 1,000 | `insert1` | 1,000 | 0.00 frames | 49.30 allocations | 49.30 allocations | 0 B | 3,240 B | 2,785 B | 0 frees | 0 frames | 0 frames |
| 1 | 1,000 | `named` | 800 | 0.00 frames | 41.88 allocations | 41.88 allocations | 0 B | 3,088 B | 2,610 B | 0 frees | 0 frames | 0 frames |
| 1 | 1,000 | `ixinsert` | 1,000 | 0.00 frames | 52.46 allocations | 52.46 allocations | 0 B | 7,186 B | 2,858 B | 0 frees | 0 frames | 0 frames |
| 1 | 1,000 | `update1` | 1,000 | 0.00 frames | 51.29 allocations | 51.29 allocations | 0 B | 3,587 B | 3,206 B | 0 frees | 0 frames | 0 frames |
| 1 | 1,000 | `named_point` | 1,000 | 0.00 frames | 57.00 allocations | 57.00 allocations | 0 B | 6,400 B | 6,019 B | 0 frees | 0 frames | 0 frames |
| 1 | 1,000 | `join_point` | 1,000 | 0.00 frames | 120.05 allocations | 120.05 allocations | 0 B | 16,869 B | 12,770 B | 0 frees | 0 frames | 0 frames |
| 1 | 1,000 | `range201` | 1,000 | 0.00 frames | 274.06 allocations | 274.06 allocations | 0 B | 56,928 B | 48,966 B | 0 frees | 0 frames | 0 frames |
| 1 | 10,000 | `point` | 1,000 | 0.00 frames | 59.07 allocations | 59.07 allocations | 0 B | 10,216 B | 5,956 B | 0 frees | 0 frames | 0 frames |
| 1 | 10,000 | `insert1` | 1,000 | 0.00 frames | 49.55 allocations | 49.55 allocations | 0 B | 7,078 B | 2,801 B | 0 frees | 0 frames | 0 frames |
| 1 | 10,000 | `named` | 1,000 | 0.00 frames | 41.75 allocations | 41.75 allocations | 0 B | 3,123 B | 2,612 B | 0 frees | 0 frames | 0 frames |
| 1 | 10,000 | `ixinsert` | 1,000 | 0.00 frames | 52.52 allocations | 52.52 allocations | 0 B | 6,583 B | 4,248 B | 0 frees | 0 frames | 0 frames |
| 1 | 10,000 | `update1` | 1,000 | 0.00 frames | 51.51 allocations | 51.51 allocations | 0 B | 7,621 B | 3,219 B | 0 frees | 0 frames | 0 frames |
| 1 | 10,000 | `named_point` | 1,000 | 0.00 frames | 57.10 allocations | 57.10 allocations | 0 B | 10,789 B | 6,030 B | 0 frees | 0 frames | 0 frames |
| 1 | 10,000 | `join_point` | 1,000 | 0.00 frames | 120.08 allocations | 120.08 allocations | 0 B | 17,385 B | 12,779 B | 0 frees | 0 frames | 0 frames |
| 1 | 10,000 | `range201` | 1,000 | 0.00 frames | 274.12 allocations | 274.12 allocations | 0 B | 60,567 B | 48,979 B | 0 frees | 0 frames | 0 frames |
| 1 | 1,000 | `update1_group` | 1,000 | 0.00 frames | 52.01 allocations | 52.01 allocations | 0 B | 7,898 B | 3,191 B | 0 frees | 0 frames | 0 frames |
| 4 | - | idle 2.0 s | 0 | 0 frames in all | 2 allocations in all | 2 in all | - | - | - | 0 frees | 0 frames | 0 frames |
| 4 | 1,000 | `point` | 8,000 | 0.00 frames | 58.66 allocations | 58.66 allocations | 2 B | 7,470 B | 5,972 B | 4,386 frees | 0 frames | 19 frames |
| 4 | 1,000 | `insert1` | 8,000 | 0.00 frames | 48.33 allocations | 48.33 allocations | 0 B | 4,844 B | 2,788 B | 8,265 frees | 0 frames | 2 frames |
| 4 | 1,000 | `named` | 752 | 0.00 frames | 41.22 allocations | 41.23 allocations | 7 B | 3,132 B | 2,621 B | 499 frees | 0 frames | 3 frames |
| 4 | 1,000 | `ixinsert` | 8,000 | 0.00 frames | 51.16 allocations | 51.16 allocations | 0 B | 4,830 B | 2,836 B | 9,451 frees | 0 frames | 1 frames |
| 4 | 1,000 | `update1` | 8,000 | 0.00 frames | 49.57 allocations | 49.57 allocations | 0 B | 4,679 B | 3,129 B | 7,750 frees | 0 frames | 0 frames |
| 4 | 1,000 | `named_point` | 8,000 | 0.00 frames | 56.80 allocations | 56.80 allocations | 0 B | 7,919 B | 6,037 B | 4,532 frees | 0 frames | 0 frames |
| 4 | 1,000 | `join_point` | 8,000 | 0.00 frames | 117.97 allocations | 117.97 allocations | 0 B | 15,631 B | 12,733 B | 6,314 frees | 0 frames | 2 frames |
| 4 | 1,000 | `range201` | 8,000 | 0.00 frames | 273.10 allocations | 273.10 allocations | 0 B | 56,022 B | 48,927 B | 294 frees | 0 frames | 12 frames |
| 4 | 10,000 | `point` | 8,000 | 0.00 frames | 58.71 allocations | 58.71 allocations | 0 B | 7,964 B | 5,972 B | 4,459 frees | 0 frames | 1 frames |
| 4 | 10,000 | `insert1` | 8,000 | 0.00 frames | 48.27 allocations | 48.27 allocations | 0 B | 4,698 B | 2,790 B | 7,322 frees | 0 frames | 0 frames |
| 4 | 10,000 | `named` | 8,000 | 0.00 frames | 40.41 allocations | 40.41 allocations | 0 B | 4,670 B | 2,778 B | 8,280 frees | 0 frames | 0 frames |
| 4 | 10,000 | `ixinsert` | 8,000 | 0.00 frames | 51.22 allocations | 51.22 allocations | 0 B | 6,684 B | 2,852 B | 8,236 frees | 0 frames | 0 frames |
| 4 | 10,000 | `update1` | 8,000 | 0.00 frames | 49.76 allocations | 49.76 allocations | 0 B | 5,201 B | 3,329 B | 7,940 frees | 0 frames | 0 frames |
| 4 | 10,000 | `named_point` | 8,000 | 0.00 frames | 56.83 allocations | 56.83 allocations | 0 B | 8,048 B | 6,038 B | 4,530 frees | 0 frames | 1 frames |
| 4 | 10,000 | `join_point` | 8,000 | 0.00 frames | 118.04 allocations | 118.04 allocations | 0 B | 15,642 B | 12,749 B | 6,733 frees | 0 frames | 0 frames |
| 4 | 10,000 | `range201` | 8,000 | 0.00 frames | 273.13 allocations | 273.13 allocations | 0 B | 56,054 B | 48,943 B | 398 frees | 0 frames | 0 frames |
| 4 | 1,000 | `update1_group` | 8,000 | 0.00 frames | 50.55 allocations | 50.55 allocations | 3 B | 4,787 B | 3,139 B | 7,343 frees | 0 frames | 22 frames |

## cores = 1, n = 0, idle (0 statements, 0 sessions, table overflow 0)

| kind | site | size | thread name | threads | allocs | / stmt | freed same thread | freed other thread | stacks |
|---|---|---|---|---|---|---|---|---|---|
| other | `kds::stats::PlanStats::Merge (plan_stats.cpp:481) <- __libcpp_operator_new` | 126,976 B | kds_alloc_censu | 1 | 2 | 2.000 | 2 | 0 | 1 |

## cores = 1, n = 1000, point (1000 statements, 1 sessions, table overflow 0)

| kind | site | size | thread name | threads | allocs | / stmt | freed same thread | freed other thread | stacks |
|---|---|---|---|---|---|---|---|---|---|
| frame | `ExecuteChain [cache miss, block]` | 1,424 B | kds_alloc_censu | 1 | 1 | 0.001 | 0 | 0 | 1 |
| frame | `Run [cache miss, block]` | 400 B | kds_alloc_censu | 1 | 1 | 0.001 | 0 | 0 | 1 |
| frame | `ParkOnDataSyncTicket [cache miss, block]` | 272 B | kds_alloc_censu | 1 | 1 | 0.001 | 0 | 0 | 1 |
| frame | `CollectSliced [cache miss, block]` | 272 B | kds_alloc_censu | 1 | 1 | 0.001 | 0 | 0 | 1 |
| other | `kds::exec::StepPredicate* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 120 B | kds_alloc_censu | 1 | 2,000 | 2.000 | 2000 | 0 | 2 |
| other | `kds::exec::ChainRunner::Run (step_vm.cpp:302) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 2,000 | 2.000 | 2000 | 0 | 2 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 10 B | kds_alloc_censu | 1 | 1,600 | 1.600 | 1600 | 0 | 1 |
| other | `kds::server::CommandDispatcher::HandleSelect (command_dispatcher.cpp:13380) <- __libcpp_operator_new` | 2,448 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileBound (step_compiler.cpp:3722) <- __libcpp_operator_new` | 704 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::Condition* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 456 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:736) <- __libcpp_operator_new` | 312 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ChainRunner::Run (step_vm.cpp:303) <- __libcpp_operator_new` | 240 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::TcpServer::SubmitStatement (tcp_server.cpp:840) <- std::__ndk1::unique_ptr std::__ndk1::make_unique[abi:ne210000]` | 160 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::DescribeFields (command_dispatcher.cpp:9602) <- __libcpp_operator_new` | 120 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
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
| other | `kds::server::WireResultSink::Emit (kwp_session.cpp:350) <- __libcpp_operator_new` | 36 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::WireResultSink::EncodeProjectedRow (kwp_session.cpp:292) <- __libcpp_operator_new` | 36 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:153) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::WireResultSink::Batch* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ChainRunner::AcceptTupleAt (step_vm.cpp:3205) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 26 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ChainRunner::AcceptTupleAt (step_vm.cpp:3120) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2646) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 20 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::DescribeStar (command_dispatcher.cpp:9650) <- __libcpp_operator_new` | 18 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:150) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::DescribeStar (command_dispatcher.cpp:9652) <- __libcpp_operator_new` | 12 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::DescribeStar (command_dispatcher.cpp:9651) <- __libcpp_operator_new` | 12 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 10 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 9 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:149) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ChainFrame::Open (chain_frame.hpp:48) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::Parser::CheckDistinctBindings (parser.cpp:3435) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:688) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::ReadBorrow::Position (read_borrow.hpp:119) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileBlock (step_compiler.cpp:3056) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 4 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:148) <- __libcpp_operator_new` | 4 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:146) <- __libcpp_operator_new` | 2 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileBound (step_compiler.cpp:4256) <- __libcpp_operator_new` | 2 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::catalog::Schema::FindColumn (schema.cpp:52) <- __libcpp_operator_new` | 2 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::SendReady (kwp_session.cpp:441) <- __libcpp_operator_new` | 1 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:146) <- __libcpp_operator_new` | 1 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:719) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 997 | 0.997 | 997 | 0 | 1 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:650) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 997 | 0.997 | 996 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 7 B | kds_alloc_censu | 1 | 800 | 0.800 | 800 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 514 | 0.514 | 514 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 47 B | kds_alloc_censu | 1 | 438 | 0.438 | 438 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 11 B | kds_alloc_censu | 1 | 400 | 0.400 | 400 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 200 | 0.200 | 200 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 46 B | kds_alloc_censu | 1 | 45 | 0.045 | 45 | 0 | 1 |

## cores = 1, n = 1000, insert1 (1000 statements, 1 sessions, table overflow 0)

| kind | site | size | thread name | threads | allocs | / stmt | freed same thread | freed other thread | stacks |
|---|---|---|---|---|---|---|---|---|---|
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 1 | 2,000 | 2.000 | 2000 | 0 | 2 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 1 | 2,000 | 2.000 | 2000 | 0 | 2 |
| other | `kds::catalog::Schema::FindColumn (schema.cpp:52) <- __libcpp_operator_new` | 2 B | kds_alloc_censu | 1 | 2,000 | 2.000 | 2000 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 10 B | kds_alloc_censu | 1 | 1,600 | 1.600 | 1600 | 0 | 1 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:736) <- __libcpp_operator_new` | 312 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::NormalizeInsertRows (command_dispatcher.cpp:8079) <- __libcpp_operator_new` | 240 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::TransactionManager::Begin (manager.cpp:146) <- make_unique` | 168 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::AstValue* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 160 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::TcpServer::SubmitStatement (tcp_server.cpp:840) <- std::__ndk1::unique_ptr std::__ndk1::make_unique[abi:ne210000]` | 160 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::catalog::LogCatRow (catalog.cpp:283) <- __libcpp_operator_new` | 128 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::AstValue* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::TrailEntry* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::IndexColumnRef* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::NormalizeInsertRows (command_dispatcher.cpp:8079) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::Parser::ParseDeclaredColumnList (parser.cpp:2125) <- (shared library)` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::CommandDispatcher::InsertParsed (command_dispatcher.cpp:10532) <- (shared library)` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::Parser::ParseDeclaredColumnList (parser.cpp:2095) <- (shared library)` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::CommandDispatcher::InsertOneRow::$_4::operator (command_dispatcher.cpp:11288) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnStatementComplete (kwp_session.cpp:924) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::UndoLog::LogUndoWrite (undo_log.cpp:55) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::storage::PageRef* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 2 |
| other | `kds::txn::InstanceVisibility::PublishCommit (instance_visibility.cpp:340) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 918 | 0 | 1 |
| other | `kds::parser::IndexColumnRef* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::UndoLog::LogUndoWrite (undo_log.cpp:52) <- __libcpp_operator_new` | 28 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::Parser::ParseInsert (parser.cpp:2751) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::EncodeRow (row_codec.cpp:981) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::NormalizeInsertRows (command_dispatcher.cpp:8079) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 9 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:688) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::ReadBorrow::Position (read_borrow.hpp:119) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 4 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::SendReady (kwp_session.cpp:441) <- __libcpp_operator_new` | 1 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::CommandDispatcher::LogInsert (command_dispatcher.cpp:9329) <- __libcpp_operator_new` | 44 B | kds_alloc_censu | 1 | 994 | 0.994 | 994 | 0 | 1 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:650) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 1 | 990 | 0.990 | 989 | 0 | 1 |
| other | `kds::server::KwpSession::OnExecute (kwp_session.cpp:829) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 1 | 990 | 0.990 | 989 | 0 | 1 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:719) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 1 | 990 | 0.990 | 990 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 57 B | kds_alloc_censu | 1 | 900 | 0.900 | 900 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 7 B | kds_alloc_censu | 1 | 800 | 0.800 | 800 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 92 B | kds_alloc_censu | 1 | 544 | 0.544 | 544 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 62 B | kds_alloc_censu | 1 | 544 | 0.544 | 544 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 46 B | kds_alloc_censu | 1 | 544 | 0.544 | 544 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 11 B | kds_alloc_censu | 1 | 400 | 0.400 | 400 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 94 B | kds_alloc_censu | 1 | 396 | 0.396 | 396 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 63 B | kds_alloc_censu | 1 | 396 | 0.396 | 396 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 47 B | kds_alloc_censu | 1 | 396 | 0.396 | 396 | 0 | 1 |
| other | `kds::wal::FileLogDevice::SyncTimed (file_log_device.cpp:767) <- __libcpp_operator_new` | 16 B | kds-wal-writer | 1 | 252 | 0.252 | 252 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 200 | 0.200 | 200 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 55 B | kds_alloc_censu | 1 | 90 | 0.090 | 90 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 90 B | kds_alloc_censu | 1 | 60 | 0.060 | 60 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 61 B | kds_alloc_censu | 1 | 60 | 0.060 | 60 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 45 B | kds_alloc_censu | 1 | 60 | 0.060 | 60 | 0 | 1 |

## cores = 1, n = 1000, named (800 statements, 1 sessions, table overflow 0)

| kind | site | size | thread name | threads | allocs | / stmt | freed same thread | freed other thread | stacks |
|---|---|---|---|---|---|---|---|---|---|
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 1 | 1,600 | 2.000 | 1600 | 0 | 2 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 1 | 1,600 | 2.000 | 1600 | 0 | 2 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 10 B | kds_alloc_censu | 1 | 1,600 | 2.000 | 1600 | 0 | 1 |
| other | `kds::parser::AstValue* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 320 B | kds_alloc_censu | 1 | 800 | 1.000 | 800 | 0 | 1 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:736) <- __libcpp_operator_new` | 312 B | kds_alloc_censu | 1 | 800 | 1.000 | 800 | 0 | 1 |
| other | `kds::txn::TransactionManager::Begin (manager.cpp:146) <- make_unique` | 168 B | kds_alloc_censu | 1 | 800 | 1.000 | 800 | 0 | 1 |
| other | `kds::server::CommandDispatcher::InsertOneRow (command_dispatcher.cpp:11137) <- __libcpp_operator_new` | 160 B | kds_alloc_censu | 1 | 800 | 1.000 | 800 | 0 | 1 |
| other | `kds::parser::AstValue* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 160 B | kds_alloc_censu | 1 | 800 | 1.000 | 800 | 0 | 1 |
| other | `kds::server::TcpServer::SubmitStatement (tcp_server.cpp:840) <- std::__ndk1::unique_ptr std::__ndk1::make_unique[abi:ne210000]` | 160 B | kds_alloc_censu | 1 | 800 | 1.000 | 800 | 0 | 1 |
| other | `kds::parser::AstValue* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 1 | 800 | 1.000 | 800 | 0 | 1 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 1 | 800 | 1.000 | 800 | 0 | 1 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 1 | 800 | 1.000 | 800 | 0 | 1 |
| other | `kds::txn::TrailEntry* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 1 | 800 | 1.000 | 800 | 0 | 1 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:719) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 800 | 1.000 | 800 | 0 | 1 |
| other | `kds::server::KwpSession::OnExecute (kwp_session.cpp:829) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 800 | 1.000 | 799 | 0 | 1 |
| other | `kds::server::CommandDispatcher::InsertOneRow::$_4::operator (command_dispatcher.cpp:11288) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 800 | 1.000 | 800 | 0 | 1 |
| other | `kds::server::KwpSession::OnStatementComplete (kwp_session.cpp:924) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 800 | 1.000 | 800 | 0 | 1 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:650) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 800 | 1.000 | 799 | 0 | 1 |
| other | `kds::txn::UndoLog::LogUndoWrite (undo_log.cpp:55) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 800 | 1.000 | 800 | 0 | 1 |
| other | `kds::txn::InstanceVisibility::PublishCommit (instance_visibility.cpp:340) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 800 | 1.000 | 737 | 0 | 1 |
| other | `kds::storage::PageRef* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 800 | 1.000 | 800 | 0 | 2 |
| other | `kds::txn::UndoLog::LogUndoWrite (undo_log.cpp:52) <- __libcpp_operator_new` | 28 B | kds_alloc_censu | 1 | 800 | 1.000 | 800 | 0 | 1 |
| other | `kds::parser::Parser::ParseInsert (parser.cpp:2751) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 800 | 1.000 | 800 | 0 | 1 |
| other | `kds::exec::EncodeRow (row_codec.cpp:981) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 800 | 1.000 | 800 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 1 | 800 | 1.000 | 800 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 9 B | kds_alloc_censu | 1 | 800 | 1.000 | 800 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 800 | 1.000 | 800 | 0 | 1 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:688) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 800 | 1.000 | 800 | 0 | 1 |
| other | `kds::server::ReadBorrow::Position (read_borrow.hpp:119) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 800 | 1.000 | 800 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 7 B | kds_alloc_censu | 1 | 800 | 1.000 | 800 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 4 B | kds_alloc_censu | 1 | 800 | 1.000 | 800 | 0 | 1 |
| other | `kds::server::KwpSession::SendReady (kwp_session.cpp:441) <- __libcpp_operator_new` | 1 B | kds_alloc_censu | 1 | 800 | 1.000 | 800 | 0 | 1 |
| other | `kds::server::CommandDispatcher::LogInsert (command_dispatcher.cpp:9329) <- __libcpp_operator_new` | 44 B | kds_alloc_censu | 1 | 797 | 0.996 | 797 | 0 | 1 |
| other | `kds::server::CommandDispatcher::InsertParsed (command_dispatcher.cpp:10532) <- (shared library)` | 48 B | kds_alloc_censu | 1 | 796 | 0.995 | 796 | 0 | 1 |
| other | `kds::btree::CollectKeyed (btree.cpp:769) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 498 | 0.623 | 498 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 50 B | kds_alloc_censu | 1 | 414 | 0.517 | 414 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 92 B | kds_alloc_censu | 1 | 389 | 0.486 | 389 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 62 B | kds_alloc_censu | 1 | 389 | 0.486 | 389 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 46 B | kds_alloc_censu | 1 | 389 | 0.486 | 389 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 49 B | kds_alloc_censu | 1 | 349 | 0.436 | 349 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 90 B | kds_alloc_censu | 1 | 261 | 0.326 | 261 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 61 B | kds_alloc_censu | 1 | 261 | 0.326 | 261 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 45 B | kds_alloc_censu | 1 | 261 | 0.326 | 261 | 0 | 1 |
| other | `kds::wal::FileLogDevice::SyncTimed (file_log_device.cpp:767) <- __libcpp_operator_new` | 16 B | kds-wal-writer | 1 | 174 | 0.217 | 174 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 94 B | kds_alloc_censu | 1 | 88 | 0.110 | 88 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 63 B | kds_alloc_censu | 1 | 88 | 0.110 | 88 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 47 B | kds_alloc_censu | 1 | 88 | 0.110 | 88 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 88 B | kds_alloc_censu | 1 | 57 | 0.071 | 57 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 60 B | kds_alloc_censu | 1 | 57 | 0.071 | 57 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 44 B | kds_alloc_censu | 1 | 57 | 0.071 | 57 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 33 | 0.041 | 33 | 0 | 1 |

## cores = 1, n = 1000, ixinsert (1000 statements, 1 sessions, table overflow 0)

| kind | site | size | thread name | threads | allocs | / stmt | freed same thread | freed other thread | stacks |
|---|---|---|---|---|---|---|---|---|---|
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 1 | 2,000 | 2.000 | 2000 | 0 | 2 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 1 | 2,000 | 2.000 | 2000 | 0 | 2 |
| other | `kds::storage::PageRef* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 2,000 | 2.000 | 2000 | 0 | 4 |
| other | `kds::catalog::Schema::FindColumn (schema.cpp:52) <- __libcpp_operator_new` | 2 B | kds_alloc_censu | 1 | 2,000 | 2.000 | 2000 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 10 B | kds_alloc_censu | 1 | 1,600 | 1.600 | 1600 | 0 | 1 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:736) <- __libcpp_operator_new` | 312 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::NormalizeInsertRows (command_dispatcher.cpp:8079) <- __libcpp_operator_new` | 240 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::TransactionManager::Begin (manager.cpp:146) <- make_unique` | 168 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::AstValue* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 160 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::TcpServer::SubmitStatement (tcp_server.cpp:840) <- std::__ndk1::unique_ptr std::__ndk1::make_unique[abi:ne210000]` | 160 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::catalog::LogCatRow (catalog.cpp:283) <- __libcpp_operator_new` | 128 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::AstValue* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::TrailEntry* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::IndexColumnRef* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 57 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:650) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 999 | 0 | 1 |
| other | `kds::server::KwpSession::OnExecute (kwp_session.cpp:829) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 999 | 0 | 1 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:719) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::NormalizeInsertRows (command_dispatcher.cpp:8079) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::Parser::ParseDeclaredColumnList (parser.cpp:2125) <- (shared library)` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::CommandDispatcher::InsertParsed (command_dispatcher.cpp:10532) <- (shared library)` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::Parser::ParseDeclaredColumnList (parser.cpp:2095) <- (shared library)` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::CommandDispatcher::InsertOneRow::$_4::operator (command_dispatcher.cpp:11288) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnStatementComplete (kwp_session.cpp:924) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::UndoLog::LogUndoWrite (undo_log.cpp:55) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::InstanceVisibility::PublishCommit (instance_visibility.cpp:340) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 939 | 0 | 1 |
| other | `kds::parser::IndexColumnRef* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::UndoLog::LogUndoWrite (undo_log.cpp:52) <- __libcpp_operator_new` | 28 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::Parser::ParseInsert (parser.cpp:2751) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::EncodeRow (row_codec.cpp:981) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::NormalizeInsertRows (command_dispatcher.cpp:8079) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::AppendIndexEntry (index_maintain.cpp:255) <- __libcpp_operator_new` | 17 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 9 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:688) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::ReadBorrow::Position (read_borrow.hpp:119) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 4 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::SendReady (kwp_session.cpp:441) <- __libcpp_operator_new` | 1 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::CommandDispatcher::LogIndexWrite (command_dispatcher.cpp:9185) <- __libcpp_operator_new` | 21 B | kds_alloc_censu | 1 | 996 | 0.996 | 996 | 0 | 1 |
| other | `kds::server::CommandDispatcher::LogInsert (command_dispatcher.cpp:9329) <- __libcpp_operator_new` | 44 B | kds_alloc_censu | 1 | 994 | 0.994 | 994 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 7 B | kds_alloc_censu | 1 | 800 | 0.800 | 800 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 92 B | kds_alloc_censu | 1 | 544 | 0.544 | 544 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 62 B | kds_alloc_censu | 1 | 544 | 0.544 | 544 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 46 B | kds_alloc_censu | 1 | 544 | 0.544 | 544 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 11 B | kds_alloc_censu | 1 | 400 | 0.400 | 400 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 94 B | kds_alloc_censu | 1 | 396 | 0.396 | 396 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 63 B | kds_alloc_censu | 1 | 396 | 0.396 | 396 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 47 B | kds_alloc_censu | 1 | 396 | 0.396 | 396 | 0 | 1 |
| other | `kds::wal::FileLogDevice::SyncTimed (file_log_device.cpp:767) <- __libcpp_operator_new` | 16 B | kds-wal-writer | 1 | 270 | 0.270 | 270 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 200 | 0.200 | 200 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 90 B | kds_alloc_censu | 1 | 60 | 0.060 | 60 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 61 B | kds_alloc_censu | 1 | 60 | 0.060 | 60 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 45 B | kds_alloc_censu | 1 | 60 | 0.060 | 60 | 0 | 1 |

## cores = 1, n = 1000, update1 (1000 statements, 1 sessions, table overflow 0)

| kind | site | size | thread name | threads | allocs | / stmt | freed same thread | freed other thread | stacks |
|---|---|---|---|---|---|---|---|---|---|
| other | `kds::catalog::Schema::FindColumn (schema.cpp:52) <- __libcpp_operator_new` | 2 B | kds_alloc_censu | 1 | 4,000 | 4.000 | 4000 | 0 | 4 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 1 | 2,000 | 2.000 | 2000 | 0 | 2 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 1 | 2,000 | 2.000 | 2000 | 0 | 2 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 10 B | kds_alloc_censu | 1 | 1,600 | 1.600 | 1600 | 0 | 1 |
| other | `kds::parser::Condition* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 456 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:736) <- __libcpp_operator_new` | 312 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::CommandDispatcher::WriteWalk::WriteWalk (command_dispatcher.cpp:15902) <- __libcpp_operator_new` | 240 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::CommandDispatcher::UpdateParsed (command_dispatcher.cpp:16820) <- __libcpp_operator_new` | 240 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::TransactionManager::Begin (manager.cpp:146) <- make_unique` | 168 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::TcpServer::SubmitStatement (tcp_server.cpp:840) <- std::__ndk1::unique_ptr std::__ndk1::make_unique[abi:ne210000]` | 160 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::Assignment* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 128 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::StepPredicate* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 120 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileAssignments (step_compiler.cpp:2700) <- __libcpp_operator_new` | 104 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::CommandDispatcher::UpdateParsed (command_dispatcher.cpp:16783) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::UndoLog::LogUndoWrite (undo_log.cpp:55) <- __libcpp_operator_new` | 72 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::OneRelationScope (step_compiler.cpp:2796) <- __libcpp_operator_new` | 72 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::TrailEntry* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::UndoLog::LogUndoWrite (undo_log.cpp:52) <- __libcpp_operator_new` | 52 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::CommandDispatcher::UpdateParsed::$_6::operator (command_dispatcher.cpp:17156) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::CommandDispatcher::UpdateParsed::$_6::operator (command_dispatcher.cpp:17289) <- __libcpp_operator_new` | 44 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::InstanceVisibility::PublishCommit (instance_visibility.cpp:340) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 896 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 29 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 26 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::CommandDispatcher::WriteWalk::Judge (command_dispatcher.cpp:15965) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::EncodeAssigned (row_codec.cpp:1032) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::TransactionManager::NoteOverwrite (manager.cpp:241) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::CommandDispatcher::UpdateParsed (command_dispatcher.cpp:16784) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 13 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 9 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:688) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileAssignments (step_compiler.cpp:2717) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ChainFrame::Open (chain_frame.hpp:48) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::CommandDispatcher::WriteWalk::WriteWalk (command_dispatcher.cpp:15901) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::ReadBorrow::Position (read_borrow.hpp:119) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 4 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::SendReady (kwp_session.cpp:441) <- __libcpp_operator_new` | 1 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:650) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 1 | 911 | 0.911 | 910 | 0 | 1 |
| other | `kds::server::KwpSession::OnExecute (kwp_session.cpp:829) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 1 | 911 | 0.911 | 910 | 0 | 1 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:719) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 1 | 911 | 0.911 | 911 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 7 B | kds_alloc_censu | 1 | 800 | 0.800 | 800 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 55 B | kds_alloc_censu | 1 | 457 | 0.457 | 457 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 54 B | kds_alloc_censu | 1 | 454 | 0.454 | 454 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 11 B | kds_alloc_censu | 1 | 400 | 0.400 | 400 | 0 | 1 |
| other | `kds::wal::FileLogDevice::SyncTimed (file_log_device.cpp:767) <- __libcpp_operator_new` | 16 B | kds-wal-writer | 1 | 284 | 0.284 | 284 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 200 | 0.200 | 200 | 0 | 1 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:719) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 89 | 0.089 | 89 | 0 | 1 |
| other | `kds::server::KwpSession::OnExecute (kwp_session.cpp:829) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 89 | 0.089 | 89 | 0 | 1 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:650) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 89 | 0.089 | 89 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 53 B | kds_alloc_censu | 1 | 75 | 0.075 | 75 | 0 | 1 |

## cores = 1, n = 1000, named_point (1000 statements, 1 sessions, table overflow 0)

| kind | site | size | thread name | threads | allocs | / stmt | freed same thread | freed other thread | stacks |
|---|---|---|---|---|---|---|---|---|---|
| other | `kds::exec::ChainRunner::Run (step_vm.cpp:302) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 2,000 | 2.000 | 2000 | 0 | 2 |
| other | `kds::server::CommandDispatcher::HandleSelect (command_dispatcher.cpp:13380) <- __libcpp_operator_new` | 2,448 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::StepChain::StepChain (step_chain.hpp:1080) <- __libcpp_operator_new` | 704 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::SelectStmt::SelectStmt (ast.hpp:782) <- __libcpp_operator_new` | 456 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:736) <- __libcpp_operator_new` | 312 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ChainRunner::Run (step_vm.cpp:303) <- __libcpp_operator_new` | 240 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::Bind (kept_parse.cpp:256) <- __libcpp_operator_new` | 176 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::TcpServer::SubmitStatement (tcp_server.cpp:840) <- std::__ndk1::unique_ptr std::__ndk1::make_unique[abi:ne210000]` | 160 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::DescribeFields (command_dispatcher.cpp:9602) <- __libcpp_operator_new` | 120 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::Step::Step (step_chain.hpp:677) <- __libcpp_operator_new` | 120 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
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
| other | `kds::server::WireResultSink::Emit (kwp_session.cpp:350) <- __libcpp_operator_new` | 36 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::WireResultSink::EncodeProjectedRow (kwp_session.cpp:292) <- __libcpp_operator_new` | 36 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:153) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:714) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::WireResultSink::Batch* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ChainRunner::AcceptTupleAt (step_vm.cpp:3205) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::DecodeBindParams (row_codec.cpp:486) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 26 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ChainRunner::AcceptTupleAt (step_vm.cpp:3120) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::Bind (kept_parse.cpp:275) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::Bind (kept_parse.cpp:258) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 20 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::DescribeStar (command_dispatcher.cpp:9650) <- __libcpp_operator_new` | 18 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:150) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::DescribeStar (command_dispatcher.cpp:9652) <- __libcpp_operator_new` | 12 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::DescribeStar (command_dispatcher.cpp:9651) <- __libcpp_operator_new` | 12 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 10 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 9 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:149) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ChainFrame::Open (chain_frame.hpp:48) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::ReadBorrow::Position (read_borrow.hpp:119) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::KeptParse::Fill (kept_parse.cpp:242) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 4 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:148) <- __libcpp_operator_new` | 4 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:146) <- __libcpp_operator_new` | 2 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::Step::Step (step_chain.hpp:677) <- __libcpp_operator_new` | 2 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::SendReady (kwp_session.cpp:441) <- __libcpp_operator_new` | 1 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:146) <- __libcpp_operator_new` | 1 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::Bind (kept_parse.cpp:260) <- __libcpp_operator_new` | 1 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 51 B | kds_alloc_censu | 1 | 800 | 0.800 | 800 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 10 B | kds_alloc_censu | 1 | 800 | 0.800 | 800 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 7 B | kds_alloc_censu | 1 | 800 | 0.800 | 800 | 0 | 1 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:718) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 1 | 514 | 0.514 | 514 | 0 | 1 |
| other | `kds::server::KwpSession::OnExecute (kwp_session.cpp:829) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 1 | 514 | 0.514 | 513 | 0 | 1 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:718) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 486 | 0.486 | 486 | 0 | 1 |
| other | `kds::server::KwpSession::OnExecute (kwp_session.cpp:829) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 486 | 0.486 | 486 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 52 B | kds_alloc_censu | 1 | 200 | 0.200 | 200 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 11 B | kds_alloc_censu | 1 | 200 | 0.200 | 200 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 200 | 0.200 | 200 | 0 | 1 |

## cores = 1, n = 1000, join_point (1000 statements, 1 sessions, table overflow 0)

| kind | site | size | thread name | threads | allocs | / stmt | freed same thread | freed other thread | stacks |
|---|---|---|---|---|---|---|---|---|---|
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
| other | `kds::server::CommandDispatcher::HandleSelect (command_dispatcher.cpp:13380) <- __libcpp_operator_new` | 2,448 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileBound (step_compiler.cpp:3722) <- __libcpp_operator_new` | 2,112 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ChainRunner::Run (step_vm.cpp:303) <- __libcpp_operator_new` | 640 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::JoinClause* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 528 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::StepPredicate* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 480 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::Condition* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 456 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:736) <- __libcpp_operator_new` | 312 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileBlock (step_compiler.cpp:3096) <- __libcpp_operator_new` | 288 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::SelectItem* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 288 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::JoinClause* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 264 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::StepPredicate* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 240 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileBlock::$_2::operator (step_compiler.cpp:3147) <- __libcpp_operator_new` | 216 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::Parser::ParseSelect (parser.cpp:3616) <- __libcpp_operator_new` | 168 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 160 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::TcpServer::SubmitStatement (tcp_server.cpp:840) <- std::__ndk1::unique_ptr std::__ndk1::make_unique[abi:ne210000]` | 160 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileBlock (step_compiler.cpp:3096) <- __libcpp_operator_new` | 144 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::SelectItem* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 144 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ChainRunner::AcceptTupleAt (step_vm.cpp:3205) <- __libcpp_operator_new` | 128 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::DescribeFields (command_dispatcher.cpp:9602) <- __libcpp_operator_new` | 120 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2638) <- __libcpp_operator_new` | 96 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileBound (step_compiler.cpp:3808) <- __libcpp_operator_new` | 96 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:153) <- __libcpp_operator_new` | 88 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 73 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileBlock (step_compiler.cpp:3096) <- __libcpp_operator_new` | 72 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::SelectItem* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 72 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ScanKernelTerm* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ChainRunner::AcceptTupleAt (step_vm.cpp:3205) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::WireResultSink::EncodeProjectedRow (kwp_session.cpp:302) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileBound (step_compiler.cpp:3808) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2638) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 46 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:153) <- __libcpp_operator_new` | 44 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::WireResultSink::Seal (kwp_session.cpp:359) <- __libcpp_operator_new` | 38 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::WireResultSink::Emit (kwp_session.cpp:350) <- __libcpp_operator_new` | 36 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::WireResultSink::EncodeProjectedRow (kwp_session.cpp:292) <- __libcpp_operator_new` | 36 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::ReadBorrow::Position (read_borrow.hpp:119) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileBlock::$_2::operator (step_compiler.cpp:3155) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::WireResultSink::Batch* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ChainRunner::AcceptTupleAt (step_vm.cpp:3205) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::Parser::CheckDistinctBindings (parser.cpp:3436) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileBlock (step_compiler.cpp:3057) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 26 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2638) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ChainRunner::AcceptTupleAt (step_vm.cpp:3120) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileBlock (step_compiler.cpp:3169) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileBound (step_compiler.cpp:3808) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileBlock (step_compiler.cpp:3171) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2637) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ChainFrame::Open (chain_frame.hpp:48) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:150) <- __libcpp_operator_new` | 22 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 20 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileBlock (step_compiler.cpp:3057) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2640) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::ReadBorrow::Position (read_borrow.hpp:119) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileBlock::$_2::operator (step_compiler.cpp:3155) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::Parser::CheckDistinctBindings (parser.cpp:3436) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2641) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2637) <- __libcpp_operator_new` | 12 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:149) <- __libcpp_operator_new` | 11 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 10 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 9 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::Parser::CheckDistinctBindings (parser.cpp:3435) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2641) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:688) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::ReadBorrow::Position (read_borrow.hpp:119) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileBlock (step_compiler.cpp:3056) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2640) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileBlock::$_2::operator (step_compiler.cpp:3155) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2637) <- __libcpp_operator_new` | 6 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 4 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:148) <- __libcpp_operator_new` | 4 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2640) <- __libcpp_operator_new` | 4 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2641) <- __libcpp_operator_new` | 4 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:146) <- __libcpp_operator_new` | 2 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::SendReady (kwp_session.cpp:441) <- __libcpp_operator_new` | 1 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:146) <- __libcpp_operator_new` | 1 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnExecute (kwp_session.cpp:829) <- __libcpp_operator_new` | 192 B | kds_alloc_censu | 1 | 991 | 0.991 | 990 | 0 | 1 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:719) <- __libcpp_operator_new` | 192 B | kds_alloc_censu | 1 | 991 | 0.991 | 991 | 0 | 1 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:650) <- __libcpp_operator_new` | 192 B | kds_alloc_censu | 1 | 991 | 0.991 | 990 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 191 B | kds_alloc_censu | 1 | 898 | 0.898 | 898 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 7 B | kds_alloc_censu | 1 | 800 | 0.800 | 800 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 11 B | kds_alloc_censu | 1 | 400 | 0.400 | 400 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 200 | 0.200 | 200 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 190 B | kds_alloc_censu | 1 | 89 | 0.089 | 89 | 0 | 1 |

## cores = 1, n = 1000, range201 (1000 statements, 1 sessions, table overflow 0)

| kind | site | size | thread name | threads | allocs | / stmt | freed same thread | freed other thread | stacks |
|---|---|---|---|---|---|---|---|---|---|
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
| other | `kds::server::CommandDispatcher::HandleSelect (command_dispatcher.cpp:13380) <- __libcpp_operator_new` | 2,448 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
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
| other | `kds::server::DescribeFields (command_dispatcher.cpp:9602) <- __libcpp_operator_new` | 120 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2646) <- __libcpp_operator_new` | 96 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::WireResultSink::Emit (kwp_session.cpp:350) <- __libcpp_operator_new` | 72 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileBlock (step_compiler.cpp:3096) <- __libcpp_operator_new` | 72 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:153) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:650) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 999 | 0 | 1 |
| other | `kds::exec::ScanKernelTerm* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:719) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnExecute (kwp_session.cpp:829) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 999 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::WireResultSink::EncodeProjectedRow (kwp_session.cpp:302) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2646) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::WireResultSink::Emit (kwp_session.cpp:350) <- __libcpp_operator_new` | 36 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:153) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::WireResultSink::Batch* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ChainRunner::AcceptTupleAt (step_vm.cpp:3205) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 26 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2646) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ChainRunner::AcceptTupleAt (step_vm.cpp:3120) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 20 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::DescribeStar (command_dispatcher.cpp:9650) <- __libcpp_operator_new` | 18 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:150) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::DescribeStar (command_dispatcher.cpp:9652) <- __libcpp_operator_new` | 12 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::DescribeStar (command_dispatcher.cpp:9651) <- __libcpp_operator_new` | 12 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 10 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 9 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:149) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::Parser::CheckDistinctBindings (parser.cpp:3435) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:688) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::ReadBorrow::Position (read_borrow.hpp:119) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileBlock (step_compiler.cpp:3056) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ChainFrame::Open (chain_frame.hpp:48) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 4 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:148) <- __libcpp_operator_new` | 4 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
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

## cores = 1, n = 10000, point (1000 statements, 1 sessions, table overflow 0)

| kind | site | size | thread name | threads | allocs | / stmt | freed same thread | freed other thread | stacks |
|---|---|---|---|---|---|---|---|---|---|
| other | `kds::exec::StepPredicate* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 120 B | kds_alloc_censu | 1 | 2,000 | 2.000 | 2000 | 0 | 2 |
| other | `kds::exec::ChainRunner::Run (step_vm.cpp:302) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 2,000 | 2.000 | 2000 | 0 | 2 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 10 B | kds_alloc_censu | 1 | 1,600 | 1.600 | 1600 | 0 | 1 |
| other | `kds::server::CommandDispatcher::HandleSelect (command_dispatcher.cpp:13380) <- __libcpp_operator_new` | 2,448 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileBound (step_compiler.cpp:3722) <- __libcpp_operator_new` | 704 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::Condition* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 456 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:736) <- __libcpp_operator_new` | 312 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ChainRunner::Run (step_vm.cpp:303) <- __libcpp_operator_new` | 240 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::TcpServer::SubmitStatement (tcp_server.cpp:840) <- std::__ndk1::unique_ptr std::__ndk1::make_unique[abi:ne210000]` | 160 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::DescribeFields (command_dispatcher.cpp:9602) <- __libcpp_operator_new` | 120 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2646) <- __libcpp_operator_new` | 96 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileBlock (step_compiler.cpp:3096) <- __libcpp_operator_new` | 72 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:153) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ScanKernelTerm* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::WireResultSink::EncodeProjectedRow (kwp_session.cpp:302) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:719) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnExecute (kwp_session.cpp:829) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 999 | 0 | 1 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2646) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:650) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 999 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 46 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::WireResultSink::Seal (kwp_session.cpp:359) <- __libcpp_operator_new` | 38 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::WireResultSink::Emit (kwp_session.cpp:350) <- __libcpp_operator_new` | 36 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::WireResultSink::EncodeProjectedRow (kwp_session.cpp:292) <- __libcpp_operator_new` | 36 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:153) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::WireResultSink::Batch* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ChainRunner::AcceptTupleAt (step_vm.cpp:3205) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 26 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ChainRunner::AcceptTupleAt (step_vm.cpp:3120) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2646) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 20 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::DescribeStar (command_dispatcher.cpp:9650) <- __libcpp_operator_new` | 18 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:150) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::DescribeStar (command_dispatcher.cpp:9652) <- __libcpp_operator_new` | 12 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::DescribeStar (command_dispatcher.cpp:9651) <- __libcpp_operator_new` | 12 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 10 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 9 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:149) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ChainFrame::Open (chain_frame.hpp:48) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::Parser::CheckDistinctBindings (parser.cpp:3435) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:688) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::ReadBorrow::Position (read_borrow.hpp:119) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileBlock (step_compiler.cpp:3056) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 4 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:148) <- __libcpp_operator_new` | 4 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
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
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 1 | 2,000 | 2.000 | 2000 | 0 | 2 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 1 | 2,000 | 2.000 | 2000 | 0 | 2 |
| other | `kds::catalog::Schema::FindColumn (schema.cpp:52) <- __libcpp_operator_new` | 2 B | kds_alloc_censu | 1 | 2,000 | 2.000 | 2000 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 10 B | kds_alloc_censu | 1 | 1,600 | 1.600 | 1600 | 0 | 1 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:736) <- __libcpp_operator_new` | 312 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::NormalizeInsertRows (command_dispatcher.cpp:8079) <- __libcpp_operator_new` | 240 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::TransactionManager::Begin (manager.cpp:146) <- make_unique` | 168 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::AstValue* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 160 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::TcpServer::SubmitStatement (tcp_server.cpp:840) <- std::__ndk1::unique_ptr std::__ndk1::make_unique[abi:ne210000]` | 160 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::catalog::LogCatRow (catalog.cpp:283) <- __libcpp_operator_new` | 128 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::AstValue* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::TrailEntry* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::IndexColumnRef* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:650) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 999 | 0 | 1 |
| other | `kds::server::KwpSession::OnExecute (kwp_session.cpp:829) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 999 | 0 | 1 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:719) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::NormalizeInsertRows (command_dispatcher.cpp:8079) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::Parser::ParseDeclaredColumnList (parser.cpp:2125) <- (shared library)` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::CommandDispatcher::InsertParsed (command_dispatcher.cpp:10532) <- (shared library)` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::Parser::ParseDeclaredColumnList (parser.cpp:2095) <- (shared library)` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::CommandDispatcher::InsertOneRow::$_4::operator (command_dispatcher.cpp:11288) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnStatementComplete (kwp_session.cpp:924) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::UndoLog::LogUndoWrite (undo_log.cpp:55) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::storage::PageRef* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 2 |
| other | `kds::txn::InstanceVisibility::PublishCommit (instance_visibility.cpp:340) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 968 | 0 | 1 |
| other | `kds::parser::IndexColumnRef* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::UndoLog::LogUndoWrite (undo_log.cpp:52) <- __libcpp_operator_new` | 28 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::Parser::ParseInsert (parser.cpp:2751) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::EncodeRow (row_codec.cpp:981) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::NormalizeInsertRows (command_dispatcher.cpp:8079) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 9 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:688) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::ReadBorrow::Position (read_borrow.hpp:119) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 4 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::SendReady (kwp_session.cpp:441) <- __libcpp_operator_new` | 1 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::CommandDispatcher::LogInsert (command_dispatcher.cpp:9329) <- __libcpp_operator_new` | 44 B | kds_alloc_censu | 1 | 994 | 0.994 | 994 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 58 B | kds_alloc_censu | 1 | 900 | 0.900 | 900 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 7 B | kds_alloc_censu | 1 | 800 | 0.800 | 800 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 94 B | kds_alloc_censu | 1 | 544 | 0.544 | 544 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 63 B | kds_alloc_censu | 1 | 544 | 0.544 | 544 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 47 B | kds_alloc_censu | 1 | 544 | 0.544 | 544 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 11 B | kds_alloc_censu | 1 | 400 | 0.400 | 400 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 96 B | kds_alloc_censu | 1 | 396 | 0.396 | 396 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 1 | 396 | 0.396 | 396 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 396 | 0.396 | 396 | 0 | 1 |
| other | `kds::wal::FileLogDevice::SyncTimed (file_log_device.cpp:767) <- __libcpp_operator_new` | 16 B | kds-wal-writer | 1 | 287 | 0.287 | 287 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 200 | 0.200 | 200 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 1 | 90 | 0.090 | 90 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 92 B | kds_alloc_censu | 1 | 60 | 0.060 | 60 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 62 B | kds_alloc_censu | 1 | 60 | 0.060 | 60 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 46 B | kds_alloc_censu | 1 | 60 | 0.060 | 60 | 0 | 1 |
| other | `kds::storage::DevicePageStore::StageWriteBack (device_page_store.cpp:2431) <- __libcpp_operator_new` | 120 B | kds_alloc_censu | 1 | 47 | 0.047 | 47 | 0 | 1 |
| other | `kds::storage::PageStoreCheckpointTarget::StageWrite (page_store_checkpoint_target.hpp:58) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 1 | 47 | 0.047 | 47 | 0 | 1 |

## cores = 1, n = 10000, named (1000 statements, 1 sessions, table overflow 0)

| kind | site | size | thread name | threads | allocs | / stmt | freed same thread | freed other thread | stacks |
|---|---|---|---|---|---|---|---|---|---|
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 1 | 2,000 | 2.000 | 2000 | 0 | 2 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 1 | 2,000 | 2.000 | 2000 | 0 | 2 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 10 B | kds_alloc_censu | 1 | 1,600 | 1.600 | 1600 | 0 | 1 |
| other | `kds::parser::AstValue* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 320 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:736) <- __libcpp_operator_new` | 312 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::TransactionManager::Begin (manager.cpp:146) <- make_unique` | 168 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::CommandDispatcher::InsertOneRow (command_dispatcher.cpp:11137) <- __libcpp_operator_new` | 160 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::AstValue* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 160 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::TcpServer::SubmitStatement (tcp_server.cpp:840) <- std::__ndk1::unique_ptr std::__ndk1::make_unique[abi:ne210000]` | 160 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::AstValue* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::TrailEntry* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::CommandDispatcher::InsertParsed (command_dispatcher.cpp:10532) <- (shared library)` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:719) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnExecute (kwp_session.cpp:829) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 999 | 0 | 1 |
| other | `kds::server::CommandDispatcher::InsertOneRow::$_4::operator (command_dispatcher.cpp:11288) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnStatementComplete (kwp_session.cpp:924) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:650) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 999 | 0 | 1 |
| other | `kds::txn::UndoLog::LogUndoWrite (undo_log.cpp:55) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::InstanceVisibility::PublishCommit (instance_visibility.cpp:340) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 987 | 0 | 1 |
| other | `kds::storage::PageRef* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 2 |
| other | `kds::txn::UndoLog::LogUndoWrite (undo_log.cpp:52) <- __libcpp_operator_new` | 28 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::Parser::ParseInsert (parser.cpp:2751) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::EncodeRow (row_codec.cpp:981) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 9 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:688) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::ReadBorrow::Position (read_borrow.hpp:119) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 4 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::SendReady (kwp_session.cpp:441) <- __libcpp_operator_new` | 1 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::CommandDispatcher::LogInsert (command_dispatcher.cpp:9329) <- __libcpp_operator_new` | 44 B | kds_alloc_censu | 1 | 997 | 0.997 | 997 | 0 | 1 |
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
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 11 B | kds_alloc_censu | 1 | 400 | 0.400 | 400 | 0 | 1 |
| other | `kds::wal::FileLogDevice::SyncTimed (file_log_device.cpp:767) <- __libcpp_operator_new` | 16 B | kds-wal-writer | 1 | 216 | 0.216 | 216 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 200 | 0.200 | 200 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 90 B | kds_alloc_censu | 1 | 85 | 0.085 | 85 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 61 B | kds_alloc_censu | 1 | 85 | 0.085 | 85 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 45 B | kds_alloc_censu | 1 | 85 | 0.085 | 85 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 50 B | kds_alloc_censu | 1 | 39 | 0.039 | 39 | 0 | 1 |

## cores = 1, n = 10000, ixinsert (1000 statements, 1 sessions, table overflow 0)

| kind | site | size | thread name | threads | allocs | / stmt | freed same thread | freed other thread | stacks |
|---|---|---|---|---|---|---|---|---|---|
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 1 | 2,000 | 2.000 | 2000 | 0 | 2 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 1 | 2,000 | 2.000 | 2000 | 0 | 2 |
| other | `kds::storage::PageRef* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 2,000 | 2.000 | 2000 | 0 | 4 |
| other | `kds::catalog::Schema::FindColumn (schema.cpp:52) <- __libcpp_operator_new` | 2 B | kds_alloc_censu | 1 | 2,000 | 2.000 | 2000 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 10 B | kds_alloc_censu | 1 | 1,600 | 1.600 | 1600 | 0 | 1 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:736) <- __libcpp_operator_new` | 312 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::NormalizeInsertRows (command_dispatcher.cpp:8079) <- __libcpp_operator_new` | 240 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::TransactionManager::Begin (manager.cpp:146) <- make_unique` | 168 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::AstValue* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 160 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::TcpServer::SubmitStatement (tcp_server.cpp:840) <- std::__ndk1::unique_ptr std::__ndk1::make_unique[abi:ne210000]` | 160 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::catalog::LogCatRow (catalog.cpp:283) <- __libcpp_operator_new` | 128 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::AstValue* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::TrailEntry* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::IndexColumnRef* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 59 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:650) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 999 | 0 | 1 |
| other | `kds::server::KwpSession::OnExecute (kwp_session.cpp:829) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 999 | 0 | 1 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:719) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::NormalizeInsertRows (command_dispatcher.cpp:8079) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::Parser::ParseDeclaredColumnList (parser.cpp:2125) <- (shared library)` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::CommandDispatcher::InsertParsed (command_dispatcher.cpp:10532) <- (shared library)` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::Parser::ParseDeclaredColumnList (parser.cpp:2095) <- (shared library)` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::CommandDispatcher::InsertOneRow::$_4::operator (command_dispatcher.cpp:11288) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnStatementComplete (kwp_session.cpp:924) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::UndoLog::LogUndoWrite (undo_log.cpp:55) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::InstanceVisibility::PublishCommit (instance_visibility.cpp:340) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 821 | 0 | 1 |
| other | `kds::parser::IndexColumnRef* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::UndoLog::LogUndoWrite (undo_log.cpp:52) <- __libcpp_operator_new` | 28 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::Parser::ParseInsert (parser.cpp:2751) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::EncodeRow (row_codec.cpp:981) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::NormalizeInsertRows (command_dispatcher.cpp:8079) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::AppendIndexEntry (index_maintain.cpp:255) <- __libcpp_operator_new` | 17 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 9 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:688) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::ReadBorrow::Position (read_borrow.hpp:119) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 4 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::SendReady (kwp_session.cpp:441) <- __libcpp_operator_new` | 1 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::CommandDispatcher::LogIndexWrite (command_dispatcher.cpp:9185) <- __libcpp_operator_new` | 21 B | kds_alloc_censu | 1 | 997 | 0.997 | 997 | 0 | 1 |
| other | `kds::server::CommandDispatcher::LogInsert (command_dispatcher.cpp:9329) <- __libcpp_operator_new` | 44 B | kds_alloc_censu | 1 | 994 | 0.994 | 994 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 7 B | kds_alloc_censu | 1 | 800 | 0.800 | 800 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 94 B | kds_alloc_censu | 1 | 544 | 0.544 | 544 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 63 B | kds_alloc_censu | 1 | 544 | 0.544 | 544 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 47 B | kds_alloc_censu | 1 | 544 | 0.544 | 544 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 11 B | kds_alloc_censu | 1 | 400 | 0.400 | 400 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 96 B | kds_alloc_censu | 1 | 396 | 0.396 | 396 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 1 | 396 | 0.396 | 396 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 396 | 0.396 | 396 | 0 | 1 |
| other | `kds::wal::FileLogDevice::SyncTimed (file_log_device.cpp:767) <- __libcpp_operator_new` | 16 B | kds-wal-writer | 1 | 282 | 0.282 | 282 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 200 | 0.200 | 200 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 92 B | kds_alloc_censu | 1 | 60 | 0.060 | 60 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 62 B | kds_alloc_censu | 1 | 60 | 0.060 | 60 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 46 B | kds_alloc_censu | 1 | 60 | 0.060 | 60 | 0 | 1 |
| other | `kds::storage::DevicePageStore::WriteBack (device_page_store.cpp:2359) <- __libcpp_operator_new` | 128 B | kds_alloc_censu | 1 | 26 | 0.026 | 26 | 0 | 1 |
| other | `kds::storage::DevicePageStore::StageWriteBack (device_page_store.cpp:2431) <- __libcpp_operator_new` | 120 B | kds_alloc_censu | 1 | 26 | 0.026 | 26 | 0 | 1 |
| other | `kds::storage::PageStoreCheckpointTarget::StageWrite (page_store_checkpoint_target.hpp:58) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 1 | 26 | 0.026 | 26 | 0 | 1 |
| other | `kds::storage::DevicePageStore::WriteBack (device_page_store.cpp:2242) <- __libcpp_operator_new` | 65,536 B | kds_alloc_censu | 1 | 21 | 0.021 | 21 | 0 | 1 |

## cores = 1, n = 10000, update1 (1000 statements, 1 sessions, table overflow 0)

| kind | site | size | thread name | threads | allocs | / stmt | freed same thread | freed other thread | stacks |
|---|---|---|---|---|---|---|---|---|---|
| other | `kds::catalog::Schema::FindColumn (schema.cpp:52) <- __libcpp_operator_new` | 2 B | kds_alloc_censu | 1 | 4,000 | 4.000 | 4000 | 0 | 4 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 1 | 2,000 | 2.000 | 2000 | 0 | 2 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 1 | 2,000 | 2.000 | 2000 | 0 | 2 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 10 B | kds_alloc_censu | 1 | 1,600 | 1.600 | 1600 | 0 | 1 |
| other | `kds::parser::Condition* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 456 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:736) <- __libcpp_operator_new` | 312 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::CommandDispatcher::WriteWalk::WriteWalk (command_dispatcher.cpp:15902) <- __libcpp_operator_new` | 240 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::CommandDispatcher::UpdateParsed (command_dispatcher.cpp:16820) <- __libcpp_operator_new` | 240 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::TransactionManager::Begin (manager.cpp:146) <- make_unique` | 168 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::TcpServer::SubmitStatement (tcp_server.cpp:840) <- std::__ndk1::unique_ptr std::__ndk1::make_unique[abi:ne210000]` | 160 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::Assignment* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 128 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::StepPredicate* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 120 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileAssignments (step_compiler.cpp:2700) <- __libcpp_operator_new` | 104 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::CommandDispatcher::UpdateParsed (command_dispatcher.cpp:16783) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::UndoLog::LogUndoWrite (undo_log.cpp:55) <- __libcpp_operator_new` | 72 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::OneRelationScope (step_compiler.cpp:2796) <- __libcpp_operator_new` | 72 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::TrailEntry* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::UndoLog::LogUndoWrite (undo_log.cpp:52) <- __libcpp_operator_new` | 52 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::CommandDispatcher::UpdateParsed::$_6::operator (command_dispatcher.cpp:17156) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::CommandDispatcher::UpdateParsed::$_6::operator (command_dispatcher.cpp:17289) <- __libcpp_operator_new` | 44 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::InstanceVisibility::PublishCommit (instance_visibility.cpp:340) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 949 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 29 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 26 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::CommandDispatcher::WriteWalk::Judge (command_dispatcher.cpp:15965) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::EncodeAssigned (row_codec.cpp:1032) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::TransactionManager::NoteOverwrite (manager.cpp:241) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::CommandDispatcher::UpdateParsed (command_dispatcher.cpp:16784) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 13 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 9 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:688) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileAssignments (step_compiler.cpp:2717) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ChainFrame::Open (chain_frame.hpp:48) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::CommandDispatcher::WriteWalk::WriteWalk (command_dispatcher.cpp:15901) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::ReadBorrow::Position (read_borrow.hpp:119) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 4 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::SendReady (kwp_session.cpp:441) <- __libcpp_operator_new` | 1 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:650) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 1 | 999 | 0.999 | 998 | 0 | 1 |
| other | `kds::server::KwpSession::OnExecute (kwp_session.cpp:829) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 1 | 999 | 0.999 | 998 | 0 | 1 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:719) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 1 | 999 | 0.999 | 999 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 7 B | kds_alloc_censu | 1 | 800 | 0.800 | 800 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 57 B | kds_alloc_censu | 1 | 463 | 0.463 | 463 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 1 | 440 | 0.440 | 440 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 11 B | kds_alloc_censu | 1 | 400 | 0.400 | 400 | 0 | 1 |
| other | `kds::wal::FileLogDevice::SyncTimed (file_log_device.cpp:767) <- __libcpp_operator_new` | 16 B | kds-wal-writer | 1 | 312 | 0.312 | 312 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 200 | 0.200 | 200 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 55 B | kds_alloc_censu | 1 | 82 | 0.082 | 82 | 0 | 1 |
| other | `kds::storage::DevicePageStore::StageWriteBack (device_page_store.cpp:2431) <- __libcpp_operator_new` | 120 B | kds_alloc_censu | 1 | 38 | 0.038 | 38 | 0 | 1 |
| other | `kds::storage::PageStoreCheckpointTarget::StageWrite (page_store_checkpoint_target.hpp:58) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 1 | 38 | 0.038 | 38 | 0 | 1 |
| other | `kds::storage::DevicePageStore::WriteBack (device_page_store.cpp:2359) <- __libcpp_operator_new` | 128 B | kds_alloc_censu | 1 | 22 | 0.022 | 22 | 0 | 1 |

## cores = 1, n = 10000, named_point (1000 statements, 1 sessions, table overflow 0)

| kind | site | size | thread name | threads | allocs | / stmt | freed same thread | freed other thread | stacks |
|---|---|---|---|---|---|---|---|---|---|
| other | `kds::exec::ChainRunner::Run (step_vm.cpp:302) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 2,000 | 2.000 | 2000 | 0 | 2 |
| other | `kds::server::CommandDispatcher::HandleSelect (command_dispatcher.cpp:13380) <- __libcpp_operator_new` | 2,448 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::StepChain::StepChain (step_chain.hpp:1080) <- __libcpp_operator_new` | 704 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::SelectStmt::SelectStmt (ast.hpp:782) <- __libcpp_operator_new` | 456 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:736) <- __libcpp_operator_new` | 312 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ChainRunner::Run (step_vm.cpp:303) <- __libcpp_operator_new` | 240 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::Bind (kept_parse.cpp:256) <- __libcpp_operator_new` | 176 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::TcpServer::SubmitStatement (tcp_server.cpp:840) <- std::__ndk1::unique_ptr std::__ndk1::make_unique[abi:ne210000]` | 160 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::DescribeFields (command_dispatcher.cpp:9602) <- __libcpp_operator_new` | 120 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::Step::Step (step_chain.hpp:677) <- __libcpp_operator_new` | 120 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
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
| other | `kds::server::WireResultSink::Emit (kwp_session.cpp:350) <- __libcpp_operator_new` | 36 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::WireResultSink::EncodeProjectedRow (kwp_session.cpp:292) <- __libcpp_operator_new` | 36 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:153) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:714) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::WireResultSink::Batch* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ChainRunner::AcceptTupleAt (step_vm.cpp:3205) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::DecodeBindParams (row_codec.cpp:486) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 26 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ChainRunner::AcceptTupleAt (step_vm.cpp:3120) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::Bind (kept_parse.cpp:275) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::Bind (kept_parse.cpp:258) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 20 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::DescribeStar (command_dispatcher.cpp:9650) <- __libcpp_operator_new` | 18 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:150) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::DescribeStar (command_dispatcher.cpp:9652) <- __libcpp_operator_new` | 12 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::DescribeStar (command_dispatcher.cpp:9651) <- __libcpp_operator_new` | 12 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 10 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 9 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:149) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ChainFrame::Open (chain_frame.hpp:48) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::ReadBorrow::Position (read_borrow.hpp:119) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::KeptParse::Fill (kept_parse.cpp:242) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 4 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:148) <- __libcpp_operator_new` | 4 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:146) <- __libcpp_operator_new` | 2 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::Step::Step (step_chain.hpp:677) <- __libcpp_operator_new` | 2 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::SendReady (kwp_session.cpp:441) <- __libcpp_operator_new` | 1 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:146) <- __libcpp_operator_new` | 1 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::Bind (kept_parse.cpp:260) <- __libcpp_operator_new` | 1 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:718) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 1 | 994 | 0.994 | 994 | 0 | 1 |
| other | `kds::server::KwpSession::OnExecute (kwp_session.cpp:829) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 1 | 994 | 0.994 | 993 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 52 B | kds_alloc_censu | 1 | 800 | 0.800 | 800 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 10 B | kds_alloc_censu | 1 | 800 | 0.800 | 800 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 7 B | kds_alloc_censu | 1 | 800 | 0.800 | 800 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 53 B | kds_alloc_censu | 1 | 200 | 0.200 | 200 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 11 B | kds_alloc_censu | 1 | 200 | 0.200 | 200 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 200 | 0.200 | 200 | 0 | 1 |
| other | `kds::storage::DevicePageStore::WriteBack (device_page_store.cpp:2359) <- __libcpp_operator_new` | 128 B | kds_alloc_censu | 1 | 25 | 0.025 | 25 | 0 | 1 |

## cores = 1, n = 10000, join_point (1000 statements, 1 sessions, table overflow 0)

| kind | site | size | thread name | threads | allocs | / stmt | freed same thread | freed other thread | stacks |
|---|---|---|---|---|---|---|---|---|---|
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
| other | `kds::server::CommandDispatcher::HandleSelect (command_dispatcher.cpp:13380) <- __libcpp_operator_new` | 2,448 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileBound (step_compiler.cpp:3722) <- __libcpp_operator_new` | 2,112 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ChainRunner::Run (step_vm.cpp:303) <- __libcpp_operator_new` | 640 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::JoinClause* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 528 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::StepPredicate* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 480 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::Condition* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 456 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:736) <- __libcpp_operator_new` | 312 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileBlock (step_compiler.cpp:3096) <- __libcpp_operator_new` | 288 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::SelectItem* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 288 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::JoinClause* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 264 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::StepPredicate* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 240 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileBlock::$_2::operator (step_compiler.cpp:3147) <- __libcpp_operator_new` | 216 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnExecute (kwp_session.cpp:829) <- __libcpp_operator_new` | 192 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 999 | 0 | 1 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:719) <- __libcpp_operator_new` | 192 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:650) <- __libcpp_operator_new` | 192 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 999 | 0 | 1 |
| other | `kds::parser::Parser::ParseSelect (parser.cpp:3616) <- __libcpp_operator_new` | 168 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 160 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::TcpServer::SubmitStatement (tcp_server.cpp:840) <- std::__ndk1::unique_ptr std::__ndk1::make_unique[abi:ne210000]` | 160 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileBlock (step_compiler.cpp:3096) <- __libcpp_operator_new` | 144 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::SelectItem* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 144 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ChainRunner::AcceptTupleAt (step_vm.cpp:3205) <- __libcpp_operator_new` | 128 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::DescribeFields (command_dispatcher.cpp:9602) <- __libcpp_operator_new` | 120 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2638) <- __libcpp_operator_new` | 96 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileBound (step_compiler.cpp:3808) <- __libcpp_operator_new` | 96 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:153) <- __libcpp_operator_new` | 88 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 73 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileBlock (step_compiler.cpp:3096) <- __libcpp_operator_new` | 72 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::SelectItem* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 72 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ScanKernelTerm* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ChainRunner::AcceptTupleAt (step_vm.cpp:3205) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::WireResultSink::EncodeProjectedRow (kwp_session.cpp:302) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileBound (step_compiler.cpp:3808) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2638) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 46 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:153) <- __libcpp_operator_new` | 44 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::WireResultSink::Seal (kwp_session.cpp:359) <- __libcpp_operator_new` | 38 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::WireResultSink::Emit (kwp_session.cpp:350) <- __libcpp_operator_new` | 36 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::WireResultSink::EncodeProjectedRow (kwp_session.cpp:292) <- __libcpp_operator_new` | 36 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::ReadBorrow::Position (read_borrow.hpp:119) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileBlock::$_2::operator (step_compiler.cpp:3155) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::WireResultSink::Batch* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ChainRunner::AcceptTupleAt (step_vm.cpp:3205) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::Parser::CheckDistinctBindings (parser.cpp:3436) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileBlock (step_compiler.cpp:3057) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 26 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2638) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ChainRunner::AcceptTupleAt (step_vm.cpp:3120) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileBlock (step_compiler.cpp:3169) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileBound (step_compiler.cpp:3808) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileBlock (step_compiler.cpp:3171) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2637) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ChainFrame::Open (chain_frame.hpp:48) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:150) <- __libcpp_operator_new` | 22 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 20 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileBlock (step_compiler.cpp:3057) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2640) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::ReadBorrow::Position (read_borrow.hpp:119) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileBlock::$_2::operator (step_compiler.cpp:3155) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::Parser::CheckDistinctBindings (parser.cpp:3436) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2641) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2637) <- __libcpp_operator_new` | 12 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:149) <- __libcpp_operator_new` | 11 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 10 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 9 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::Parser::CheckDistinctBindings (parser.cpp:3435) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2641) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:688) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::ReadBorrow::Position (read_borrow.hpp:119) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileBlock (step_compiler.cpp:3056) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2640) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileBlock::$_2::operator (step_compiler.cpp:3155) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2637) <- __libcpp_operator_new` | 6 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 4 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:148) <- __libcpp_operator_new` | 4 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2640) <- __libcpp_operator_new` | 4 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2641) <- __libcpp_operator_new` | 4 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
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
| other | `kds::server::CommandDispatcher::HandleSelect (command_dispatcher.cpp:13380) <- __libcpp_operator_new` | 2,448 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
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
| other | `kds::server::DescribeFields (command_dispatcher.cpp:9602) <- __libcpp_operator_new` | 120 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2646) <- __libcpp_operator_new` | 96 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::WireResultSink::Emit (kwp_session.cpp:350) <- __libcpp_operator_new` | 72 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileBlock (step_compiler.cpp:3096) <- __libcpp_operator_new` | 72 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:153) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ScanKernelTerm* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::WireResultSink::EncodeProjectedRow (kwp_session.cpp:302) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2646) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::WireResultSink::Emit (kwp_session.cpp:350) <- __libcpp_operator_new` | 36 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:153) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::WireResultSink::Batch* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ChainRunner::AcceptTupleAt (step_vm.cpp:3205) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 26 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2646) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ChainRunner::AcceptTupleAt (step_vm.cpp:3120) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 20 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::DescribeStar (command_dispatcher.cpp:9650) <- __libcpp_operator_new` | 18 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:150) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::DescribeStar (command_dispatcher.cpp:9652) <- __libcpp_operator_new` | 12 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::DescribeStar (command_dispatcher.cpp:9651) <- __libcpp_operator_new` | 12 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 10 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 9 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:149) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::Parser::CheckDistinctBindings (parser.cpp:3435) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:688) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::ReadBorrow::Position (read_borrow.hpp:119) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileBlock (step_compiler.cpp:3056) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ChainFrame::Open (chain_frame.hpp:48) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 4 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:148) <- __libcpp_operator_new` | 4 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:146) <- __libcpp_operator_new` | 2 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileBound (step_compiler.cpp:4256) <- __libcpp_operator_new` | 2 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::SendReady (kwp_session.cpp:441) <- __libcpp_operator_new` | 1 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:146) <- __libcpp_operator_new` | 1 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 7 B | kds_alloc_censu | 1 | 800 | 0.800 | 800 | 0 | 1 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:650) <- __libcpp_operator_new` | 72 B | kds_alloc_censu | 1 | 511 | 0.511 | 511 | 0 | 1 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:719) <- __libcpp_operator_new` | 72 B | kds_alloc_censu | 1 | 511 | 0.511 | 511 | 0 | 1 |
| other | `kds::server::KwpSession::OnExecute (kwp_session.cpp:829) <- __libcpp_operator_new` | 72 B | kds_alloc_censu | 1 | 511 | 0.511 | 511 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 70 B | kds_alloc_censu | 1 | 511 | 0.511 | 511 | 0 | 1 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:650) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 1 | 489 | 0.489 | 488 | 0 | 1 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:719) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 1 | 489 | 0.489 | 489 | 0 | 1 |
| other | `kds::server::KwpSession::OnExecute (kwp_session.cpp:829) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 1 | 489 | 0.489 | 488 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 68 B | kds_alloc_censu | 1 | 421 | 0.421 | 421 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 11 B | kds_alloc_censu | 1 | 400 | 0.400 | 400 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 200 | 0.200 | 200 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 66 B | kds_alloc_censu | 1 | 27 | 0.027 | 27 | 0 | 1 |

## cores = 1, n = 1000, update1_group (1000 statements, 1 sessions, table overflow 0)

| kind | site | size | thread name | threads | allocs | / stmt | freed same thread | freed other thread | stacks |
|---|---|---|---|---|---|---|---|---|---|
| other | `kds::catalog::Schema::FindColumn (schema.cpp:52) <- __libcpp_operator_new` | 2 B | kds_alloc_censu | 1 | 4,000 | 4.000 | 4000 | 0 | 4 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 1 | 2,000 | 2.000 | 2000 | 0 | 2 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 1 | 2,000 | 2.000 | 2000 | 0 | 2 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 10 B | kds_alloc_censu | 1 | 1,600 | 1.600 | 1600 | 0 | 1 |
| other | `kds::parser::Condition* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 456 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:736) <- __libcpp_operator_new` | 312 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::CommandDispatcher::WriteWalk::WriteWalk (command_dispatcher.cpp:15902) <- __libcpp_operator_new` | 240 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::CommandDispatcher::UpdateParsed (command_dispatcher.cpp:16820) <- __libcpp_operator_new` | 240 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::TransactionManager::Begin (manager.cpp:146) <- make_unique` | 168 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::TcpServer::SubmitStatement (tcp_server.cpp:840) <- std::__ndk1::unique_ptr std::__ndk1::make_unique[abi:ne210000]` | 160 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::Assignment* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 128 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::StepPredicate* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 120 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileAssignments (step_compiler.cpp:2700) <- __libcpp_operator_new` | 104 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::CommandDispatcher::UpdateParsed (command_dispatcher.cpp:16783) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::UndoLog::LogUndoWrite (undo_log.cpp:55) <- __libcpp_operator_new` | 72 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::OneRelationScope (step_compiler.cpp:2796) <- __libcpp_operator_new` | 72 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::TrailEntry* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::UndoLog::LogUndoWrite (undo_log.cpp:52) <- __libcpp_operator_new` | 52 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:650) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 999 | 0 | 1 |
| other | `kds::server::KwpSession::OnExecute (kwp_session.cpp:829) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 999 | 0 | 1 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:719) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::CommandDispatcher::UpdateParsed::$_6::operator (command_dispatcher.cpp:17156) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::CommandDispatcher::UpdateParsed::$_6::operator (command_dispatcher.cpp:17289) <- __libcpp_operator_new` | 44 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::InstanceVisibility::PublishCommit (instance_visibility.cpp:340) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 935 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 29 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 26 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::CommandDispatcher::WriteWalk::Judge (command_dispatcher.cpp:15965) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::EncodeAssigned (row_codec.cpp:1032) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::TransactionManager::NoteOverwrite (manager.cpp:241) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wal::FileLogDevice::SyncTimed (file_log_device.cpp:767) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::CommandDispatcher::UpdateParsed (command_dispatcher.cpp:16784) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 13 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 9 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileAssignments (step_compiler.cpp:2717) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ChainFrame::Open (chain_frame.hpp:48) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:688) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::CommandDispatcher::WriteWalk::WriteWalk (command_dispatcher.cpp:15901) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::ReadBorrow::Position (read_borrow.hpp:119) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 4 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::SendReady (kwp_session.cpp:441) <- __libcpp_operator_new` | 1 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 7 B | kds_alloc_censu | 1 | 800 | 0.800 | 800 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 51 B | kds_alloc_censu | 1 | 457 | 0.457 | 457 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 50 B | kds_alloc_censu | 1 | 454 | 0.454 | 454 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 11 B | kds_alloc_censu | 1 | 400 | 0.400 | 400 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 200 | 0.200 | 200 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 49 B | kds_alloc_censu | 1 | 75 | 0.075 | 75 | 0 | 1 |

## cores = 4, n = 0, idle (0 statements, 0 sessions, table overflow 0)

| kind | site | size | thread name | threads | allocs | / stmt | freed same thread | freed other thread | stacks |
|---|---|---|---|---|---|---|---|---|---|
| other | `kds::stats::PlanStats::Merge (plan_stats.cpp:481) <- __libcpp_operator_new` | 126,976 B | kds_alloc_censu | 1 | 2 | 2.000 | 2 | 0 | 1 |

## cores = 4, n = 1000, point (8000 statements, 8 sessions, table overflow 0)

| kind | site | size | thread name | threads | allocs | / stmt | freed same thread | freed other thread | stacks |
|---|---|---|---|---|---|---|---|---|---|
| frame | `kds::server::CommandDispatcher::DispatchAsync [cache miss, block]` | 1,680 B | kds_alloc_censu | 4 | 7 | 0.001 | 0 | 0 | 4 |
| frame | `ExecuteChain [cache miss, block]` | 1,424 B | kds_alloc_censu | 3 | 3 | 0.000 | 0 | 0 | 3 |
| frame | `Run [cache miss, block]` | 400 B | kds_alloc_censu | 3 | 3 | 0.000 | 0 | 0 | 3 |
| frame | `ParkOnDataSyncTicket [cache miss, block]` | 272 B | kds_alloc_censu | 3 | 3 | 0.000 | 0 | 0 | 3 |
| frame | `CollectSliced [cache miss, block]` | 272 B | kds_alloc_censu | 3 | 3 | 0.000 | 0 | 0 | 3 |
| other | `kds::exec::StepPredicate* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 120 B | kds_alloc_censu | 4 | 16,000 | 2.000 | 16000 | 0 | 8 |
| other | `kds::exec::ChainRunner::Run (step_vm.cpp:302) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 16,000 | 2.000 | 16000 | 0 | 16 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 10 B | kds_alloc_censu | 4 | 12,800 | 1.600 | 12800 | 0 | 4 |
| other | `kds::server::CommandDispatcher::HandleSelect (command_dispatcher.cpp:13380) <- __libcpp_operator_new` | 2,448 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::CompileBound (step_compiler.cpp:3722) <- __libcpp_operator_new` | 704 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::parser::Condition* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 456 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:736) <- __libcpp_operator_new` | 312 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 7989 | 11 | 4 |
| other | `kds::exec::ChainRunner::Run (step_vm.cpp:303) <- __libcpp_operator_new` | 240 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::TcpServer::SubmitStatement (tcp_server.cpp:840) <- std::__ndk1::unique_ptr std::__ndk1::make_unique[abi:ne210000]` | 160 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::DescribeFields (command_dispatcher.cpp:9602) <- __libcpp_operator_new` | 120 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2646) <- __libcpp_operator_new` | 96 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::exec::CompileBlock (step_compiler.cpp:3096) <- __libcpp_operator_new` | 72 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::ScanKernelTerm* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:153) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::WireResultSink::EncodeProjectedRow (kwp_session.cpp:302) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::KwpSession::OnExecute (kwp_session.cpp:829) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 7981 | 11 | 4 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2646) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 46 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::WireResultSink::Seal (kwp_session.cpp:359) <- __libcpp_operator_new` | 38 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::WireResultSink::Emit (kwp_session.cpp:350) <- __libcpp_operator_new` | 36 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::WireResultSink::EncodeProjectedRow (kwp_session.cpp:292) <- __libcpp_operator_new` | 36 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:153) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::WireResultSink::Batch* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::ChainRunner::AcceptTupleAt (step_vm.cpp:3205) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 26 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::ChainRunner::AcceptTupleAt (step_vm.cpp:3120) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2646) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 20 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::DescribeStar (command_dispatcher.cpp:9650) <- __libcpp_operator_new` | 18 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:150) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::DescribeStar (command_dispatcher.cpp:9652) <- __libcpp_operator_new` | 12 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::DescribeStar (command_dispatcher.cpp:9651) <- __libcpp_operator_new` | 12 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 10 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 9 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:149) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::ChainFrame::Open (chain_frame.hpp:48) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:688) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::parser::Parser::CheckDistinctBindings (parser.cpp:3435) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::ReadBorrow::Position (read_borrow.hpp:119) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::exec::CompileBlock (step_compiler.cpp:3056) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 4 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:148) <- __libcpp_operator_new` | 4 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::catalog::Schema::FindColumn (schema.cpp:52) <- __libcpp_operator_new` | 2 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:146) <- __libcpp_operator_new` | 2 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::CompileBound (step_compiler.cpp:4256) <- __libcpp_operator_new` | 2 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::KwpSession::SendReady (kwp_session.cpp:441) <- __libcpp_operator_new` | 1 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:146) <- __libcpp_operator_new` | 1 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:650) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 7,973 | 0.997 | 7954 | 11 | 4 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:719) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 7,973 | 0.997 | 7962 | 11 | 4 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 7 B | kds_alloc_censu | 4 | 6,400 | 0.800 | 6400 | 0 | 8 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 4,008 | 0.501 | 4008 | 0 | 4 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 47 B | kds_alloc_censu | 4 | 3,585 | 0.448 | 3585 | 0 | 4 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 11 B | kds_alloc_censu | 4 | 3,200 | 0.400 | 3200 | 0 | 4 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 4 | 1,994 | 0.249 | 274 | 1720 | 4 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 4 | 1,720 | 0.215 | 172 | 1548 | 4 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 1,600 | 0.200 | 1600 | 0 | 8 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 160 B | kds_alloc_censu | 4 | 1,437 | 0.180 | 385 | 1052 | 4 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 46 B | kds_alloc_censu | 4 | 380 | 0.048 | 380 | 0 | 4 |

## cores = 4, n = 1000, insert1 (8000 statements, 8 sessions, table overflow 0)

| kind | site | size | thread name | threads | allocs | / stmt | freed same thread | freed other thread | stacks |
|---|---|---|---|---|---|---|---|---|---|
| frame | `kds::server::CommandDispatcher::DispatchAsync [cache miss, block]` | 1,680 B | kds_alloc_censu | 1 | 2 | 0.000 | 0 | 0 | 1 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 4 | 16,000 | 2.000 | 16000 | 0 | 8 |
| other | `kds::catalog::Schema::FindColumn (schema.cpp:52) <- __libcpp_operator_new` | 2 B | kds_alloc_censu | 4 | 16,000 | 2.000 | 16000 | 0 | 8 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 10 B | kds_alloc_censu | 4 | 12,800 | 1.600 | 12800 | 0 | 4 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 4 | 10,303 | 1.288 | 10043 | 260 | 8 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:736) <- __libcpp_operator_new` | 312 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 7983 | 17 | 4 |
| other | `kds::server::NormalizeInsertRows (command_dispatcher.cpp:8079) <- __libcpp_operator_new` | 240 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::txn::TransactionManager::Begin (manager.cpp:146) <- make_unique` | 168 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::TcpServer::SubmitStatement (tcp_server.cpp:840) <- std::__ndk1::unique_ptr std::__ndk1::make_unique[abi:ne210000]` | 160 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::parser::AstValue* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 160 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::catalog::LogCatRow (catalog.cpp:283) <- __libcpp_operator_new` | 128 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::parser::AstValue* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::txn::TrailEntry* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::parser::IndexColumnRef* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::NormalizeInsertRows (command_dispatcher.cpp:8079) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::CommandDispatcher::InsertOneRow::$_4::operator (command_dispatcher.cpp:11288) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::CommandDispatcher::InsertParsed (command_dispatcher.cpp:10532) <- (shared library)` | 48 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::KwpSession::OnStatementComplete (kwp_session.cpp:924) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::parser::Parser::ParseDeclaredColumnList (parser.cpp:2095) <- (shared library)` | 48 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::txn::UndoLog::LogUndoWrite (undo_log.cpp:55) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::parser::Parser::ParseDeclaredColumnList (parser.cpp:2125) <- (shared library)` | 48 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::storage::PageRef* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 16 |
| other | `kds::txn::InstanceVisibility::PublishCommit (instance_visibility.cpp:340) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 2271 | 4001 | 4 |
| other | `kds::parser::IndexColumnRef* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::txn::UndoLog::LogUndoWrite (undo_log.cpp:52) <- __libcpp_operator_new` | 28 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::parser::Parser::ParseInsert (parser.cpp:2751) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::NormalizeInsertRows (command_dispatcher.cpp:8079) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::EncodeRow (row_codec.cpp:981) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 9 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::ReadBorrow::Position (read_borrow.hpp:119) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:688) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 4 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::KwpSession::SendReady (kwp_session.cpp:441) <- __libcpp_operator_new` | 1 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::CommandDispatcher::LogInsert (command_dispatcher.cpp:9329) <- __libcpp_operator_new` | 44 B | kds_alloc_censu | 4 | 7,949 | 0.994 | 7949 | 0 | 8 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:650) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 4 | 7,920 | 0.990 | 7898 | 14 | 4 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:719) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 4 | 7,920 | 0.990 | 7906 | 14 | 4 |
| other | `kds::server::KwpSession::OnExecute (kwp_session.cpp:829) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 4 | 7,920 | 0.990 | 7898 | 14 | 4 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 57 B | kds_alloc_censu | 4 | 7,200 | 0.900 | 7200 | 0 | 4 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 7 B | kds_alloc_censu | 4 | 6,400 | 0.800 | 6400 | 0 | 8 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 92 B | kds_alloc_censu | 4 | 3,530 | 0.441 | 3530 | 0 | 8 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 62 B | kds_alloc_censu | 4 | 3,530 | 0.441 | 3530 | 0 | 8 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 46 B | kds_alloc_censu | 4 | 3,530 | 0.441 | 3530 | 0 | 8 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 94 B | kds_alloc_censu | 4 | 3,435 | 0.429 | 3435 | 0 | 8 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 63 B | kds_alloc_censu | 4 | 3,435 | 0.429 | 3435 | 0 | 8 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 47 B | kds_alloc_censu | 4 | 3,435 | 0.429 | 3435 | 0 | 8 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 11 B | kds_alloc_censu | 4 | 3,200 | 0.400 | 3200 | 0 | 4 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 4 | 2,303 | 0.288 | 645 | 1658 | 8 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 160 B | kds_alloc_censu | 4 | 1,721 | 0.215 | 371 | 1350 | 8 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 1,600 | 0.200 | 1600 | 0 | 6 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 320 B | kds_alloc_censu | 4 | 1,282 | 0.160 | 388 | 894 | 8 |
| other | `kds::wal::FileLogDevice::SyncTimed (file_log_device.cpp:767) <- __libcpp_operator_new` | 16 B | kds-wal-writer | 1 | 1,175 | 0.147 | 1175 | 0 | 1 |
| other | `kds::btree::CollectKeyed (btree.cpp:769) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 4 | 830 | 0.104 | 830 | 0 | 4 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 55 B | kds_alloc_censu | 4 | 720 | 0.090 | 720 | 0 | 4 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 96 B | kds_alloc_censu | 4 | 638 | 0.080 | 638 | 0 | 6 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 4 | 638 | 0.080 | 638 | 0 | 6 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 638 | 0.080 | 638 | 0 | 6 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 90 B | kds_alloc_censu | 4 | 397 | 0.050 | 397 | 0 | 7 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 61 B | kds_alloc_censu | 4 | 397 | 0.050 | 397 | 0 | 7 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 45 B | kds_alloc_censu | 4 | 397 | 0.050 | 397 | 0 | 7 |

## cores = 4, n = 1000, named (752 statements, 8 sessions, table overflow 0)

| kind | site | size | thread name | threads | allocs | / stmt | freed same thread | freed other thread | stacks |
|---|---|---|---|---|---|---|---|---|---|
| frame | `kds::server::CommandDispatcher::DispatchAsync [cache miss, block]` | 1,680 B | kds_alloc_censu | 1 | 3 | 0.004 | 0 | 0 | 2 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 4 | 1,504 | 2.000 | 1504 | 0 | 8 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 4 | 1,138 | 1.513 | 1112 | 26 | 8 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 9 B | kds_alloc_censu | 4 | 1,104 | 1.468 | 1104 | 0 | 4 |
| other | `kds::parser::AstValue* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 320 B | kds_alloc_censu | 4 | 752 | 1.000 | 752 | 0 | 8 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:736) <- __libcpp_operator_new` | 312 B | kds_alloc_censu | 4 | 752 | 1.000 | 742 | 10 | 4 |
| other | `kds::txn::TransactionManager::Begin (manager.cpp:146) <- make_unique` | 168 B | kds_alloc_censu | 4 | 752 | 1.000 | 752 | 0 | 8 |
| other | `kds::server::CommandDispatcher::InsertOneRow (command_dispatcher.cpp:11137) <- __libcpp_operator_new` | 160 B | kds_alloc_censu | 4 | 752 | 1.000 | 752 | 0 | 8 |
| other | `kds::server::TcpServer::SubmitStatement (tcp_server.cpp:840) <- std::__ndk1::unique_ptr std::__ndk1::make_unique[abi:ne210000]` | 160 B | kds_alloc_censu | 4 | 752 | 1.000 | 752 | 0 | 8 |
| other | `kds::parser::AstValue* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 160 B | kds_alloc_censu | 4 | 752 | 1.000 | 752 | 0 | 8 |
| other | `kds::parser::AstValue* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 4 | 752 | 1.000 | 752 | 0 | 8 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 4 | 752 | 1.000 | 752 | 0 | 4 |
| other | `kds::txn::TrailEntry* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 4 | 752 | 1.000 | 752 | 0 | 8 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:650) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 752 | 1.000 | 734 | 10 | 4 |
| other | `kds::server::KwpSession::OnStatementComplete (kwp_session.cpp:924) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 752 | 1.000 | 752 | 0 | 8 |
| other | `kds::server::CommandDispatcher::InsertOneRow::$_4::operator (command_dispatcher.cpp:11288) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 752 | 1.000 | 752 | 0 | 8 |
| other | `kds::server::KwpSession::OnExecute (kwp_session.cpp:829) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 752 | 1.000 | 734 | 10 | 4 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:719) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 752 | 1.000 | 742 | 10 | 4 |
| other | `kds::txn::UndoLog::LogUndoWrite (undo_log.cpp:55) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 752 | 1.000 | 752 | 0 | 4 |
| other | `kds::storage::PageRef* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 4 | 752 | 1.000 | 752 | 0 | 10 |
| other | `kds::txn::InstanceVisibility::PublishCommit (instance_visibility.cpp:340) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 4 | 752 | 1.000 | 0 | 116 | 4 |
| other | `kds::txn::UndoLog::LogUndoWrite (undo_log.cpp:52) <- __libcpp_operator_new` | 28 B | kds_alloc_censu | 4 | 752 | 1.000 | 752 | 0 | 4 |
| other | `kds::parser::Parser::ParseInsert (parser.cpp:2751) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 4 | 752 | 1.000 | 752 | 0 | 8 |
| other | `kds::exec::EncodeRow (row_codec.cpp:981) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 4 | 752 | 1.000 | 752 | 0 | 8 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 4 | 752 | 1.000 | 752 | 0 | 4 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 9 B | kds_alloc_censu | 4 | 752 | 1.000 | 752 | 0 | 8 |
| other | `kds::server::ReadBorrow::Position (read_borrow.hpp:119) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 752 | 1.000 | 752 | 0 | 8 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:688) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 752 | 1.000 | 752 | 0 | 4 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 752 | 1.000 | 752 | 0 | 4 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 4 B | kds_alloc_censu | 4 | 752 | 1.000 | 752 | 0 | 8 |
| other | `kds::server::KwpSession::SendReady (kwp_session.cpp:441) <- __libcpp_operator_new` | 1 B | kds_alloc_censu | 4 | 752 | 1.000 | 752 | 0 | 8 |
| other | `kds::server::CommandDispatcher::LogInsert (command_dispatcher.cpp:9329) <- __libcpp_operator_new` | 44 B | kds_alloc_censu | 4 | 749 | 0.996 | 749 | 0 | 8 |
| other | `kds::server::CommandDispatcher::InsertParsed (command_dispatcher.cpp:10532) <- (shared library)` | 48 B | kds_alloc_censu | 4 | 748 | 0.995 | 748 | 0 | 8 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 6 B | kds_alloc_censu | 4 | 552 | 0.734 | 552 | 0 | 8 |
| other | `kds::btree::CollectKeyed (btree.cpp:769) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 2 | 498 | 0.662 | 498 | 0 | 2 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 10 B | kds_alloc_censu | 3 | 400 | 0.532 | 400 | 0 | 3 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 50 B | kds_alloc_censu | 4 | 388 | 0.516 | 388 | 0 | 4 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 4 | 386 | 0.513 | 238 | 148 | 8 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 92 B | kds_alloc_censu | 4 | 366 | 0.487 | 366 | 0 | 8 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 62 B | kds_alloc_censu | 4 | 366 | 0.487 | 366 | 0 | 8 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 46 B | kds_alloc_censu | 4 | 366 | 0.487 | 366 | 0 | 8 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 49 B | kds_alloc_censu | 4 | 330 | 0.439 | 330 | 0 | 4 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 90 B | kds_alloc_censu | 4 | 238 | 0.316 | 238 | 0 | 8 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 61 B | kds_alloc_censu | 4 | 238 | 0.316 | 238 | 0 | 8 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 45 B | kds_alloc_censu | 4 | 238 | 0.316 | 238 | 0 | 8 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 7 B | kds_alloc_censu | 3 | 200 | 0.266 | 200 | 0 | 4 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 160 B | kds_alloc_censu | 4 | 153 | 0.203 | 58 | 95 | 8 |
| other | `kds::wal::FileLogDevice::SyncTimed (file_log_device.cpp:767) <- __libcpp_operator_new` | 16 B | kds-wal-writer | 1 | 108 | 0.144 | 108 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 94 B | kds_alloc_censu | 4 | 89 | 0.118 | 89 | 0 | 8 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 63 B | kds_alloc_censu | 4 | 89 | 0.118 | 89 | 0 | 8 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 47 B | kds_alloc_censu | 4 | 89 | 0.118 | 89 | 0 | 8 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 320 B | kds_alloc_censu | 4 | 78 | 0.104 | 24 | 54 | 8 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 88 B | kds_alloc_censu | 4 | 55 | 0.073 | 55 | 0 | 7 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 60 B | kds_alloc_censu | 4 | 55 | 0.073 | 55 | 0 | 7 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 44 B | kds_alloc_censu | 4 | 55 | 0.073 | 55 | 0 | 7 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 30 | 0.040 | 30 | 0 | 4 |

## cores = 4, n = 1000, ixinsert (8000 statements, 8 sessions, table overflow 0)

| kind | site | size | thread name | threads | allocs | / stmt | freed same thread | freed other thread | stacks |
|---|---|---|---|---|---|---|---|---|---|
| frame | `kds::server::CommandDispatcher::DispatchAsync [cache miss, block]` | 1,680 B | kds_alloc_censu | 1 | 1 | 0.000 | 0 | 0 | 1 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 4 | 16,000 | 2.000 | 16000 | 0 | 8 |
| other | `kds::storage::PageRef* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 4 | 16,000 | 2.000 | 16000 | 0 | 23 |
| other | `kds::catalog::Schema::FindColumn (schema.cpp:52) <- __libcpp_operator_new` | 2 B | kds_alloc_censu | 4 | 16,000 | 2.000 | 16000 | 0 | 8 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 10 B | kds_alloc_censu | 4 | 12,800 | 1.600 | 12800 | 0 | 4 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 4 | 9,868 | 1.234 | 9640 | 228 | 8 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:736) <- __libcpp_operator_new` | 312 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 7974 | 26 | 4 |
| other | `kds::server::NormalizeInsertRows (command_dispatcher.cpp:8079) <- __libcpp_operator_new` | 240 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::txn::TransactionManager::Begin (manager.cpp:146) <- make_unique` | 168 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::TcpServer::SubmitStatement (tcp_server.cpp:840) <- std::__ndk1::unique_ptr std::__ndk1::make_unique[abi:ne210000]` | 160 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::parser::AstValue* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 160 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::catalog::LogCatRow (catalog.cpp:283) <- __libcpp_operator_new` | 128 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::parser::AstValue* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::txn::TrailEntry* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::parser::IndexColumnRef* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 57 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:650) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 7966 | 26 | 4 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:719) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 7974 | 26 | 4 |
| other | `kds::server::KwpSession::OnExecute (kwp_session.cpp:829) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 7966 | 26 | 4 |
| other | `kds::server::NormalizeInsertRows (command_dispatcher.cpp:8079) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::CommandDispatcher::InsertOneRow::$_4::operator (command_dispatcher.cpp:11288) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::CommandDispatcher::InsertParsed (command_dispatcher.cpp:10532) <- (shared library)` | 48 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::KwpSession::OnStatementComplete (kwp_session.cpp:924) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::parser::Parser::ParseDeclaredColumnList (parser.cpp:2095) <- (shared library)` | 48 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::txn::UndoLog::LogUndoWrite (undo_log.cpp:55) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::parser::Parser::ParseDeclaredColumnList (parser.cpp:2125) <- (shared library)` | 48 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::txn::InstanceVisibility::PublishCommit (instance_visibility.cpp:340) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 737 | 5946 | 4 |
| other | `kds::parser::IndexColumnRef* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::txn::UndoLog::LogUndoWrite (undo_log.cpp:52) <- __libcpp_operator_new` | 28 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::parser::Parser::ParseInsert (parser.cpp:2751) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::NormalizeInsertRows (command_dispatcher.cpp:8079) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::EncodeRow (row_codec.cpp:981) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::AppendIndexEntry (index_maintain.cpp:255) <- __libcpp_operator_new` | 17 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 9 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::ReadBorrow::Position (read_borrow.hpp:119) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:688) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 4 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::KwpSession::SendReady (kwp_session.cpp:441) <- __libcpp_operator_new` | 1 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::CommandDispatcher::LogIndexWrite (command_dispatcher.cpp:9185) <- __libcpp_operator_new` | 21 B | kds_alloc_censu | 4 | 7,972 | 0.997 | 7972 | 0 | 4 |
| other | `kds::server::CommandDispatcher::LogInsert (command_dispatcher.cpp:9329) <- __libcpp_operator_new` | 44 B | kds_alloc_censu | 4 | 7,950 | 0.994 | 7950 | 0 | 8 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 7 B | kds_alloc_censu | 4 | 6,400 | 0.800 | 6400 | 0 | 8 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 92 B | kds_alloc_censu | 4 | 3,541 | 0.443 | 3541 | 0 | 8 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 62 B | kds_alloc_censu | 4 | 3,541 | 0.443 | 3541 | 0 | 8 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 46 B | kds_alloc_censu | 4 | 3,541 | 0.443 | 3541 | 0 | 8 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 94 B | kds_alloc_censu | 4 | 3,432 | 0.429 | 3432 | 0 | 8 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 63 B | kds_alloc_censu | 4 | 3,432 | 0.429 | 3432 | 0 | 8 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 47 B | kds_alloc_censu | 4 | 3,432 | 0.429 | 3432 | 0 | 8 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 11 B | kds_alloc_censu | 4 | 3,200 | 0.400 | 3200 | 0 | 4 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 4 | 1,868 | 0.234 | 572 | 1296 | 8 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 1,600 | 0.200 | 1600 | 0 | 6 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 160 B | kds_alloc_censu | 4 | 1,353 | 0.169 | 277 | 1076 | 8 |
| other | `kds::wal::FileLogDevice::SyncTimed (file_log_device.cpp:767) <- __libcpp_operator_new` | 16 B | kds-wal-writer | 1 | 1,089 | 0.136 | 1088 | 0 | 1 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 320 B | kds_alloc_censu | 4 | 1,055 | 0.132 | 306 | 749 | 8 |
| other | `kds::btree::CollectKeyed (btree.cpp:769) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 3 | 664 | 0.083 | 664 | 0 | 3 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 96 B | kds_alloc_censu | 4 | 640 | 0.080 | 640 | 0 | 7 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 4 | 640 | 0.080 | 640 | 0 | 7 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 640 | 0.080 | 640 | 0 | 7 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 90 B | kds_alloc_censu | 4 | 387 | 0.048 | 387 | 0 | 8 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 61 B | kds_alloc_censu | 4 | 387 | 0.048 | 387 | 0 | 8 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 45 B | kds_alloc_censu | 4 | 387 | 0.048 | 387 | 0 | 8 |

## cores = 4, n = 1000, update1 (8000 statements, 8 sessions, table overflow 0)

| kind | site | size | thread name | threads | allocs | / stmt | freed same thread | freed other thread | stacks |
|---|---|---|---|---|---|---|---|---|---|
| other | `kds::catalog::Schema::FindColumn (schema.cpp:52) <- __libcpp_operator_new` | 2 B | kds_alloc_censu | 4 | 32,000 | 4.000 | 32000 | 0 | 24 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 4 | 16,000 | 2.000 | 16000 | 0 | 8 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 10 B | kds_alloc_censu | 4 | 12,800 | 1.600 | 12800 | 0 | 4 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 4 | 8,799 | 1.100 | 8240 | 559 | 8 |
| other | `kds::parser::Condition* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 456 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:736) <- __libcpp_operator_new` | 312 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 7986 | 14 | 4 |
| other | `kds::server::CommandDispatcher::UpdateParsed (command_dispatcher.cpp:16820) <- __libcpp_operator_new` | 240 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::CommandDispatcher::WriteWalk::WriteWalk (command_dispatcher.cpp:15902) <- __libcpp_operator_new` | 240 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::txn::TransactionManager::Begin (manager.cpp:146) <- make_unique` | 168 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::TcpServer::SubmitStatement (tcp_server.cpp:840) <- std::__ndk1::unique_ptr std::__ndk1::make_unique[abi:ne210000]` | 160 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::parser::Assignment* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 128 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::exec::StepPredicate* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 120 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::exec::CompileAssignments (step_compiler.cpp:2700) <- __libcpp_operator_new` | 104 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::CommandDispatcher::UpdateParsed (command_dispatcher.cpp:16783) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::txn::UndoLog::LogUndoWrite (undo_log.cpp:55) <- __libcpp_operator_new` | 72 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::exec::OneRelationScope (step_compiler.cpp:2796) <- __libcpp_operator_new` | 72 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::txn::TrailEntry* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::txn::UndoLog::LogUndoWrite (undo_log.cpp:52) <- __libcpp_operator_new` | 52 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::CommandDispatcher::UpdateParsed::$_6::operator (command_dispatcher.cpp:17156) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::CommandDispatcher::UpdateParsed::$_6::operator (command_dispatcher.cpp:17289) <- __libcpp_operator_new` | 44 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::txn::InstanceVisibility::PublishCommit (instance_visibility.cpp:340) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 679 | 5589 | 4 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 29 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 26 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::CommandDispatcher::WriteWalk::Judge (command_dispatcher.cpp:15965) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::exec::EncodeAssigned (row_codec.cpp:1032) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::txn::TransactionManager::NoteOverwrite (manager.cpp:241) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::CommandDispatcher::UpdateParsed (command_dispatcher.cpp:16784) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 13 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 9 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::ReadBorrow::Position (read_borrow.hpp:119) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:688) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::exec::ChainFrame::Open (chain_frame.hpp:48) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::CompileAssignments (step_compiler.cpp:2717) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::CommandDispatcher::WriteWalk::WriteWalk (command_dispatcher.cpp:15901) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 4 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::KwpSession::SendReady (kwp_session.cpp:441) <- __libcpp_operator_new` | 1 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:650) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 4 | 7,195 | 0.899 | 7176 | 11 | 4 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:719) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 4 | 7,195 | 0.899 | 7184 | 11 | 4 |
| other | `kds::server::KwpSession::OnExecute (kwp_session.cpp:829) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 4 | 7,195 | 0.899 | 7176 | 11 | 4 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 7 B | kds_alloc_censu | 4 | 6,400 | 0.800 | 6400 | 0 | 8 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 54 B | kds_alloc_censu | 4 | 3,601 | 0.450 | 3601 | 0 | 4 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 55 B | kds_alloc_censu | 4 | 3,594 | 0.449 | 3594 | 0 | 4 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 11 B | kds_alloc_censu | 4 | 3,200 | 0.400 | 3200 | 0 | 4 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 1,600 | 0.200 | 1600 | 0 | 8 |
| other | `kds::wal::FileLogDevice::SyncTimed (file_log_device.cpp:767) <- __libcpp_operator_new` | 16 B | kds-wal-writer | 1 | 1,132 | 0.141 | 1132 | 0 | 1 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:650) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 805 | 0.101 | 802 | 3 | 4 |
| other | `kds::server::KwpSession::OnExecute (kwp_session.cpp:829) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 805 | 0.101 | 802 | 3 | 4 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:719) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 805 | 0.101 | 802 | 3 | 4 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 4 | 799 | 0.100 | 216 | 583 | 8 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 53 B | kds_alloc_censu | 4 | 703 | 0.088 | 703 | 0 | 4 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 160 B | kds_alloc_censu | 4 | 610 | 0.076 | 78 | 532 | 8 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 320 B | kds_alloc_censu | 4 | 533 | 0.067 | 130 | 403 | 8 |

## cores = 4, n = 1000, named_point (8000 statements, 8 sessions, table overflow 0)

| kind | site | size | thread name | threads | allocs | / stmt | freed same thread | freed other thread | stacks |
|---|---|---|---|---|---|---|---|---|---|
| other | `kds::exec::ChainRunner::Run (step_vm.cpp:302) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 16,000 | 2.000 | 16000 | 0 | 16 |
| other | `kds::server::CommandDispatcher::HandleSelect (command_dispatcher.cpp:13380) <- __libcpp_operator_new` | 2,448 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::parser::SelectStmt::SelectStmt (ast.hpp:782) <- __libcpp_operator_new` | 456 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:736) <- __libcpp_operator_new` | 312 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 7990 | 10 | 4 |
| other | `kds::exec::ChainRunner::Run (step_vm.cpp:303) <- __libcpp_operator_new` | 240 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::parser::Bind (kept_parse.cpp:256) <- __libcpp_operator_new` | 176 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 7990 | 10 | 4 |
| other | `kds::server::TcpServer::SubmitStatement (tcp_server.cpp:840) <- std::__ndk1::unique_ptr std::__ndk1::make_unique[abi:ne210000]` | 160 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::Step::Step (step_chain.hpp:677) <- __libcpp_operator_new` | 120 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 7990 | 5 | 8 |
| other | `kds::server::DescribeFields (command_dispatcher.cpp:9602) <- __libcpp_operator_new` | 120 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:714) <- __libcpp_operator_new` | 88 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 7990 | 10 | 4 |
| other | `kds::exec::ScanKernelTerm* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:153) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:714) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 7990 | 10 | 4 |
| other | `kds::server::WireResultSink::EncodeProjectedRow (kwp_session.cpp:302) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 46 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::WireResultSink::Seal (kwp_session.cpp:359) <- __libcpp_operator_new` | 38 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::WireResultSink::Emit (kwp_session.cpp:350) <- __libcpp_operator_new` | 36 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::WireResultSink::EncodeProjectedRow (kwp_session.cpp:292) <- __libcpp_operator_new` | 36 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::wire::DecodeBindParams (row_codec.cpp:486) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:153) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:714) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::WireResultSink::Batch* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::ChainRunner::AcceptTupleAt (step_vm.cpp:3205) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 26 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::parser::Bind (kept_parse.cpp:275) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 7990 | 10 | 4 |
| other | `kds::exec::ChainRunner::AcceptTupleAt (step_vm.cpp:3120) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::parser::Bind (kept_parse.cpp:258) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 7990 | 10 | 4 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 20 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::DescribeStar (command_dispatcher.cpp:9650) <- __libcpp_operator_new` | 18 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:150) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::DescribeStar (command_dispatcher.cpp:9652) <- __libcpp_operator_new` | 12 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::DescribeStar (command_dispatcher.cpp:9651) <- __libcpp_operator_new` | 12 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 10 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 9 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:149) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::ChainFrame::Open (chain_frame.hpp:48) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::ReadBorrow::Position (read_borrow.hpp:119) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::parser::KeptParse::Fill (kept_parse.cpp:242) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 4 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:148) <- __libcpp_operator_new` | 4 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:146) <- __libcpp_operator_new` | 2 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::Step::Step (step_chain.hpp:677) <- __libcpp_operator_new` | 2 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 7990 | 5 | 8 |
| other | `kds::server::KwpSession::SendReady (kwp_session.cpp:441) <- __libcpp_operator_new` | 1 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:146) <- __libcpp_operator_new` | 1 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::parser::Bind (kept_parse.cpp:260) <- __libcpp_operator_new` | 1 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::exec::StepChain::StepChain (step_chain.hpp:1080) <- __libcpp_operator_new` | 704 B | kds_alloc_censu | 4 | 7,990 | 0.999 | 7990 | 0 | 8 |
| other | `kds::exec::StepChain::StepChain (step_chain.hpp:1080) <- __libcpp_operator_new` | 72 B | kds_alloc_censu | 4 | 7,990 | 0.999 | 7990 | 0 | 8 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 51 B | kds_alloc_censu | 4 | 6,400 | 0.800 | 6400 | 0 | 4 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 10 B | kds_alloc_censu | 4 | 6,400 | 0.800 | 6400 | 0 | 4 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 7 B | kds_alloc_censu | 4 | 6,400 | 0.800 | 6400 | 0 | 8 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:718) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 4 | 4,008 | 0.501 | 4001 | 7 | 4 |
| other | `kds::server::KwpSession::OnExecute (kwp_session.cpp:829) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 4 | 4,008 | 0.501 | 3998 | 7 | 4 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:718) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 3,992 | 0.499 | 3989 | 3 | 4 |
| other | `kds::server::KwpSession::OnExecute (kwp_session.cpp:829) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 3,992 | 0.499 | 3984 | 3 | 4 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 4 | 2,756 | 0.344 | 772 | 1984 | 4 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 4 | 1,984 | 0.248 | 348 | 1636 | 4 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 52 B | kds_alloc_censu | 4 | 1,600 | 0.200 | 1600 | 0 | 4 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 11 B | kds_alloc_censu | 4 | 1,600 | 0.200 | 1600 | 0 | 4 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 1,600 | 0.200 | 1600 | 0 | 7 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 160 B | kds_alloc_censu | 4 | 1,283 | 0.160 | 506 | 777 | 4 |

## cores = 4, n = 1000, join_point (8000 statements, 8 sessions, table overflow 0)

| kind | site | size | thread name | threads | allocs | / stmt | freed same thread | freed other thread | stacks |
|---|---|---|---|---|---|---|---|---|---|
| frame | `kds::server::CommandDispatcher::DispatchAsync [cache miss, block]` | 1,680 B | kds_alloc_censu | 1 | 2 | 0.000 | 0 | 0 | 1 |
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
| other | `kds::server::CommandDispatcher::HandleSelect (command_dispatcher.cpp:13380) <- __libcpp_operator_new` | 2,448 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::CompileBound (step_compiler.cpp:3722) <- __libcpp_operator_new` | 2,112 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::exec::ChainRunner::Run (step_vm.cpp:303) <- __libcpp_operator_new` | 640 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::parser::JoinClause* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 528 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::StepPredicate* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 480 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::parser::Condition* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 456 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:736) <- __libcpp_operator_new` | 312 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 7982 | 18 | 4 |
| other | `kds::exec::CompileBlock (step_compiler.cpp:3096) <- __libcpp_operator_new` | 288 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::parser::SelectItem* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 288 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::parser::JoinClause* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 264 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::StepPredicate* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 240 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::exec::CompileBlock::$_2::operator (step_compiler.cpp:3147) <- __libcpp_operator_new` | 216 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::parser::Parser::ParseSelect (parser.cpp:3616) <- __libcpp_operator_new` | 168 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::TcpServer::SubmitStatement (tcp_server.cpp:840) <- std::__ndk1::unique_ptr std::__ndk1::make_unique[abi:ne210000]` | 160 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 160 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::exec::CompileBlock (step_compiler.cpp:3096) <- __libcpp_operator_new` | 144 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::parser::SelectItem* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 144 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::ChainRunner::AcceptTupleAt (step_vm.cpp:3205) <- __libcpp_operator_new` | 128 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::DescribeFields (command_dispatcher.cpp:9602) <- __libcpp_operator_new` | 120 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2638) <- __libcpp_operator_new` | 96 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::exec::CompileBound (step_compiler.cpp:3808) <- __libcpp_operator_new` | 96 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:153) <- __libcpp_operator_new` | 88 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 73 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::CompileBlock (step_compiler.cpp:3096) <- __libcpp_operator_new` | 72 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::parser::SelectItem* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 72 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::ScanKernelTerm* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::exec::ChainRunner::AcceptTupleAt (step_vm.cpp:3205) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2638) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::exec::CompileBound (step_compiler.cpp:3808) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::WireResultSink::EncodeProjectedRow (kwp_session.cpp:302) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 46 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:153) <- __libcpp_operator_new` | 44 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::WireResultSink::Seal (kwp_session.cpp:359) <- __libcpp_operator_new` | 38 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::WireResultSink::Emit (kwp_session.cpp:350) <- __libcpp_operator_new` | 36 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::WireResultSink::EncodeProjectedRow (kwp_session.cpp:292) <- __libcpp_operator_new` | 36 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::exec::CompileBlock::$_2::operator (step_compiler.cpp:3155) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::ReadBorrow::Position (read_borrow.hpp:119) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::WireResultSink::Batch* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::parser::Parser::CheckDistinctBindings (parser.cpp:3436) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::CompileBlock (step_compiler.cpp:3057) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::ChainRunner::AcceptTupleAt (step_vm.cpp:3205) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 26 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2638) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::exec::ChainRunner::AcceptTupleAt (step_vm.cpp:3120) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::exec::CompileBlock (step_compiler.cpp:3171) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::CompileBlock (step_compiler.cpp:3169) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::CompileBound (step_compiler.cpp:3808) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::exec::ChainFrame::Open (chain_frame.hpp:48) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2637) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:150) <- __libcpp_operator_new` | 22 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 20 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::CompileBlock::$_2::operator (step_compiler.cpp:3155) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::CompileBlock (step_compiler.cpp:3057) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2640) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::parser::Parser::CheckDistinctBindings (parser.cpp:3436) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::ReadBorrow::Position (read_borrow.hpp:119) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2641) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2637) <- __libcpp_operator_new` | 12 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:149) <- __libcpp_operator_new` | 11 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 10 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 9 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2640) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::exec::CompileBlock::$_2::operator (step_compiler.cpp:3155) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:688) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::parser::Parser::CheckDistinctBindings (parser.cpp:3435) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2641) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::ReadBorrow::Position (read_borrow.hpp:119) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::exec::CompileBlock (step_compiler.cpp:3056) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2637) <- __libcpp_operator_new` | 6 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 4 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:148) <- __libcpp_operator_new` | 4 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2640) <- __libcpp_operator_new` | 4 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2641) <- __libcpp_operator_new` | 4 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:146) <- __libcpp_operator_new` | 2 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::KwpSession::SendReady (kwp_session.cpp:441) <- __libcpp_operator_new` | 1 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:146) <- __libcpp_operator_new` | 1 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::KwpSession::OnExecute (kwp_session.cpp:829) <- __libcpp_operator_new` | 192 B | kds_alloc_censu | 4 | 7,927 | 0.991 | 7901 | 18 | 4 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:650) <- __libcpp_operator_new` | 192 B | kds_alloc_censu | 4 | 7,927 | 0.991 | 7901 | 18 | 4 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:719) <- __libcpp_operator_new` | 192 B | kds_alloc_censu | 4 | 7,927 | 0.991 | 7909 | 18 | 4 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 191 B | kds_alloc_censu | 4 | 7,169 | 0.896 | 7169 | 0 | 4 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 7 B | kds_alloc_censu | 4 | 6,400 | 0.800 | 6400 | 0 | 8 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 11 B | kds_alloc_censu | 4 | 3,200 | 0.400 | 3200 | 0 | 4 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 4 | 2,972 | 0.371 | 604 | 2368 | 4 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 4 | 2,368 | 0.296 | 112 | 2256 | 4 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 160 B | kds_alloc_censu | 4 | 2,212 | 0.277 | 629 | 1583 | 4 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 1,600 | 0.200 | 1600 | 0 | 6 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 190 B | kds_alloc_censu | 4 | 747 | 0.093 | 747 | 0 | 4 |

## cores = 4, n = 1000, range201 (8000 statements, 8 sessions, table overflow 0)

| kind | site | size | thread name | threads | allocs | / stmt | freed same thread | freed other thread | stacks |
|---|---|---|---|---|---|---|---|---|---|
| frame | `Run [cache miss, block]` | 400 B | kds_alloc_censu | 4 | 4 | 0.001 | 0 | 0 | 4 |
| frame | `Execute [cache miss, block]` | 272 B | kds_alloc_censu | 4 | 4 | 0.001 | 0 | 0 | 4 |
| frame | `CompleteSelect [cache miss, block]` | 272 B | kds_alloc_censu | 4 | 4 | 0.001 | 0 | 0 | 4 |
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
| other | `kds::server::CommandDispatcher::HandleSelect (command_dispatcher.cpp:13380) <- __libcpp_operator_new` | 2,448 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::WireResultSink::Emit (kwp_session.cpp:350) <- __libcpp_operator_new` | 2,304 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::WireResultSink::Emit (kwp_session.cpp:350) <- __libcpp_operator_new` | 1,152 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::parser::BoolExpr* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 976 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::parser::Condition* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 912 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::exec::CompileBound (step_compiler.cpp:3722) <- __libcpp_operator_new` | 704 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::WireResultSink::Emit (kwp_session.cpp:350) <- __libcpp_operator_new` | 576 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::parser::BoolExpr* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 488 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::parser::Condition* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 456 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:736) <- __libcpp_operator_new` | 312 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 7986 | 14 | 4 |
| other | `kds::server::WireResultSink::Emit (kwp_session.cpp:350) <- __libcpp_operator_new` | 288 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::ChainRunner::Run (step_vm.cpp:303) <- __libcpp_operator_new` | 240 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::TcpServer::SubmitStatement (tcp_server.cpp:840) <- std::__ndk1::unique_ptr std::__ndk1::make_unique[abi:ne210000]` | 160 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::WireResultSink::Emit (kwp_session.cpp:350) <- __libcpp_operator_new` | 144 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::ScanKernelTerm* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 128 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::DescribeFields (command_dispatcher.cpp:9602) <- __libcpp_operator_new` | 120 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2646) <- __libcpp_operator_new` | 96 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::exec::CompileBlock (step_compiler.cpp:3096) <- __libcpp_operator_new` | 72 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::WireResultSink::Emit (kwp_session.cpp:350) <- __libcpp_operator_new` | 72 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::ScanKernelTerm* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:153) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:719) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 7986 | 14 | 4 |
| other | `kds::server::KwpSession::OnExecute (kwp_session.cpp:829) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 7978 | 14 | 4 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:650) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 7978 | 14 | 4 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::WireResultSink::EncodeProjectedRow (kwp_session.cpp:302) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2646) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::WireResultSink::Emit (kwp_session.cpp:350) <- __libcpp_operator_new` | 36 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:153) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::ChainRunner::AcceptTupleAt (step_vm.cpp:3205) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::WireResultSink::Batch* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 26 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::ChainRunner::AcceptTupleAt (step_vm.cpp:3120) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2646) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 20 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::DescribeStar (command_dispatcher.cpp:9650) <- __libcpp_operator_new` | 18 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:150) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::DescribeStar (command_dispatcher.cpp:9652) <- __libcpp_operator_new` | 12 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::DescribeStar (command_dispatcher.cpp:9651) <- __libcpp_operator_new` | 12 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 10 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 9 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:149) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::ChainFrame::Open (chain_frame.hpp:48) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:688) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::parser::Parser::CheckDistinctBindings (parser.cpp:3435) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::ReadBorrow::Position (read_borrow.hpp:119) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::exec::CompileBlock (step_compiler.cpp:3056) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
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
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 1,600 | 0.200 | 1600 | 0 | 4 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 4 | 467 | 0.058 | 467 | 0 | 4 |

## cores = 4, n = 10000, point (8000 statements, 8 sessions, table overflow 0)

| kind | site | size | thread name | threads | allocs | / stmt | freed same thread | freed other thread | stacks |
|---|---|---|---|---|---|---|---|---|---|
| frame | `kds::server::CommandDispatcher::DispatchAsync [cache miss, block]` | 1,680 B | kds_alloc_censu | 1 | 1 | 0.000 | 0 | 0 | 1 |
| other | `kds::exec::StepPredicate* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 120 B | kds_alloc_censu | 4 | 16,000 | 2.000 | 16000 | 0 | 8 |
| other | `kds::exec::ChainRunner::Run (step_vm.cpp:302) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 16,000 | 2.000 | 16000 | 0 | 16 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 10 B | kds_alloc_censu | 4 | 12,800 | 1.600 | 12800 | 0 | 4 |
| other | `kds::server::CommandDispatcher::HandleSelect (command_dispatcher.cpp:13380) <- __libcpp_operator_new` | 2,448 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::CompileBound (step_compiler.cpp:3722) <- __libcpp_operator_new` | 704 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::parser::Condition* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 456 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:736) <- __libcpp_operator_new` | 312 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 7971 | 29 | 4 |
| other | `kds::exec::ChainRunner::Run (step_vm.cpp:303) <- __libcpp_operator_new` | 240 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::TcpServer::SubmitStatement (tcp_server.cpp:840) <- std::__ndk1::unique_ptr std::__ndk1::make_unique[abi:ne210000]` | 160 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::DescribeFields (command_dispatcher.cpp:9602) <- __libcpp_operator_new` | 120 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2646) <- __libcpp_operator_new` | 96 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::exec::CompileBlock (step_compiler.cpp:3096) <- __libcpp_operator_new` | 72 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::ScanKernelTerm* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:153) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:650) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 7963 | 29 | 4 |
| other | `kds::server::WireResultSink::EncodeProjectedRow (kwp_session.cpp:302) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::KwpSession::OnExecute (kwp_session.cpp:829) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 7963 | 29 | 4 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:719) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 7971 | 29 | 4 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2646) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 46 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::WireResultSink::Seal (kwp_session.cpp:359) <- __libcpp_operator_new` | 38 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::WireResultSink::Emit (kwp_session.cpp:350) <- __libcpp_operator_new` | 36 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::WireResultSink::EncodeProjectedRow (kwp_session.cpp:292) <- __libcpp_operator_new` | 36 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:153) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::WireResultSink::Batch* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::ChainRunner::AcceptTupleAt (step_vm.cpp:3205) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 26 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::ChainRunner::AcceptTupleAt (step_vm.cpp:3120) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2646) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 20 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::DescribeStar (command_dispatcher.cpp:9650) <- __libcpp_operator_new` | 18 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:150) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::DescribeStar (command_dispatcher.cpp:9652) <- __libcpp_operator_new` | 12 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::DescribeStar (command_dispatcher.cpp:9651) <- __libcpp_operator_new` | 12 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 10 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 9 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:149) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::ChainFrame::Open (chain_frame.hpp:48) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:688) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::parser::Parser::CheckDistinctBindings (parser.cpp:3435) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::ReadBorrow::Position (read_borrow.hpp:119) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::exec::CompileBlock (step_compiler.cpp:3056) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 4 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:148) <- __libcpp_operator_new` | 4 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::catalog::Schema::FindColumn (schema.cpp:52) <- __libcpp_operator_new` | 2 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:146) <- __libcpp_operator_new` | 2 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::CompileBound (step_compiler.cpp:4256) <- __libcpp_operator_new` | 2 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::KwpSession::SendReady (kwp_session.cpp:441) <- __libcpp_operator_new` | 1 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:146) <- __libcpp_operator_new` | 1 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 7 B | kds_alloc_censu | 4 | 6,400 | 0.800 | 6400 | 0 | 8 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 50 B | kds_alloc_censu | 4 | 3,991 | 0.499 | 3991 | 0 | 4 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 49 B | kds_alloc_censu | 4 | 3,608 | 0.451 | 3608 | 0 | 4 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 11 B | kds_alloc_censu | 4 | 3,200 | 0.400 | 3200 | 0 | 4 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 4 | 2,251 | 0.281 | 420 | 1831 | 4 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 4 | 1,831 | 0.229 | 309 | 1522 | 4 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 1,600 | 0.200 | 1600 | 0 | 7 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 160 B | kds_alloc_censu | 4 | 1,343 | 0.168 | 411 | 932 | 4 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 367 | 0.046 | 367 | 0 | 4 |

## cores = 4, n = 10000, insert1 (8000 statements, 8 sessions, table overflow 0)

| kind | site | size | thread name | threads | allocs | / stmt | freed same thread | freed other thread | stacks |
|---|---|---|---|---|---|---|---|---|---|
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 4 | 16,000 | 2.000 | 16000 | 0 | 8 |
| other | `kds::catalog::Schema::FindColumn (schema.cpp:52) <- __libcpp_operator_new` | 2 B | kds_alloc_censu | 4 | 16,000 | 2.000 | 16000 | 0 | 8 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 10 B | kds_alloc_censu | 4 | 12,800 | 1.600 | 12800 | 0 | 4 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 4 | 9,994 | 1.249 | 9705 | 289 | 8 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:736) <- __libcpp_operator_new` | 312 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 7985 | 15 | 4 |
| other | `kds::server::NormalizeInsertRows (command_dispatcher.cpp:8079) <- __libcpp_operator_new` | 240 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::txn::TransactionManager::Begin (manager.cpp:146) <- make_unique` | 168 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::TcpServer::SubmitStatement (tcp_server.cpp:840) <- std::__ndk1::unique_ptr std::__ndk1::make_unique[abi:ne210000]` | 160 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::parser::AstValue* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 160 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::catalog::LogCatRow (catalog.cpp:283) <- __libcpp_operator_new` | 128 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::parser::AstValue* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::txn::TrailEntry* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::parser::IndexColumnRef* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:650) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 7977 | 15 | 4 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:719) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 7985 | 15 | 4 |
| other | `kds::server::KwpSession::OnExecute (kwp_session.cpp:829) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 7977 | 15 | 4 |
| other | `kds::server::NormalizeInsertRows (command_dispatcher.cpp:8079) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::CommandDispatcher::InsertOneRow::$_4::operator (command_dispatcher.cpp:11288) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::CommandDispatcher::InsertParsed (command_dispatcher.cpp:10532) <- (shared library)` | 48 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::KwpSession::OnStatementComplete (kwp_session.cpp:924) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::parser::Parser::ParseDeclaredColumnList (parser.cpp:2095) <- (shared library)` | 48 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::txn::UndoLog::LogUndoWrite (undo_log.cpp:55) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::parser::Parser::ParseDeclaredColumnList (parser.cpp:2125) <- (shared library)` | 48 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::storage::PageRef* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 15 |
| other | `kds::txn::InstanceVisibility::PublishCommit (instance_visibility.cpp:340) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 2038 | 3115 | 4 |
| other | `kds::parser::IndexColumnRef* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::txn::UndoLog::LogUndoWrite (undo_log.cpp:52) <- __libcpp_operator_new` | 28 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::parser::Parser::ParseInsert (parser.cpp:2751) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::NormalizeInsertRows (command_dispatcher.cpp:8079) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::EncodeRow (row_codec.cpp:981) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 9 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::ReadBorrow::Position (read_borrow.hpp:119) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:688) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 4 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::KwpSession::SendReady (kwp_session.cpp:441) <- __libcpp_operator_new` | 1 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::CommandDispatcher::LogInsert (command_dispatcher.cpp:9329) <- __libcpp_operator_new` | 44 B | kds_alloc_censu | 4 | 7,945 | 0.993 | 7945 | 0 | 8 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 58 B | kds_alloc_censu | 4 | 7,200 | 0.900 | 7200 | 0 | 4 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 7 B | kds_alloc_censu | 4 | 6,400 | 0.800 | 6400 | 0 | 8 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 94 B | kds_alloc_censu | 4 | 4,322 | 0.540 | 4322 | 0 | 8 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 63 B | kds_alloc_censu | 4 | 4,322 | 0.540 | 4322 | 0 | 8 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 47 B | kds_alloc_censu | 4 | 4,322 | 0.540 | 4322 | 0 | 8 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 11 B | kds_alloc_censu | 4 | 3,200 | 0.400 | 3200 | 0 | 4 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 96 B | kds_alloc_censu | 4 | 3,182 | 0.398 | 3182 | 0 | 8 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 4 | 3,182 | 0.398 | 3182 | 0 | 8 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 3,182 | 0.398 | 3182 | 0 | 8 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 4 | 1,994 | 0.249 | 506 | 1488 | 8 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 1,600 | 0.200 | 1600 | 0 | 8 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 160 B | kds_alloc_censu | 4 | 1,577 | 0.197 | 242 | 1335 | 8 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 320 B | kds_alloc_censu | 4 | 1,384 | 0.173 | 379 | 1005 | 8 |
| other | `kds::wal::FileLogDevice::SyncTimed (file_log_device.cpp:767) <- __libcpp_operator_new` | 16 B | kds-wal-writer | 1 | 1,105 | 0.138 | 1105 | 0 | 1 |
| other | `kds::btree::CollectKeyed (btree.cpp:769) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 3 | 996 | 0.124 | 996 | 0 | 3 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 4 | 720 | 0.090 | 720 | 0 | 4 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 92 B | kds_alloc_censu | 4 | 496 | 0.062 | 496 | 0 | 8 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 62 B | kds_alloc_censu | 4 | 496 | 0.062 | 496 | 0 | 8 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 46 B | kds_alloc_censu | 4 | 496 | 0.062 | 496 | 0 | 8 |

## cores = 4, n = 10000, named (8000 statements, 8 sessions, table overflow 0)

| kind | site | size | thread name | threads | allocs | / stmt | freed same thread | freed other thread | stacks |
|---|---|---|---|---|---|---|---|---|---|
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 4 | 16,000 | 2.000 | 16000 | 0 | 8 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 10 B | kds_alloc_censu | 4 | 12,800 | 1.600 | 12800 | 0 | 4 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 4 | 10,598 | 1.325 | 10276 | 322 | 8 |
| other | `kds::parser::AstValue* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 320 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:736) <- __libcpp_operator_new` | 312 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 7989 | 11 | 4 |
| other | `kds::txn::TransactionManager::Begin (manager.cpp:146) <- make_unique` | 168 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::CommandDispatcher::InsertOneRow (command_dispatcher.cpp:11137) <- __libcpp_operator_new` | 160 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::TcpServer::SubmitStatement (tcp_server.cpp:840) <- std::__ndk1::unique_ptr std::__ndk1::make_unique[abi:ne210000]` | 160 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::parser::AstValue* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 160 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::parser::AstValue* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::txn::TrailEntry* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:650) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 7981 | 11 | 4 |
| other | `kds::server::KwpSession::OnStatementComplete (kwp_session.cpp:924) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::CommandDispatcher::InsertOneRow::$_4::operator (command_dispatcher.cpp:11288) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::KwpSession::OnExecute (kwp_session.cpp:829) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 7981 | 11 | 4 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:719) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 7989 | 11 | 4 |
| other | `kds::txn::UndoLog::LogUndoWrite (undo_log.cpp:55) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::storage::PageRef* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 11 |
| other | `kds::txn::InstanceVisibility::PublishCommit (instance_visibility.cpp:340) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 571 | 3864 | 4 |
| other | `kds::txn::UndoLog::LogUndoWrite (undo_log.cpp:52) <- __libcpp_operator_new` | 28 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::parser::Parser::ParseInsert (parser.cpp:2751) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::EncodeRow (row_codec.cpp:981) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 9 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::ReadBorrow::Position (read_borrow.hpp:119) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:688) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 4 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::KwpSession::SendReady (kwp_session.cpp:441) <- __libcpp_operator_new` | 1 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::CommandDispatcher::InsertParsed (command_dispatcher.cpp:10532) <- (shared library)` | 48 B | kds_alloc_censu | 4 | 7,996 | 1.000 | 7996 | 0 | 8 |
| other | `kds::server::CommandDispatcher::LogInsert (command_dispatcher.cpp:9329) <- __libcpp_operator_new` | 44 B | kds_alloc_censu | 4 | 7,996 | 1.000 | 7996 | 0 | 8 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 7 B | kds_alloc_censu | 4 | 6,400 | 0.800 | 6400 | 0 | 8 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 52 B | kds_alloc_censu | 4 | 4,006 | 0.501 | 4006 | 0 | 4 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 94 B | kds_alloc_censu | 4 | 3,610 | 0.451 | 3610 | 0 | 8 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 63 B | kds_alloc_censu | 4 | 3,610 | 0.451 | 3610 | 0 | 8 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 47 B | kds_alloc_censu | 4 | 3,610 | 0.451 | 3610 | 0 | 8 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 51 B | kds_alloc_censu | 4 | 3,582 | 0.448 | 3582 | 0 | 4 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 11 B | kds_alloc_censu | 4 | 3,200 | 0.400 | 3200 | 0 | 4 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 92 B | kds_alloc_censu | 4 | 2,919 | 0.365 | 2919 | 0 | 8 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 62 B | kds_alloc_censu | 4 | 2,919 | 0.365 | 2919 | 0 | 8 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 46 B | kds_alloc_censu | 4 | 2,919 | 0.365 | 2919 | 0 | 8 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 4 | 2,598 | 0.325 | 824 | 1774 | 8 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 160 B | kds_alloc_censu | 4 | 1,852 | 0.232 | 425 | 1427 | 8 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 1,600 | 0.200 | 1600 | 0 | 7 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 320 B | kds_alloc_censu | 4 | 1,299 | 0.162 | 472 | 827 | 8 |
| other | `kds::wal::FileLogDevice::SyncTimed (file_log_device.cpp:767) <- __libcpp_operator_new` | 16 B | kds-wal-writer | 1 | 1,075 | 0.134 | 1074 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 96 B | kds_alloc_censu | 4 | 859 | 0.107 | 859 | 0 | 8 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 4 | 859 | 0.107 | 859 | 0 | 8 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 859 | 0.107 | 859 | 0 | 8 |
| other | `kds::btree::CollectKeyed (btree.cpp:769) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 3 | 664 | 0.083 | 664 | 0 | 3 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 90 B | kds_alloc_censu | 4 | 550 | 0.069 | 550 | 0 | 8 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 61 B | kds_alloc_censu | 4 | 550 | 0.069 | 550 | 0 | 8 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 45 B | kds_alloc_censu | 4 | 550 | 0.069 | 550 | 0 | 8 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 50 B | kds_alloc_censu | 4 | 371 | 0.046 | 371 | 0 | 4 |
| other | `kds::storage::DevicePageStore::WriteBack (device_page_store.cpp:2359) <- __libcpp_operator_new` | 128 B | kds_alloc_censu | 3 | 230 | 0.029 | 230 | 0 | 3 |
| other | `kds::storage::DevicePageStore::WriteBack (device_page_store.cpp:2242) <- __libcpp_operator_new` | 8,192 B | kds_alloc_censu | 3 | 161 | 0.020 | 161 | 0 | 3 |

## cores = 4, n = 10000, ixinsert (8000 statements, 8 sessions, table overflow 0)

| kind | site | size | thread name | threads | allocs | / stmt | freed same thread | freed other thread | stacks |
|---|---|---|---|---|---|---|---|---|---|
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 4 | 16,000 | 2.000 | 16000 | 0 | 8 |
| other | `kds::storage::PageRef* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 4 | 16,000 | 2.000 | 16000 | 0 | 24 |
| other | `kds::catalog::Schema::FindColumn (schema.cpp:52) <- __libcpp_operator_new` | 2 B | kds_alloc_censu | 4 | 16,000 | 2.000 | 16000 | 0 | 8 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 10 B | kds_alloc_censu | 4 | 12,800 | 1.600 | 12800 | 0 | 4 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 4 | 9,713 | 1.214 | 9521 | 192 | 8 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:736) <- __libcpp_operator_new` | 312 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 7985 | 15 | 4 |
| other | `kds::server::NormalizeInsertRows (command_dispatcher.cpp:8079) <- __libcpp_operator_new` | 240 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::txn::TransactionManager::Begin (manager.cpp:146) <- make_unique` | 168 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::TcpServer::SubmitStatement (tcp_server.cpp:840) <- std::__ndk1::unique_ptr std::__ndk1::make_unique[abi:ne210000]` | 160 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::parser::AstValue* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 160 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::catalog::LogCatRow (catalog.cpp:283) <- __libcpp_operator_new` | 128 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::parser::AstValue* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::txn::TrailEntry* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::parser::IndexColumnRef* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 59 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:650) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 7977 | 15 | 4 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:719) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 7985 | 15 | 4 |
| other | `kds::server::KwpSession::OnExecute (kwp_session.cpp:829) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 7977 | 15 | 4 |
| other | `kds::server::NormalizeInsertRows (command_dispatcher.cpp:8079) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::CommandDispatcher::InsertOneRow::$_4::operator (command_dispatcher.cpp:11288) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::CommandDispatcher::InsertParsed (command_dispatcher.cpp:10532) <- (shared library)` | 48 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::KwpSession::OnStatementComplete (kwp_session.cpp:924) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::parser::Parser::ParseDeclaredColumnList (parser.cpp:2095) <- (shared library)` | 48 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::txn::UndoLog::LogUndoWrite (undo_log.cpp:55) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::parser::Parser::ParseDeclaredColumnList (parser.cpp:2125) <- (shared library)` | 48 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::txn::InstanceVisibility::PublishCommit (instance_visibility.cpp:340) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 2296 | 4606 | 4 |
| other | `kds::parser::IndexColumnRef* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::txn::UndoLog::LogUndoWrite (undo_log.cpp:52) <- __libcpp_operator_new` | 28 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::parser::Parser::ParseInsert (parser.cpp:2751) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::NormalizeInsertRows (command_dispatcher.cpp:8079) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::EncodeRow (row_codec.cpp:981) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::AppendIndexEntry (index_maintain.cpp:255) <- __libcpp_operator_new` | 17 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 9 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::ReadBorrow::Position (read_borrow.hpp:119) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:688) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 4 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::KwpSession::SendReady (kwp_session.cpp:441) <- __libcpp_operator_new` | 1 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::CommandDispatcher::LogIndexWrite (command_dispatcher.cpp:9185) <- __libcpp_operator_new` | 21 B | kds_alloc_censu | 4 | 7,978 | 0.997 | 7978 | 0 | 4 |
| other | `kds::server::CommandDispatcher::LogInsert (command_dispatcher.cpp:9329) <- __libcpp_operator_new` | 44 B | kds_alloc_censu | 4 | 7,944 | 0.993 | 7944 | 0 | 8 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 7 B | kds_alloc_censu | 4 | 6,400 | 0.800 | 6400 | 0 | 8 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 96 B | kds_alloc_censu | 4 | 4,323 | 0.540 | 4323 | 0 | 8 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 4 | 4,323 | 0.540 | 4323 | 0 | 8 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 4,323 | 0.540 | 4323 | 0 | 8 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 11 B | kds_alloc_censu | 4 | 3,200 | 0.400 | 3200 | 0 | 4 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 98 B | kds_alloc_censu | 4 | 3,183 | 0.398 | 3183 | 0 | 8 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 65 B | kds_alloc_censu | 4 | 3,183 | 0.398 | 3183 | 0 | 8 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 49 B | kds_alloc_censu | 4 | 3,183 | 0.398 | 3183 | 0 | 8 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 4 | 1,713 | 0.214 | 354 | 1359 | 8 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 1,600 | 0.200 | 1600 | 0 | 4 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 160 B | kds_alloc_censu | 4 | 1,408 | 0.176 | 214 | 1194 | 8 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 320 B | kds_alloc_censu | 4 | 1,156 | 0.144 | 361 | 795 | 8 |
| other | `kds::wal::FileLogDevice::SyncTimed (file_log_device.cpp:767) <- __libcpp_operator_new` | 16 B | kds-wal-writer | 1 | 1,130 | 0.141 | 1130 | 0 | 1 |
| other | `kds::btree::CollectKeyed (btree.cpp:769) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 4 | 830 | 0.104 | 830 | 0 | 4 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 94 B | kds_alloc_censu | 4 | 494 | 0.062 | 494 | 0 | 7 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 63 B | kds_alloc_censu | 4 | 494 | 0.062 | 494 | 0 | 7 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 47 B | kds_alloc_censu | 4 | 494 | 0.062 | 494 | 0 | 7 |
| other | `kds::storage::DevicePageStore::WriteBack (device_page_store.cpp:2359) <- __libcpp_operator_new` | 128 B | kds_alloc_censu | 4 | 211 | 0.026 | 211 | 0 | 4 |

## cores = 4, n = 10000, update1 (8000 statements, 8 sessions, table overflow 0)

| kind | site | size | thread name | threads | allocs | / stmt | freed same thread | freed other thread | stacks |
|---|---|---|---|---|---|---|---|---|---|
| other | `kds::catalog::Schema::FindColumn (schema.cpp:52) <- __libcpp_operator_new` | 2 B | kds_alloc_censu | 4 | 32,000 | 4.000 | 32000 | 0 | 24 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 4 | 16,000 | 2.000 | 16000 | 0 | 8 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 10 B | kds_alloc_censu | 4 | 12,800 | 1.600 | 12800 | 0 | 4 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 4 | 9,124 | 1.141 | 8252 | 872 | 8 |
| other | `kds::parser::Condition* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 456 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:736) <- __libcpp_operator_new` | 312 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 7981 | 19 | 4 |
| other | `kds::server::CommandDispatcher::UpdateParsed (command_dispatcher.cpp:16820) <- __libcpp_operator_new` | 240 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::CommandDispatcher::WriteWalk::WriteWalk (command_dispatcher.cpp:15902) <- __libcpp_operator_new` | 240 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::txn::TransactionManager::Begin (manager.cpp:146) <- make_unique` | 168 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::TcpServer::SubmitStatement (tcp_server.cpp:840) <- std::__ndk1::unique_ptr std::__ndk1::make_unique[abi:ne210000]` | 160 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::parser::Assignment* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 128 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::exec::StepPredicate* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 120 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::exec::CompileAssignments (step_compiler.cpp:2700) <- __libcpp_operator_new` | 104 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::CommandDispatcher::UpdateParsed (command_dispatcher.cpp:16783) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::txn::UndoLog::LogUndoWrite (undo_log.cpp:55) <- __libcpp_operator_new` | 72 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::exec::OneRelationScope (step_compiler.cpp:2796) <- __libcpp_operator_new` | 72 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::txn::TrailEntry* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::txn::UndoLog::LogUndoWrite (undo_log.cpp:52) <- __libcpp_operator_new` | 52 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::CommandDispatcher::UpdateParsed::$_6::operator (command_dispatcher.cpp:17156) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::CommandDispatcher::UpdateParsed::$_6::operator (command_dispatcher.cpp:17289) <- __libcpp_operator_new` | 44 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::txn::InstanceVisibility::PublishCommit (instance_visibility.cpp:340) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 2676 | 4537 | 4 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 29 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 26 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::CommandDispatcher::WriteWalk::Judge (command_dispatcher.cpp:15965) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::exec::EncodeAssigned (row_codec.cpp:1032) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::txn::TransactionManager::NoteOverwrite (manager.cpp:241) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::CommandDispatcher::UpdateParsed (command_dispatcher.cpp:16784) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 13 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 9 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::ReadBorrow::Position (read_borrow.hpp:119) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:688) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::exec::ChainFrame::Open (chain_frame.hpp:48) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::CompileAssignments (step_compiler.cpp:2717) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::CommandDispatcher::WriteWalk::WriteWalk (command_dispatcher.cpp:15901) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 4 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::KwpSession::SendReady (kwp_session.cpp:441) <- __libcpp_operator_new` | 1 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:650) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 4 | 7,990 | 0.999 | 7963 | 19 | 4 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:719) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 4 | 7,990 | 0.999 | 7971 | 19 | 4 |
| other | `kds::server::KwpSession::OnExecute (kwp_session.cpp:829) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 4 | 7,990 | 0.999 | 7963 | 19 | 4 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 7 B | kds_alloc_censu | 4 | 6,400 | 0.800 | 6400 | 0 | 8 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 4 | 3,598 | 0.450 | 3598 | 0 | 4 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 57 B | kds_alloc_censu | 4 | 3,593 | 0.449 | 3593 | 0 | 4 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 11 B | kds_alloc_censu | 4 | 3,200 | 0.400 | 3200 | 0 | 4 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 1,600 | 0.200 | 1600 | 0 | 4 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 4 | 1,124 | 0.141 | 171 | 953 | 8 |
| other | `kds::wal::FileLogDevice::SyncTimed (file_log_device.cpp:767) <- __libcpp_operator_new` | 16 B | kds-wal-writer | 1 | 1,005 | 0.126 | 1005 | 0 | 1 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 160 B | kds_alloc_censu | 4 | 997 | 0.125 | 123 | 874 | 8 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 320 B | kds_alloc_censu | 4 | 769 | 0.096 | 179 | 590 | 8 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 55 B | kds_alloc_censu | 4 | 706 | 0.088 | 706 | 0 | 4 |
| other | `kds::storage::DevicePageStore::WriteBack (device_page_store.cpp:2359) <- __libcpp_operator_new` | 128 B | kds_alloc_censu | 3 | 218 | 0.027 | 218 | 0 | 3 |
| other | `kds::storage::DevicePageStore::WriteBack (device_page_store.cpp:2242) <- __libcpp_operator_new` | 8,192 B | kds_alloc_censu | 3 | 167 | 0.021 | 167 | 0 | 3 |

## cores = 4, n = 10000, named_point (8000 statements, 8 sessions, table overflow 0)

| kind | site | size | thread name | threads | allocs | / stmt | freed same thread | freed other thread | stacks |
|---|---|---|---|---|---|---|---|---|---|
| frame | `kds::server::CommandDispatcher::DispatchAsync [cache miss, block]` | 1,680 B | kds_alloc_censu | 1 | 1 | 0.000 | 0 | 0 | 1 |
| other | `kds::exec::ChainRunner::Run (step_vm.cpp:302) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 16,000 | 2.000 | 16000 | 0 | 16 |
| other | `kds::server::CommandDispatcher::HandleSelect (command_dispatcher.cpp:13380) <- __libcpp_operator_new` | 2,448 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::parser::SelectStmt::SelectStmt (ast.hpp:782) <- __libcpp_operator_new` | 456 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:736) <- __libcpp_operator_new` | 312 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 7964 | 36 | 4 |
| other | `kds::exec::ChainRunner::Run (step_vm.cpp:303) <- __libcpp_operator_new` | 240 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::parser::Bind (kept_parse.cpp:256) <- __libcpp_operator_new` | 176 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 7964 | 36 | 4 |
| other | `kds::server::TcpServer::SubmitStatement (tcp_server.cpp:840) <- std::__ndk1::unique_ptr std::__ndk1::make_unique[abi:ne210000]` | 160 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::Step::Step (step_chain.hpp:677) <- __libcpp_operator_new` | 120 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 7964 | 28 | 8 |
| other | `kds::server::DescribeFields (command_dispatcher.cpp:9602) <- __libcpp_operator_new` | 120 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:714) <- __libcpp_operator_new` | 88 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 7964 | 36 | 4 |
| other | `kds::exec::ScanKernelTerm* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:153) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:714) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 7964 | 36 | 4 |
| other | `kds::server::WireResultSink::EncodeProjectedRow (kwp_session.cpp:302) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 46 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::WireResultSink::Seal (kwp_session.cpp:359) <- __libcpp_operator_new` | 38 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::WireResultSink::Emit (kwp_session.cpp:350) <- __libcpp_operator_new` | 36 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::WireResultSink::EncodeProjectedRow (kwp_session.cpp:292) <- __libcpp_operator_new` | 36 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::wire::DecodeBindParams (row_codec.cpp:486) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:153) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:714) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::WireResultSink::Batch* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::ChainRunner::AcceptTupleAt (step_vm.cpp:3205) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 26 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::parser::Bind (kept_parse.cpp:275) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 7964 | 36 | 4 |
| other | `kds::exec::ChainRunner::AcceptTupleAt (step_vm.cpp:3120) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::parser::Bind (kept_parse.cpp:258) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 7964 | 36 | 4 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 20 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::DescribeStar (command_dispatcher.cpp:9650) <- __libcpp_operator_new` | 18 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:150) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::DescribeStar (command_dispatcher.cpp:9652) <- __libcpp_operator_new` | 12 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::DescribeStar (command_dispatcher.cpp:9651) <- __libcpp_operator_new` | 12 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 10 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 9 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:149) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::ChainFrame::Open (chain_frame.hpp:48) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::ReadBorrow::Position (read_borrow.hpp:119) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::parser::KeptParse::Fill (kept_parse.cpp:242) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 4 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:148) <- __libcpp_operator_new` | 4 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:146) <- __libcpp_operator_new` | 2 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::Step::Step (step_chain.hpp:677) <- __libcpp_operator_new` | 2 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 7964 | 28 | 8 |
| other | `kds::server::KwpSession::SendReady (kwp_session.cpp:441) <- __libcpp_operator_new` | 1 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:146) <- __libcpp_operator_new` | 1 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::parser::Bind (kept_parse.cpp:260) <- __libcpp_operator_new` | 1 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:718) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 4 | 7,966 | 0.996 | 7930 | 36 | 4 |
| other | `kds::server::KwpSession::OnExecute (kwp_session.cpp:829) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 4 | 7,966 | 0.996 | 7922 | 36 | 4 |
| other | `kds::exec::StepChain::StepChain (step_chain.hpp:1080) <- __libcpp_operator_new` | 704 B | kds_alloc_censu | 4 | 7,964 | 0.996 | 7964 | 0 | 8 |
| other | `kds::exec::StepChain::StepChain (step_chain.hpp:1080) <- __libcpp_operator_new` | 72 B | kds_alloc_censu | 4 | 7,964 | 0.996 | 7964 | 0 | 8 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 52 B | kds_alloc_censu | 4 | 6,400 | 0.800 | 6400 | 0 | 4 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 10 B | kds_alloc_censu | 4 | 6,400 | 0.800 | 6400 | 0 | 4 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 7 B | kds_alloc_censu | 4 | 6,400 | 0.800 | 6400 | 0 | 8 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 4 | 2,837 | 0.355 | 952 | 1885 | 4 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 4 | 1,885 | 0.236 | 421 | 1464 | 4 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 53 B | kds_alloc_censu | 4 | 1,600 | 0.200 | 1600 | 0 | 4 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 11 B | kds_alloc_censu | 4 | 1,600 | 0.200 | 1600 | 0 | 4 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 1,600 | 0.200 | 1600 | 0 | 7 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 160 B | kds_alloc_censu | 4 | 1,070 | 0.134 | 445 | 625 | 4 |

## cores = 4, n = 10000, join_point (8000 statements, 8 sessions, table overflow 0)

| kind | site | size | thread name | threads | allocs | / stmt | freed same thread | freed other thread | stacks |
|---|---|---|---|---|---|---|---|---|---|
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
| other | `kds::server::CommandDispatcher::HandleSelect (command_dispatcher.cpp:13380) <- __libcpp_operator_new` | 2,448 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::CompileBound (step_compiler.cpp:3722) <- __libcpp_operator_new` | 2,112 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::exec::ChainRunner::Run (step_vm.cpp:303) <- __libcpp_operator_new` | 640 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::parser::JoinClause* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 528 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::StepPredicate* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 480 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::parser::Condition* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 456 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:736) <- __libcpp_operator_new` | 312 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 7983 | 17 | 4 |
| other | `kds::exec::CompileBlock (step_compiler.cpp:3096) <- __libcpp_operator_new` | 288 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::parser::SelectItem* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 288 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::parser::JoinClause* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 264 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::StepPredicate* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 240 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::exec::CompileBlock::$_2::operator (step_compiler.cpp:3147) <- __libcpp_operator_new` | 216 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::KwpSession::OnExecute (kwp_session.cpp:829) <- __libcpp_operator_new` | 192 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 7975 | 17 | 4 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:650) <- __libcpp_operator_new` | 192 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 7975 | 17 | 4 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:719) <- __libcpp_operator_new` | 192 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 7983 | 17 | 4 |
| other | `kds::parser::Parser::ParseSelect (parser.cpp:3616) <- __libcpp_operator_new` | 168 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::TcpServer::SubmitStatement (tcp_server.cpp:840) <- std::__ndk1::unique_ptr std::__ndk1::make_unique[abi:ne210000]` | 160 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 160 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::exec::CompileBlock (step_compiler.cpp:3096) <- __libcpp_operator_new` | 144 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::parser::SelectItem* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 144 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::ChainRunner::AcceptTupleAt (step_vm.cpp:3205) <- __libcpp_operator_new` | 128 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::DescribeFields (command_dispatcher.cpp:9602) <- __libcpp_operator_new` | 120 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2638) <- __libcpp_operator_new` | 96 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::exec::CompileBound (step_compiler.cpp:3808) <- __libcpp_operator_new` | 96 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:153) <- __libcpp_operator_new` | 88 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 73 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::CompileBlock (step_compiler.cpp:3096) <- __libcpp_operator_new` | 72 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::parser::SelectItem* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 72 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::ScanKernelTerm* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::exec::ChainRunner::AcceptTupleAt (step_vm.cpp:3205) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2638) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::exec::CompileBound (step_compiler.cpp:3808) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::WireResultSink::EncodeProjectedRow (kwp_session.cpp:302) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 46 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:153) <- __libcpp_operator_new` | 44 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::WireResultSink::Seal (kwp_session.cpp:359) <- __libcpp_operator_new` | 38 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::WireResultSink::Emit (kwp_session.cpp:350) <- __libcpp_operator_new` | 36 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::WireResultSink::EncodeProjectedRow (kwp_session.cpp:292) <- __libcpp_operator_new` | 36 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::exec::CompileBlock::$_2::operator (step_compiler.cpp:3155) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::ReadBorrow::Position (read_borrow.hpp:119) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::WireResultSink::Batch* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::parser::Parser::CheckDistinctBindings (parser.cpp:3436) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::CompileBlock (step_compiler.cpp:3057) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::ChainRunner::AcceptTupleAt (step_vm.cpp:3205) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 26 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2638) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::exec::ChainRunner::AcceptTupleAt (step_vm.cpp:3120) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::exec::CompileBlock (step_compiler.cpp:3171) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::CompileBlock (step_compiler.cpp:3169) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::CompileBound (step_compiler.cpp:3808) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::exec::ChainFrame::Open (chain_frame.hpp:48) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2637) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:150) <- __libcpp_operator_new` | 22 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 20 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::CompileBlock::$_2::operator (step_compiler.cpp:3155) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::CompileBlock (step_compiler.cpp:3057) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2640) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::parser::Parser::CheckDistinctBindings (parser.cpp:3436) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::ReadBorrow::Position (read_borrow.hpp:119) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2641) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2637) <- __libcpp_operator_new` | 12 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:149) <- __libcpp_operator_new` | 11 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 10 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 9 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2640) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::exec::CompileBlock::$_2::operator (step_compiler.cpp:3155) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:688) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::parser::Parser::CheckDistinctBindings (parser.cpp:3435) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2641) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::ReadBorrow::Position (read_borrow.hpp:119) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::exec::CompileBlock (step_compiler.cpp:3056) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2637) <- __libcpp_operator_new` | 6 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 4 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:148) <- __libcpp_operator_new` | 4 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2640) <- __libcpp_operator_new` | 4 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2641) <- __libcpp_operator_new` | 4 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:146) <- __libcpp_operator_new` | 2 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::KwpSession::SendReady (kwp_session.cpp:441) <- __libcpp_operator_new` | 1 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:146) <- __libcpp_operator_new` | 1 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 195 B | kds_alloc_censu | 4 | 7,163 | 0.895 | 7163 | 0 | 4 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 7 B | kds_alloc_censu | 4 | 6,400 | 0.800 | 6400 | 0 | 8 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 11 B | kds_alloc_censu | 4 | 3,200 | 0.400 | 3200 | 0 | 4 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 4 | 3,020 | 0.378 | 294 | 2726 | 4 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 4 | 2,726 | 0.341 | 319 | 2407 | 4 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 160 B | kds_alloc_censu | 4 | 2,343 | 0.293 | 845 | 1498 | 4 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 1,600 | 0.200 | 1600 | 0 | 4 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 194 B | kds_alloc_censu | 4 | 757 | 0.095 | 757 | 0 | 4 |

## cores = 4, n = 10000, range201 (8000 statements, 8 sessions, table overflow 0)

| kind | site | size | thread name | threads | allocs | / stmt | freed same thread | freed other thread | stacks |
|---|---|---|---|---|---|---|---|---|---|
| other | `kds::server::WireResultSink::EncodeProjectedRow (kwp_session.cpp:292) <- __libcpp_operator_new` | 36 B | kds_alloc_censu | 4 | 1,608,000 | 201.000 | 1608000 | 0 | 6 |
| other | `kds::exec::StepPredicate* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 240 B | kds_alloc_censu | 4 | 16,000 | 2.000 | 16000 | 0 | 8 |
| other | `kds::exec::StepPredicate* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 120 B | kds_alloc_censu | 4 | 16,000 | 2.000 | 16000 | 0 | 8 |
| other | `kds::exec::ChainRunner::Run (step_vm.cpp:302) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 16,000 | 2.000 | 16000 | 0 | 12 |
| other | `kds::catalog::Schema::FindColumn (schema.cpp:52) <- __libcpp_operator_new` | 2 B | kds_alloc_censu | 4 | 16,000 | 2.000 | 16000 | 0 | 4 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 10 B | kds_alloc_censu | 4 | 12,800 | 1.600 | 12800 | 0 | 4 |
| other | `kds::server::WireResultSink::Emit (kwp_session.cpp:350) <- __libcpp_operator_new` | 9,216 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 6 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 7,246 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 6 |
| other | `kds::server::WireResultSink::Seal (kwp_session.cpp:359) <- __libcpp_operator_new` | 7,238 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 6 |
| other | `kds::server::WireResultSink::Emit (kwp_session.cpp:350) <- __libcpp_operator_new` | 4,608 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 6 |
| other | `kds::server::CommandDispatcher::HandleSelect (command_dispatcher.cpp:13380) <- __libcpp_operator_new` | 2,448 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 6 |
| other | `kds::server::WireResultSink::Emit (kwp_session.cpp:350) <- __libcpp_operator_new` | 2,304 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 6 |
| other | `kds::server::WireResultSink::Emit (kwp_session.cpp:350) <- __libcpp_operator_new` | 1,152 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 6 |
| other | `kds::parser::BoolExpr* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 976 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::parser::Condition* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 912 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::exec::CompileBound (step_compiler.cpp:3722) <- __libcpp_operator_new` | 704 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::WireResultSink::Emit (kwp_session.cpp:350) <- __libcpp_operator_new` | 576 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 6 |
| other | `kds::parser::BoolExpr* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 488 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::parser::Condition* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 456 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:736) <- __libcpp_operator_new` | 312 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 7995 | 5 | 4 |
| other | `kds::server::WireResultSink::Emit (kwp_session.cpp:350) <- __libcpp_operator_new` | 288 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 6 |
| other | `kds::exec::ChainRunner::Run (step_vm.cpp:303) <- __libcpp_operator_new` | 240 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 6 |
| other | `kds::server::TcpServer::SubmitStatement (tcp_server.cpp:840) <- std::__ndk1::unique_ptr std::__ndk1::make_unique[abi:ne210000]` | 160 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::WireResultSink::Emit (kwp_session.cpp:350) <- __libcpp_operator_new` | 144 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 6 |
| other | `kds::exec::ScanKernelTerm* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 128 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 6 |
| other | `kds::server::DescribeFields (command_dispatcher.cpp:9602) <- __libcpp_operator_new` | 120 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 6 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2646) <- __libcpp_operator_new` | 96 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::exec::CompileBlock (step_compiler.cpp:3096) <- __libcpp_operator_new` | 72 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 6 |
| other | `kds::server::WireResultSink::Emit (kwp_session.cpp:350) <- __libcpp_operator_new` | 72 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 6 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:153) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 6 |
| other | `kds::exec::ScanKernelTerm* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 6 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 6 |
| other | `kds::server::WireResultSink::EncodeProjectedRow (kwp_session.cpp:302) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 6 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2646) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::WireResultSink::Emit (kwp_session.cpp:350) <- __libcpp_operator_new` | 36 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 6 |
| other | `kds::exec::ChainRunner::AcceptTupleAt (step_vm.cpp:3205) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 6 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:153) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 6 |
| other | `kds::server::WireResultSink::Batch* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 6 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 26 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 6 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2646) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::exec::ChainRunner::AcceptTupleAt (step_vm.cpp:3120) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 6 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 20 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 6 |
| other | `kds::server::DescribeStar (command_dispatcher.cpp:9650) <- __libcpp_operator_new` | 18 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 6 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:150) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 6 |
| other | `kds::server::DescribeStar (command_dispatcher.cpp:9652) <- __libcpp_operator_new` | 12 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 6 |
| other | `kds::server::DescribeStar (command_dispatcher.cpp:9651) <- __libcpp_operator_new` | 12 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 6 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 10 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 6 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 9 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 6 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:149) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 6 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:688) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::parser::Parser::CheckDistinctBindings (parser.cpp:3435) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 6 |
| other | `kds::exec::ChainFrame::Open (chain_frame.hpp:48) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 6 |
| other | `kds::server::ReadBorrow::Position (read_borrow.hpp:119) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 6 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::exec::CompileBlock (step_compiler.cpp:3056) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 6 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 4 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 6 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:148) <- __libcpp_operator_new` | 4 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 6 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:146) <- __libcpp_operator_new` | 2 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 6 |
| other | `kds::exec::CompileBound (step_compiler.cpp:4256) <- __libcpp_operator_new` | 2 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 6 |
| other | `kds::server::KwpSession::SendReady (kwp_session.cpp:441) <- __libcpp_operator_new` | 1 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 6 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:146) <- __libcpp_operator_new` | 1 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 6 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 7 B | kds_alloc_censu | 4 | 6,400 | 0.800 | 6400 | 0 | 6 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:719) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 4 | 4,095 | 0.512 | 4093 | 2 | 4 |
| other | `kds::server::KwpSession::OnExecute (kwp_session.cpp:829) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 4 | 4,095 | 0.512 | 4088 | 2 | 4 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:650) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 4 | 4,095 | 0.512 | 4088 | 2 | 4 |
| other | `kds::server::KwpSession::OnExecute (kwp_session.cpp:829) <- __libcpp_operator_new` | 72 B | kds_alloc_censu | 4 | 3,905 | 0.488 | 3899 | 3 | 4 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:650) <- __libcpp_operator_new` | 72 B | kds_alloc_censu | 4 | 3,905 | 0.488 | 3899 | 3 | 4 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:719) <- __libcpp_operator_new` | 72 B | kds_alloc_censu | 4 | 3,905 | 0.488 | 3902 | 3 | 4 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 70 B | kds_alloc_censu | 4 | 3,905 | 0.488 | 3905 | 0 | 4 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 68 B | kds_alloc_censu | 4 | 3,523 | 0.440 | 3523 | 0 | 4 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 11 B | kds_alloc_censu | 4 | 3,200 | 0.400 | 3200 | 0 | 4 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 1,600 | 0.200 | 1600 | 0 | 4 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 4 | 328 | 0.041 | 187 | 141 | 4 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 66 B | kds_alloc_censu | 4 | 206 | 0.026 | 206 | 0 | 4 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 67 B | kds_alloc_censu | 4 | 169 | 0.021 | 169 | 0 | 4 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 69 B | kds_alloc_censu | 4 | 163 | 0.020 | 163 | 0 | 4 |

## cores = 4, n = 1000, update1_group (8000 statements, 8 sessions, table overflow 0)

| kind | site | size | thread name | threads | allocs | / stmt | freed same thread | freed other thread | stacks |
|---|---|---|---|---|---|---|---|---|---|
| frame | `kds::server::CommandDispatcher::DispatchAsync [cache miss, block]` | 1,680 B | kds_alloc_censu | 4 | 13 | 0.002 | 0 | 0 | 6 |
| frame | `ParkOnLog [cache miss, block]` | 400 B | kds_alloc_censu | 3 | 3 | 0.000 | 0 | 0 | 3 |
| frame | `CollectSliced [cache miss, block]` | 272 B | kds_alloc_censu | 3 | 3 | 0.000 | 0 | 0 | 3 |
| frame | `ParkOnDataSyncTicket [cache miss, block]` | 272 B | kds_alloc_censu | 3 | 3 | 0.000 | 0 | 0 | 3 |
| other | `kds::catalog::Schema::FindColumn (schema.cpp:52) <- __libcpp_operator_new` | 2 B | kds_alloc_censu | 4 | 32,000 | 4.000 | 32000 | 0 | 24 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 4 | 16,000 | 2.000 | 16000 | 0 | 8 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 10 B | kds_alloc_censu | 4 | 12,800 | 1.600 | 12800 | 0 | 4 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 4 | 9,281 | 1.160 | 8478 | 803 | 8 |
| other | `kds::parser::Condition* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 456 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:736) <- __libcpp_operator_new` | 312 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 7978 | 22 | 4 |
| other | `kds::server::CommandDispatcher::UpdateParsed (command_dispatcher.cpp:16820) <- __libcpp_operator_new` | 240 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::CommandDispatcher::WriteWalk::WriteWalk (command_dispatcher.cpp:15902) <- __libcpp_operator_new` | 240 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::txn::TransactionManager::Begin (manager.cpp:146) <- make_unique` | 168 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::TcpServer::SubmitStatement (tcp_server.cpp:840) <- std::__ndk1::unique_ptr std::__ndk1::make_unique[abi:ne210000]` | 160 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::parser::Assignment* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 128 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::exec::StepPredicate* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 120 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::exec::CompileAssignments (step_compiler.cpp:2700) <- __libcpp_operator_new` | 104 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::CommandDispatcher::UpdateParsed (command_dispatcher.cpp:16783) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::txn::UndoLog::LogUndoWrite (undo_log.cpp:55) <- __libcpp_operator_new` | 72 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::exec::OneRelationScope (step_compiler.cpp:2796) <- __libcpp_operator_new` | 72 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::txn::TrailEntry* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::txn::UndoLog::LogUndoWrite (undo_log.cpp:52) <- __libcpp_operator_new` | 52 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::KwpSession::OnExecute (kwp_session.cpp:829) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 7970 | 22 | 4 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:650) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 7970 | 22 | 4 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:719) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 7978 | 22 | 4 |
| other | `kds::server::CommandDispatcher::UpdateParsed::$_6::operator (command_dispatcher.cpp:17156) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::CommandDispatcher::UpdateParsed::$_6::operator (command_dispatcher.cpp:17289) <- __libcpp_operator_new` | 44 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::txn::InstanceVisibility::PublishCommit (instance_visibility.cpp:340) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 1846 | 4250 | 4 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 29 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 26 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::txn::TransactionManager::NoteOverwrite (manager.cpp:241) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::CommandDispatcher::WriteWalk::Judge (command_dispatcher.cpp:15965) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::exec::EncodeAssigned (row_codec.cpp:1032) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::CommandDispatcher::UpdateParsed (command_dispatcher.cpp:16784) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 13 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 9 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::ReadBorrow::Position (read_borrow.hpp:119) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:688) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::exec::ChainFrame::Open (chain_frame.hpp:48) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::exec::CompileAssignments (step_compiler.cpp:2717) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::CommandDispatcher::WriteWalk::WriteWalk (command_dispatcher.cpp:15901) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 4 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::KwpSession::SendReady (kwp_session.cpp:441) <- __libcpp_operator_new` | 1 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wal::FileLogDevice::SyncTimed (file_log_device.cpp:767) <- __libcpp_operator_new` | 16 B | kds-wal-writer | 1 | 7,607 | 0.951 | 7607 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 7 B | kds_alloc_censu | 4 | 6,400 | 0.800 | 6400 | 0 | 8 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 50 B | kds_alloc_censu | 4 | 3,601 | 0.450 | 3601 | 0 | 4 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 51 B | kds_alloc_censu | 4 | 3,594 | 0.449 | 3594 | 0 | 4 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 11 B | kds_alloc_censu | 4 | 3,200 | 0.400 | 3200 | 0 | 4 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 1,600 | 0.200 | 1600 | 0 | 8 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 4 | 1,281 | 0.160 | 423 | 858 | 8 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 160 B | kds_alloc_censu | 4 | 926 | 0.116 | 146 | 780 | 8 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 49 B | kds_alloc_censu | 4 | 703 | 0.088 | 703 | 0 | 4 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 320 B | kds_alloc_censu | 4 | 700 | 0.087 | 181 | 519 | 8 |
