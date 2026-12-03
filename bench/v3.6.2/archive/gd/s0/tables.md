Run started 2026-12-02 16:47:11 UTC, 641.4 s; K = 1000 statements a session, warm-up 200.

## Per statement, by shape

Every site of a window, listed below or not.

| cores | rows | shape | statements | frames a statement | other allocations a statement | all a statement | frame bytes a statement | all bytes a statement | bytes a statement at listed sites | frees on another thread | of them frames | frames not freed in the window |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| 1 | - | idle 2.0 s | 0 | 0 frames in all | 2 allocations in all | 2 in all | - | - | - | 0 frees | 0 frames | 0 frames |
| 1 | 1,000 | `point` | 1,000 | 6.01 frames | 59.05 allocations | 65.07 allocations | 4,173 B | 18,211 B | 10,122 B | 0 frees | 0 frames | 0 frames |
| 1 | 1,000 | `insert1` | 1,000 | 2.00 frames | 49.29 allocations | 51.29 allocations | 1,888 B | 5,255 B | 4,673 B | 0 frees | 0 frames | 0 frames |
| 1 | 1,000 | `named` | 800 | 2.10 frames | 42.12 allocations | 44.22 allocations | 1,918 B | 9,409 B | 4,535 B | 0 frees | 0 frames | 0 frames |
| 1 | 1,000 | `ixinsert` | 1,000 | 2.08 frames | 52.54 allocations | 54.62 allocations | 1,912 B | 9,105 B | 4,773 B | 0 frees | 0 frames | 0 frames |
| 1 | 1,000 | `update1` | 1,000 | 2.00 frames | 51.28 allocations | 53.28 allocations | 1,888 B | 5,602 B | 5,094 B | 0 frees | 0 frames | 0 frames |
| 1 | 1,000 | `named_point` | 1,000 | 6.01 frames | 57.06 allocations | 63.07 allocations | 4,173 B | 14,002 B | 10,187 B | 0 frees | 0 frames | 0 frames |
| 1 | 1,000 | `join_point` | 1,000 | 8.02 frames | 120.05 allocations | 128.06 allocations | 4,541 B | 21,283 B | 17,306 B | 0 frees | 0 frames | 0 frames |
| 1 | 1,000 | `range201` | 1,000 | 8.04 frames | 274.10 allocations | 282.14 allocations | 4,965 B | 65,190 B | 53,918 B | 0 frees | 0 frames | 0 frames |
| 1 | 10,000 | `point` | 1,000 | 6.02 frames | 59.07 allocations | 65.09 allocations | 4,173 B | 14,389 B | 10,124 B | 0 frees | 0 frames | 0 frames |
| 1 | 10,000 | `insert1` | 1,000 | 2.08 frames | 49.49 allocations | 51.57 allocations | 1,913 B | 9,120 B | 4,708 B | 0 frees | 0 frames | 0 frames |
| 1 | 10,000 | `named` | 1,000 | 2.00 frames | 41.74 allocations | 43.74 allocations | 1,888 B | 4,884 B | 4,500 B | 0 frees | 0 frames | 0 frames |
| 1 | 10,000 | `ixinsert` | 1,000 | 2.09 frames | 52.60 allocations | 54.69 allocations | 1,914 B | 10,508 B | 6,556 B | 0 frees | 0 frames | 0 frames |
| 1 | 10,000 | `update1` | 1,000 | 2.08 frames | 51.48 allocations | 53.56 allocations | 1,913 B | 9,390 B | 5,128 B | 0 frees | 0 frames | 0 frames |
| 1 | 10,000 | `named_point` | 1,000 | 6.00 frames | 57.00 allocations | 63.00 allocations | 4,168 B | 10,576 B | 10,195 B | 0 frees | 0 frames | 0 frames |
| 1 | 10,000 | `join_point` | 1,000 | 8.01 frames | 120.03 allocations | 128.04 allocations | 4,540 B | 21,112 B | 17,315 B | 0 frees | 0 frames | 0 frames |
| 1 | 10,000 | `range201` | 1,000 | 8.03 frames | 274.10 allocations | 282.13 allocations | 4,961 B | 62,377 B | 53,931 B | 0 frees | 0 frames | 0 frames |
| 1 | 1,000 | `update1_group` | 1,000 | 2.00 frames | 52.01 allocations | 54.01 allocations | 1,888 B | 9,786 B | 5,079 B | 0 frees | 0 frames | 0 frames |
| 4 | - | idle 2.0 s | 0 | 0 frames in all | 2 allocations in all | 2 in all | - | - | - | 0 frees | 0 frames | 0 frames |
| 4 | 1,000 | `point` | 8,000 | 6.01 frames | 58.60 allocations | 64.61 allocations | 4,173 B | 14,653 B | 10,122 B | 2,872 frees | 0 frames | 0 frames |
| 4 | 1,000 | `insert1` | 8,000 | 2.03 frames | 48.41 allocations | 50.44 allocations | 1,899 B | 7,128 B | 4,664 B | 7,941 frees | 0 frames | 0 frames |
| 4 | 1,000 | `named` | 752 | 2.00 frames | 41.05 allocations | 43.05 allocations | 1,888 B | 4,988 B | 4,477 B | 576 frees | 0 frames | 0 frames |
| 4 | 1,000 | `ixinsert` | 8,000 | 2.04 frames | 51.37 allocations | 53.42 allocations | 1,902 B | 7,285 B | 4,727 B | 8,705 frees | 0 frames | 0 frames |
| 4 | 1,000 | `update1` | 8,000 | 2.04 frames | 49.82 allocations | 51.86 allocations | 1,902 B | 7,130 B | 5,036 B | 7,125 frees | 0 frames | 0 frames |
| 4 | 1,000 | `named_point` | 8,000 | 6.01 frames | 56.68 allocations | 62.69 allocations | 4,173 B | 12,542 B | 10,190 B | 3,226 frees | 0 frames | 0 frames |
| 4 | 1,000 | `join_point` | 8,000 | 8.02 frames | 117.81 allocations | 125.83 allocations | 4,545 B | 21,058 B | 17,250 B | 4,796 frees | 0 frames | 0 frames |
| 4 | 1,000 | `range201` | 8,000 | 8.03 frames | 273.15 allocations | 281.19 allocations | 4,969 B | 61,500 B | 53,886 B | 637 frees | 0 frames | 0 frames |
| 4 | 10,000 | `point` | 8,000 | 6.01 frames | 58.60 allocations | 64.61 allocations | 4,174 B | 12,568 B | 10,128 B | 3,269 frees | 0 frames | 0 frames |
| 4 | 10,000 | `insert1` | 8,000 | 2.05 frames | 48.40 allocations | 50.45 allocations | 1,906 B | 7,513 B | 4,681 B | 7,322 frees | 0 frames | 0 frames |
| 4 | 10,000 | `named` | 8,000 | 2.05 frames | 40.57 allocations | 42.62 allocations | 1,904 B | 7,221 B | 4,806 B | 8,812 frees | 0 frames | 0 frames |
| 4 | 10,000 | `ixinsert` | 8,000 | 2.04 frames | 51.33 allocations | 53.37 allocations | 1,900 B | 7,270 B | 4,734 B | 8,334 frees | 0 frames | 0 frames |
| 4 | 10,000 | `update1` | 8,000 | 2.05 frames | 49.85 allocations | 51.90 allocations | 1,904 B | 7,725 B | 5,388 B | 6,783 frees | 0 frames | 0 frames |
| 4 | 10,000 | `named_point` | 8,000 | 6.01 frames | 56.71 allocations | 62.71 allocations | 4,172 B | 12,121 B | 10,197 B | 3,386 frees | 0 frames | 0 frames |
| 4 | 10,000 | `join_point` | 8,000 | 8.02 frames | 118.22 allocations | 126.23 allocations | 4,545 B | 21,232 B | 17,285 B | 6,713 frees | 0 frames | 0 frames |
| 4 | 10,000 | `range201` | 8,000 | 8.03 frames | 273.13 allocations | 281.16 allocations | 4,968 B | 61,022 B | 53,894 B | 430 frees | 0 frames | 0 frames |
| 4 | 1,000 | `update1_group` | 8,000 | 2.02 frames | 50.63 allocations | 52.66 allocations | 1,897 B | 8,804 B | 5,034 B | 4,986 frees | 0 frames | 0 frames |

## cores = 1, n = 0, idle (0 statements, 0 sessions, table overflow 0)

| kind | site | size | thread name | threads | allocs | / stmt | freed same thread | freed other thread | stacks |
|---|---|---|---|---|---|---|---|---|---|
| other | `kds::stats::PlanStats::Merge (plan_stats.cpp:481) <- __libcpp_operator_new` | 126,976 B | kds_alloc_censu | 1 | 2 | 2.000 | 2 | 0 | 1 |

## cores = 1, n = 1000, point (1000 statements, 1 sessions, table overflow 0)

| kind | site | size | thread name | threads | allocs | / stmt | freed same thread | freed other thread | stacks |
|---|---|---|---|---|---|---|---|---|---|
| frame | `kds::server::CommandDispatcher::DispatchAsync` | 1,536 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| frame | `kds::exec::ExecuteChain [ramp inlined]` | 1,304 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| frame | `kds::exec::ChainRunner::RunStep [ramp inlined]` | 416 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| frame | `kds::exec::ChainRunner::Run [ramp inlined]` | 376 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| frame | `kds::server::CommandDispatcher::AwaitStatementWaits [ramp inlined]` | 352 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| frame | `kds::exec::ChainRunner::RunPointStep [ramp inlined]` | 184 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::StepPredicate* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 120 B | kds_alloc_censu | 1 | 2,000 | 2.000 | 2000 | 0 | 2 |
| other | `kds::exec::ChainRunner::Run (step_vm.cpp:302) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 2,000 | 2.000 | 2000 | 0 | 2 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 10 B | kds_alloc_censu | 1 | 1,600 | 1.600 | 1600 | 0 | 1 |
| other | `kds::server::CommandDispatcher::HandleSelect (command_dispatcher.cpp:13352) <- __libcpp_operator_new` | 2,448 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileBound (step_compiler.cpp:3722) <- __libcpp_operator_new` | 704 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::Condition* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 456 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:736) <- __libcpp_operator_new` | 312 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ChainRunner::Run (step_vm.cpp:303) <- __libcpp_operator_new` | 240 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::TcpServer::SubmitStatement (tcp_server.cpp:840) <- std::__ndk1::unique_ptr std::__ndk1::make_unique[abi:ne210000]` | 160 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::DescribeFields (command_dispatcher.cpp:9574) <- __libcpp_operator_new` | 120 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2646) <- __libcpp_operator_new` | 96 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileBlock (step_compiler.cpp:3096) <- __libcpp_operator_new` | 72 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ScanKernelTerm* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:153) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnExecute (kwp_session.cpp:829) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 999 | 0 | 1 |
| other | `kds::server::WireResultSink::EncodeProjectedRow (kwp_session.cpp:302) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2646) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 46 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::WireResultSink::Seal (kwp_session.cpp:359) <- __libcpp_operator_new` | 38 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::WireResultSink::Emit (kwp_session.cpp:350) <- __libcpp_operator_new` | 36 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::WireResultSink::EncodeProjectedRow (kwp_session.cpp:292) <- __libcpp_operator_new` | 36 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::WireResultSink::Batch* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:153) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ChainRunner::AcceptTupleAt (step_vm.cpp:3198) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 26 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ChainRunner::AcceptTupleAt (step_vm.cpp:3113) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2646) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 20 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::DescribeStar (command_dispatcher.cpp:9622) <- __libcpp_operator_new` | 18 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:150) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::DescribeStar (command_dispatcher.cpp:9623) <- __libcpp_operator_new` | 12 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::DescribeStar (command_dispatcher.cpp:9624) <- __libcpp_operator_new` | 12 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 10 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 9 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:688) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ChainFrame::Open (chain_frame.hpp:48) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:149) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileBlock (step_compiler.cpp:3056) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::Parser::CheckDistinctBindings (parser.cpp:3435) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::ReadBorrow::Position (read_borrow.hpp:119) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 4 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:148) <- __libcpp_operator_new` | 4 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:146) <- __libcpp_operator_new` | 2 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::catalog::Schema::FindColumn (schema.cpp:52) <- __libcpp_operator_new` | 2 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileBound (step_compiler.cpp:4256) <- __libcpp_operator_new` | 2 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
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
| frame | `kds::server::CommandDispatcher::DispatchAsync` | 1,536 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| frame | `kds::server::CommandDispatcher::AwaitStatementWaits [ramp inlined]` | 352 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 1 | 2,000 | 2.000 | 2000 | 0 | 2 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 1 | 2,000 | 2.000 | 2000 | 0 | 2 |
| other | `kds::catalog::Schema::FindColumn (schema.cpp:52) <- __libcpp_operator_new` | 2 B | kds_alloc_censu | 1 | 2,000 | 2.000 | 2000 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 10 B | kds_alloc_censu | 1 | 1,600 | 1.600 | 1600 | 0 | 1 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:736) <- __libcpp_operator_new` | 312 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::NormalizeInsertRows (command_dispatcher.cpp:8051) <- __libcpp_operator_new` | 240 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::TransactionManager::Begin (manager.cpp:146) <- make_unique` | 168 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::AstValue* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 160 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::TcpServer::SubmitStatement (tcp_server.cpp:840) <- std::__ndk1::unique_ptr std::__ndk1::make_unique[abi:ne210000]` | 160 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::catalog::LogCatRow (catalog.cpp:283) <- __libcpp_operator_new` | 128 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::AstValue* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::IndexColumnRef* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::TrailEntry* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::Parser::ParseDeclaredColumnList (parser.cpp:2095) <- (shared library)` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::NormalizeInsertRows (command_dispatcher.cpp:8051) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::CommandDispatcher::InsertOneRow::$_4::operator (command_dispatcher.cpp:11260) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnStatementComplete (kwp_session.cpp:924) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::Parser::ParseDeclaredColumnList (parser.cpp:2125) <- (shared library)` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::UndoLog::LogUndoWrite (undo_log.cpp:55) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::CommandDispatcher::InsertParsed (command_dispatcher.cpp:10504) <- (shared library)` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::storage::PageRef* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 2 |
| other | `kds::txn::InstanceVisibility::PublishCommit (instance_visibility.cpp:340) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 918 | 0 | 1 |
| other | `kds::parser::IndexColumnRef* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::UndoLog::LogUndoWrite (undo_log.cpp:52) <- __libcpp_operator_new` | 28 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::Parser::ParseInsert (parser.cpp:2751) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::EncodeRow (row_codec.cpp:981) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::NormalizeInsertRows (command_dispatcher.cpp:8051) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 9 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:688) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::ReadBorrow::Position (read_borrow.hpp:119) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 4 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::SendReady (kwp_session.cpp:441) <- __libcpp_operator_new` | 1 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::CommandDispatcher::LogInsert (command_dispatcher.cpp:9301) <- __libcpp_operator_new` | 44 B | kds_alloc_censu | 1 | 994 | 0.994 | 994 | 0 | 1 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:650) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 1 | 990 | 0.990 | 989 | 0 | 1 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:719) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 1 | 990 | 0.990 | 990 | 0 | 1 |
| other | `kds::server::KwpSession::OnExecute (kwp_session.cpp:829) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 1 | 990 | 0.990 | 989 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 57 B | kds_alloc_censu | 1 | 900 | 0.900 | 900 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 7 B | kds_alloc_censu | 1 | 800 | 0.800 | 800 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 92 B | kds_alloc_censu | 1 | 544 | 0.544 | 544 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 62 B | kds_alloc_censu | 1 | 544 | 0.544 | 544 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 46 B | kds_alloc_censu | 1 | 544 | 0.544 | 544 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 11 B | kds_alloc_censu | 1 | 400 | 0.400 | 400 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 94 B | kds_alloc_censu | 1 | 396 | 0.396 | 396 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 63 B | kds_alloc_censu | 1 | 396 | 0.396 | 396 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 47 B | kds_alloc_censu | 1 | 396 | 0.396 | 396 | 0 | 1 |
| other | `kds::wal::FileLogDevice::SyncTimed (file_log_device.cpp:767) <- __libcpp_operator_new` | 16 B | kds-wal-writer | 1 | 239 | 0.239 | 239 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 200 | 0.200 | 200 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 55 B | kds_alloc_censu | 1 | 90 | 0.090 | 90 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 90 B | kds_alloc_censu | 1 | 60 | 0.060 | 60 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 61 B | kds_alloc_censu | 1 | 60 | 0.060 | 60 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 45 B | kds_alloc_censu | 1 | 60 | 0.060 | 60 | 0 | 1 |

## cores = 1, n = 1000, named (800 statements, 1 sessions, table overflow 0)

| kind | site | size | thread name | threads | allocs | / stmt | freed same thread | freed other thread | stacks |
|---|---|---|---|---|---|---|---|---|---|
| frame | `kds::server::CommandDispatcher::DispatchAsync` | 1,536 B | kds_alloc_censu | 1 | 800 | 1.000 | 800 | 0 | 1 |
| frame | `kds::server::CommandDispatcher::AwaitStatementWaits [ramp inlined]` | 352 B | kds_alloc_censu | 1 | 800 | 1.000 | 800 | 0 | 1 |
| frame | `kds::wal::Checkpointer::WriteOffReactor [ramp inlined]` | 312 B | kds_alloc_censu | 1 | 35 | 0.044 | 35 | 0 | 2 |
| frame | `kds::wal::Checkpointer::ParkOnLog [ramp inlined]` | 280 B | kds_alloc_censu | 1 | 34 | 0.043 | 34 | 0 | 4 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 1 | 1,600 | 2.000 | 1600 | 0 | 2 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 1 | 1,600 | 2.000 | 1600 | 0 | 2 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 10 B | kds_alloc_censu | 1 | 1,600 | 2.000 | 1600 | 0 | 1 |
| other | `kds::parser::AstValue* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 320 B | kds_alloc_censu | 1 | 800 | 1.000 | 800 | 0 | 1 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:736) <- __libcpp_operator_new` | 312 B | kds_alloc_censu | 1 | 800 | 1.000 | 800 | 0 | 1 |
| other | `kds::txn::TransactionManager::Begin (manager.cpp:146) <- make_unique` | 168 B | kds_alloc_censu | 1 | 800 | 1.000 | 800 | 0 | 1 |
| other | `kds::parser::AstValue* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 160 B | kds_alloc_censu | 1 | 800 | 1.000 | 800 | 0 | 1 |
| other | `kds::server::CommandDispatcher::InsertOneRow (command_dispatcher.cpp:11109) <- __libcpp_operator_new` | 160 B | kds_alloc_censu | 1 | 800 | 1.000 | 800 | 0 | 1 |
| other | `kds::server::TcpServer::SubmitStatement (tcp_server.cpp:840) <- std::__ndk1::unique_ptr std::__ndk1::make_unique[abi:ne210000]` | 160 B | kds_alloc_censu | 1 | 800 | 1.000 | 800 | 0 | 1 |
| other | `kds::parser::AstValue* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 1 | 800 | 1.000 | 800 | 0 | 1 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 1 | 800 | 1.000 | 800 | 0 | 1 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 1 | 800 | 1.000 | 800 | 0 | 1 |
| other | `kds::txn::TrailEntry* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 1 | 800 | 1.000 | 800 | 0 | 1 |
| other | `kds::server::KwpSession::OnStatementComplete (kwp_session.cpp:924) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 800 | 1.000 | 800 | 0 | 1 |
| other | `kds::server::CommandDispatcher::InsertOneRow::$_4::operator (command_dispatcher.cpp:11260) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 800 | 1.000 | 800 | 0 | 1 |
| other | `kds::server::KwpSession::OnExecute (kwp_session.cpp:829) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 800 | 1.000 | 799 | 0 | 1 |
| other | `kds::txn::UndoLog::LogUndoWrite (undo_log.cpp:55) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 800 | 1.000 | 800 | 0 | 1 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:719) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 800 | 1.000 | 800 | 0 | 1 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:650) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 800 | 1.000 | 799 | 0 | 1 |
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
| other | `kds::server::CommandDispatcher::LogInsert (command_dispatcher.cpp:9301) <- __libcpp_operator_new` | 44 B | kds_alloc_censu | 1 | 797 | 0.996 | 797 | 0 | 1 |
| other | `kds::server::CommandDispatcher::InsertParsed (command_dispatcher.cpp:10504) <- (shared library)` | 48 B | kds_alloc_censu | 1 | 796 | 0.995 | 796 | 0 | 1 |
| other | `kds::btree::CollectKeyed (btree.cpp:769) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 498 | 0.623 | 498 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 50 B | kds_alloc_censu | 1 | 414 | 0.517 | 414 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 92 B | kds_alloc_censu | 1 | 389 | 0.486 | 389 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 62 B | kds_alloc_censu | 1 | 389 | 0.486 | 389 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 46 B | kds_alloc_censu | 1 | 389 | 0.486 | 389 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 49 B | kds_alloc_censu | 1 | 349 | 0.436 | 349 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 90 B | kds_alloc_censu | 1 | 261 | 0.326 | 261 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 61 B | kds_alloc_censu | 1 | 261 | 0.326 | 261 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 45 B | kds_alloc_censu | 1 | 261 | 0.326 | 261 | 0 | 1 |
| other | `kds::wal::FileLogDevice::SyncTimed (file_log_device.cpp:767) <- __libcpp_operator_new` | 16 B | kds-wal-writer | 1 | 204 | 0.255 | 204 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 94 B | kds_alloc_censu | 1 | 88 | 0.110 | 88 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 63 B | kds_alloc_censu | 1 | 88 | 0.110 | 88 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 47 B | kds_alloc_censu | 1 | 88 | 0.110 | 88 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 88 B | kds_alloc_censu | 1 | 57 | 0.071 | 57 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 60 B | kds_alloc_censu | 1 | 57 | 0.071 | 57 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 44 B | kds_alloc_censu | 1 | 57 | 0.071 | 57 | 0 | 1 |
| other | `kds::storage::DevicePageStore::StageWriteBack (device_page_store.cpp:2431) <- __libcpp_operator_new` | 120 B | kds_alloc_censu | 1 | 35 | 0.044 | 35 | 0 | 1 |
| other | `kds::storage::PageStoreCheckpointTarget::StageWrite (page_store_checkpoint_target.hpp:58) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 1 | 35 | 0.044 | 35 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 33 | 0.041 | 33 | 0 | 1 |
| other | `kds::storage::DevicePageStore::WriteBack (device_page_store.cpp:2099) <- __libcpp_operator_new` | 152 B | kds_alloc_censu | 1 | 17 | 0.021 | 17 | 0 | 1 |
| other | `kds::storage::DevicePageStore::WriteBack (device_page_store.cpp:2099) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 1 | 17 | 0.021 | 17 | 0 | 1 |

## cores = 1, n = 1000, ixinsert (1000 statements, 1 sessions, table overflow 0)

| kind | site | size | thread name | threads | allocs | / stmt | freed same thread | freed other thread | stacks |
|---|---|---|---|---|---|---|---|---|---|
| frame | `kds::server::CommandDispatcher::DispatchAsync` | 1,536 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| frame | `kds::server::CommandDispatcher::AwaitStatementWaits [ramp inlined]` | 352 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| frame | `kds::wal::Checkpointer::WriteOffReactor [ramp inlined]` | 312 B | kds_alloc_censu | 1 | 35 | 0.035 | 35 | 0 | 2 |
| frame | `kds::wal::Checkpointer::ParkOnLog [ramp inlined]` | 280 B | kds_alloc_censu | 1 | 34 | 0.034 | 34 | 0 | 4 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 1 | 2,000 | 2.000 | 2000 | 0 | 2 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 1 | 2,000 | 2.000 | 2000 | 0 | 2 |
| other | `kds::storage::PageRef* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 2,000 | 2.000 | 2000 | 0 | 4 |
| other | `kds::catalog::Schema::FindColumn (schema.cpp:52) <- __libcpp_operator_new` | 2 B | kds_alloc_censu | 1 | 2,000 | 2.000 | 2000 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 10 B | kds_alloc_censu | 1 | 1,600 | 1.600 | 1600 | 0 | 1 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:736) <- __libcpp_operator_new` | 312 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::NormalizeInsertRows (command_dispatcher.cpp:8051) <- __libcpp_operator_new` | 240 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::TransactionManager::Begin (manager.cpp:146) <- make_unique` | 168 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::AstValue* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 160 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::TcpServer::SubmitStatement (tcp_server.cpp:840) <- std::__ndk1::unique_ptr std::__ndk1::make_unique[abi:ne210000]` | 160 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::catalog::LogCatRow (catalog.cpp:283) <- __libcpp_operator_new` | 128 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::AstValue* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::IndexColumnRef* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::TrailEntry* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 57 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:650) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 999 | 0 | 1 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:719) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnExecute (kwp_session.cpp:829) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 999 | 0 | 1 |
| other | `kds::parser::Parser::ParseDeclaredColumnList (parser.cpp:2095) <- (shared library)` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::NormalizeInsertRows (command_dispatcher.cpp:8051) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::CommandDispatcher::InsertOneRow::$_4::operator (command_dispatcher.cpp:11260) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnStatementComplete (kwp_session.cpp:924) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::Parser::ParseDeclaredColumnList (parser.cpp:2125) <- (shared library)` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::UndoLog::LogUndoWrite (undo_log.cpp:55) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::CommandDispatcher::InsertParsed (command_dispatcher.cpp:10504) <- (shared library)` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::InstanceVisibility::PublishCommit (instance_visibility.cpp:340) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 939 | 0 | 1 |
| other | `kds::parser::IndexColumnRef* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::UndoLog::LogUndoWrite (undo_log.cpp:52) <- __libcpp_operator_new` | 28 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::Parser::ParseInsert (parser.cpp:2751) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::EncodeRow (row_codec.cpp:981) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::NormalizeInsertRows (command_dispatcher.cpp:8051) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::AppendIndexEntry (index_maintain.cpp:255) <- __libcpp_operator_new` | 17 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 9 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:688) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::ReadBorrow::Position (read_borrow.hpp:119) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 4 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::SendReady (kwp_session.cpp:441) <- __libcpp_operator_new` | 1 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::CommandDispatcher::LogIndexWrite (command_dispatcher.cpp:9157) <- __libcpp_operator_new` | 21 B | kds_alloc_censu | 1 | 996 | 0.996 | 996 | 0 | 1 |
| other | `kds::server::CommandDispatcher::LogInsert (command_dispatcher.cpp:9301) <- __libcpp_operator_new` | 44 B | kds_alloc_censu | 1 | 994 | 0.994 | 994 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 7 B | kds_alloc_censu | 1 | 800 | 0.800 | 800 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 92 B | kds_alloc_censu | 1 | 544 | 0.544 | 544 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 62 B | kds_alloc_censu | 1 | 544 | 0.544 | 544 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 46 B | kds_alloc_censu | 1 | 544 | 0.544 | 544 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 11 B | kds_alloc_censu | 1 | 400 | 0.400 | 400 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 94 B | kds_alloc_censu | 1 | 396 | 0.396 | 396 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 63 B | kds_alloc_censu | 1 | 396 | 0.396 | 396 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 47 B | kds_alloc_censu | 1 | 396 | 0.396 | 396 | 0 | 1 |
| other | `kds::wal::FileLogDevice::SyncTimed (file_log_device.cpp:767) <- __libcpp_operator_new` | 16 B | kds-wal-writer | 1 | 285 | 0.285 | 285 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 200 | 0.200 | 200 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 90 B | kds_alloc_censu | 1 | 60 | 0.060 | 60 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 61 B | kds_alloc_censu | 1 | 60 | 0.060 | 60 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 45 B | kds_alloc_censu | 1 | 60 | 0.060 | 60 | 0 | 1 |
| other | `kds::storage::DevicePageStore::StageWriteBack (device_page_store.cpp:2431) <- __libcpp_operator_new` | 120 B | kds_alloc_censu | 1 | 35 | 0.035 | 35 | 0 | 1 |
| other | `kds::storage::PageStoreCheckpointTarget::StageWrite (page_store_checkpoint_target.hpp:58) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 1 | 35 | 0.035 | 35 | 0 | 1 |

## cores = 1, n = 1000, update1 (1000 statements, 1 sessions, table overflow 0)

| kind | site | size | thread name | threads | allocs | / stmt | freed same thread | freed other thread | stacks |
|---|---|---|---|---|---|---|---|---|---|
| frame | `kds::server::CommandDispatcher::DispatchAsync` | 1,536 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| frame | `kds::server::CommandDispatcher::AwaitStatementWaits [ramp inlined]` | 352 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::catalog::Schema::FindColumn (schema.cpp:52) <- __libcpp_operator_new` | 2 B | kds_alloc_censu | 1 | 4,000 | 4.000 | 4000 | 0 | 4 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 1 | 2,000 | 2.000 | 2000 | 0 | 2 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 1 | 2,000 | 2.000 | 2000 | 0 | 2 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 10 B | kds_alloc_censu | 1 | 1,600 | 1.600 | 1600 | 0 | 1 |
| other | `kds::parser::Condition* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 456 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:736) <- __libcpp_operator_new` | 312 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::CommandDispatcher::WriteWalk::WriteWalk (command_dispatcher.cpp:15874) <- __libcpp_operator_new` | 240 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::CommandDispatcher::UpdateParsed (command_dispatcher.cpp:16792) <- __libcpp_operator_new` | 240 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::TransactionManager::Begin (manager.cpp:146) <- make_unique` | 168 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::TcpServer::SubmitStatement (tcp_server.cpp:840) <- std::__ndk1::unique_ptr std::__ndk1::make_unique[abi:ne210000]` | 160 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::Assignment* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 128 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::StepPredicate* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 120 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileAssignments (step_compiler.cpp:2700) <- __libcpp_operator_new` | 104 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::CommandDispatcher::UpdateParsed (command_dispatcher.cpp:16755) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::OneRelationScope (step_compiler.cpp:2796) <- __libcpp_operator_new` | 72 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::UndoLog::LogUndoWrite (undo_log.cpp:55) <- __libcpp_operator_new` | 72 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::TrailEntry* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::UndoLog::LogUndoWrite (undo_log.cpp:52) <- __libcpp_operator_new` | 52 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::CommandDispatcher::UpdateParsed::$_6::operator (command_dispatcher.cpp:17128) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::CommandDispatcher::UpdateParsed::$_6::operator (command_dispatcher.cpp:17261) <- __libcpp_operator_new` | 44 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::InstanceVisibility::PublishCommit (instance_visibility.cpp:340) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 896 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 29 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 26 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::EncodeAssigned (row_codec.cpp:1032) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::CommandDispatcher::WriteWalk::Judge (command_dispatcher.cpp:15937) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::TransactionManager::NoteOverwrite (manager.cpp:241) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::CommandDispatcher::UpdateParsed (command_dispatcher.cpp:16756) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 13 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 9 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileAssignments (step_compiler.cpp:2717) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ChainFrame::Open (chain_frame.hpp:48) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:688) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::CommandDispatcher::WriteWalk::WriteWalk (command_dispatcher.cpp:15873) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::ReadBorrow::Position (read_borrow.hpp:119) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 4 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::SendReady (kwp_session.cpp:441) <- __libcpp_operator_new` | 1 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:650) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 1 | 911 | 0.911 | 910 | 0 | 1 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:719) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 1 | 911 | 0.911 | 911 | 0 | 1 |
| other | `kds::server::KwpSession::OnExecute (kwp_session.cpp:829) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 1 | 911 | 0.911 | 910 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 7 B | kds_alloc_censu | 1 | 800 | 0.800 | 800 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 55 B | kds_alloc_censu | 1 | 457 | 0.457 | 457 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 54 B | kds_alloc_censu | 1 | 454 | 0.454 | 454 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 11 B | kds_alloc_censu | 1 | 400 | 0.400 | 400 | 0 | 1 |
| other | `kds::wal::FileLogDevice::SyncTimed (file_log_device.cpp:767) <- __libcpp_operator_new` | 16 B | kds-wal-writer | 1 | 276 | 0.276 | 276 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 200 | 0.200 | 200 | 0 | 1 |
| other | `kds::server::KwpSession::OnExecute (kwp_session.cpp:829) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 89 | 0.089 | 89 | 0 | 1 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:719) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 89 | 0.089 | 89 | 0 | 1 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:650) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 89 | 0.089 | 89 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 53 B | kds_alloc_censu | 1 | 75 | 0.075 | 75 | 0 | 1 |

## cores = 1, n = 1000, named_point (1000 statements, 1 sessions, table overflow 0)

| kind | site | size | thread name | threads | allocs | / stmt | freed same thread | freed other thread | stacks |
|---|---|---|---|---|---|---|---|---|---|
| frame | `kds::server::CommandDispatcher::DispatchAsync` | 1,536 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| frame | `kds::exec::ExecuteChain [ramp inlined]` | 1,304 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| frame | `kds::exec::ChainRunner::RunStep [ramp inlined]` | 416 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| frame | `kds::exec::ChainRunner::Run [ramp inlined]` | 376 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| frame | `kds::server::CommandDispatcher::AwaitStatementWaits [ramp inlined]` | 352 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| frame | `kds::exec::ChainRunner::RunPointStep [ramp inlined]` | 184 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ChainRunner::Run (step_vm.cpp:302) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 2,000 | 2.000 | 2000 | 0 | 2 |
| other | `kds::server::CommandDispatcher::HandleSelect (command_dispatcher.cpp:13352) <- __libcpp_operator_new` | 2,448 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::StepChain::StepChain (step_chain.hpp:1080) <- __libcpp_operator_new` | 704 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::SelectStmt::SelectStmt (ast.hpp:782) <- __libcpp_operator_new` | 456 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:736) <- __libcpp_operator_new` | 312 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ChainRunner::Run (step_vm.cpp:303) <- __libcpp_operator_new` | 240 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::Bind (kept_parse.cpp:256) <- __libcpp_operator_new` | 176 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::TcpServer::SubmitStatement (tcp_server.cpp:840) <- std::__ndk1::unique_ptr std::__ndk1::make_unique[abi:ne210000]` | 160 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::DescribeFields (command_dispatcher.cpp:9574) <- __libcpp_operator_new` | 120 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::Step::Step (step_chain.hpp:677) <- __libcpp_operator_new` | 120 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:714) <- __libcpp_operator_new` | 88 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::StepChain::StepChain (step_chain.hpp:1080) <- __libcpp_operator_new` | 72 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ScanKernelTerm* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:153) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:714) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::WireResultSink::EncodeProjectedRow (kwp_session.cpp:302) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 46 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::WireResultSink::Seal (kwp_session.cpp:359) <- __libcpp_operator_new` | 38 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::WireResultSink::Emit (kwp_session.cpp:350) <- __libcpp_operator_new` | 36 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::WireResultSink::EncodeProjectedRow (kwp_session.cpp:292) <- __libcpp_operator_new` | 36 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::DecodeBindParams (row_codec.cpp:486) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:714) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::WireResultSink::Batch* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:153) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ChainRunner::AcceptTupleAt (step_vm.cpp:3198) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 26 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::Bind (kept_parse.cpp:275) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ChainRunner::AcceptTupleAt (step_vm.cpp:3113) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::Bind (kept_parse.cpp:258) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 20 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::DescribeStar (command_dispatcher.cpp:9622) <- __libcpp_operator_new` | 18 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:150) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::DescribeStar (command_dispatcher.cpp:9623) <- __libcpp_operator_new` | 12 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::DescribeStar (command_dispatcher.cpp:9624) <- __libcpp_operator_new` | 12 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 10 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 9 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::ReadBorrow::Position (read_borrow.hpp:119) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ChainFrame::Open (chain_frame.hpp:48) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:149) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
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
| other | `kds::server::KwpSession::OnExecute (kwp_session.cpp:829) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 486 | 0.486 | 486 | 0 | 1 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:718) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 486 | 0.486 | 486 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 52 B | kds_alloc_censu | 1 | 200 | 0.200 | 200 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 11 B | kds_alloc_censu | 1 | 200 | 0.200 | 200 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 200 | 0.200 | 200 | 0 | 1 |

## cores = 1, n = 1000, join_point (1000 statements, 1 sessions, table overflow 0)

| kind | site | size | thread name | threads | allocs | / stmt | freed same thread | freed other thread | stacks |
|---|---|---|---|---|---|---|---|---|---|
| frame | `kds::exec::ChainRunner::RunPointStep [ramp inlined]` | 184 B | kds_alloc_censu | 1 | 3,000 | 3.000 | 3000 | 0 | 3 |
| frame | `kds::server::CommandDispatcher::DispatchAsync` | 1,536 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| frame | `kds::exec::ExecuteChain [ramp inlined]` | 1,304 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| frame | `kds::exec::ChainRunner::RunStep [ramp inlined]` | 416 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| frame | `kds::exec::ChainRunner::Run [ramp inlined]` | 376 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| frame | `kds::server::CommandDispatcher::AwaitStatementWaits [ramp inlined]` | 352 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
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
| other | `kds::server::CommandDispatcher::HandleSelect (command_dispatcher.cpp:13352) <- __libcpp_operator_new` | 2,448 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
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
| other | `kds::server::TcpServer::SubmitStatement (tcp_server.cpp:840) <- std::__ndk1::unique_ptr std::__ndk1::make_unique[abi:ne210000]` | 160 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 160 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::SelectItem* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 144 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileBlock (step_compiler.cpp:3096) <- __libcpp_operator_new` | 144 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ChainRunner::AcceptTupleAt (step_vm.cpp:3198) <- __libcpp_operator_new` | 128 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::DescribeFields (command_dispatcher.cpp:9574) <- __libcpp_operator_new` | 120 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileBound (step_compiler.cpp:3808) <- __libcpp_operator_new` | 96 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2638) <- __libcpp_operator_new` | 96 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:153) <- __libcpp_operator_new` | 88 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 73 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileBlock (step_compiler.cpp:3096) <- __libcpp_operator_new` | 72 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::SelectItem* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 72 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ChainRunner::AcceptTupleAt (step_vm.cpp:3198) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ScanKernelTerm* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileBound (step_compiler.cpp:3808) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::WireResultSink::EncodeProjectedRow (kwp_session.cpp:302) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2638) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 46 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:153) <- __libcpp_operator_new` | 44 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::WireResultSink::Seal (kwp_session.cpp:359) <- __libcpp_operator_new` | 38 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::WireResultSink::Emit (kwp_session.cpp:350) <- __libcpp_operator_new` | 36 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::WireResultSink::EncodeProjectedRow (kwp_session.cpp:292) <- __libcpp_operator_new` | 36 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileBlock::$_2::operator (step_compiler.cpp:3155) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::WireResultSink::Batch* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::Parser::CheckDistinctBindings (parser.cpp:3436) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileBlock (step_compiler.cpp:3057) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ChainRunner::AcceptTupleAt (step_vm.cpp:3198) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::ReadBorrow::Position (read_borrow.hpp:119) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 26 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ChainFrame::Open (chain_frame.hpp:48) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ChainRunner::AcceptTupleAt (step_vm.cpp:3113) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileBlock (step_compiler.cpp:3169) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2638) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileBound (step_compiler.cpp:3808) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2637) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileBlock (step_compiler.cpp:3171) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:150) <- __libcpp_operator_new` | 22 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 20 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2640) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::ReadBorrow::Position (read_borrow.hpp:119) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileBlock (step_compiler.cpp:3057) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2641) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileBlock::$_2::operator (step_compiler.cpp:3155) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::Parser::CheckDistinctBindings (parser.cpp:3436) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2637) <- __libcpp_operator_new` | 12 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:149) <- __libcpp_operator_new` | 11 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 10 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 9 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:688) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2641) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileBlock::$_2::operator (step_compiler.cpp:3155) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2640) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileBlock (step_compiler.cpp:3056) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::Parser::CheckDistinctBindings (parser.cpp:3435) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::ReadBorrow::Position (read_borrow.hpp:119) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2637) <- __libcpp_operator_new` | 6 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 4 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:148) <- __libcpp_operator_new` | 4 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2641) <- __libcpp_operator_new` | 4 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2640) <- __libcpp_operator_new` | 4 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:146) <- __libcpp_operator_new` | 2 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::SendReady (kwp_session.cpp:441) <- __libcpp_operator_new` | 1 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:146) <- __libcpp_operator_new` | 1 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:719) <- __libcpp_operator_new` | 192 B | kds_alloc_censu | 1 | 991 | 0.991 | 991 | 0 | 1 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:650) <- __libcpp_operator_new` | 192 B | kds_alloc_censu | 1 | 991 | 0.991 | 990 | 0 | 1 |
| other | `kds::server::KwpSession::OnExecute (kwp_session.cpp:829) <- __libcpp_operator_new` | 192 B | kds_alloc_censu | 1 | 991 | 0.991 | 990 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 191 B | kds_alloc_censu | 1 | 898 | 0.898 | 898 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 7 B | kds_alloc_censu | 1 | 800 | 0.800 | 800 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 11 B | kds_alloc_censu | 1 | 400 | 0.400 | 400 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 200 | 0.200 | 200 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 190 B | kds_alloc_censu | 1 | 89 | 0.089 | 89 | 0 | 1 |

## cores = 1, n = 1000, range201 (1000 statements, 1 sessions, table overflow 0)

| kind | site | size | thread name | threads | allocs | / stmt | freed same thread | freed other thread | stacks |
|---|---|---|---|---|---|---|---|---|---|
| frame | `kds::server::CommandDispatcher::DispatchAsync` | 1,536 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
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
| other | `kds::server::CommandDispatcher::HandleSelect (command_dispatcher.cpp:13352) <- __libcpp_operator_new` | 2,448 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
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
| other | `kds::server::DescribeFields (command_dispatcher.cpp:9574) <- __libcpp_operator_new` | 120 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2646) <- __libcpp_operator_new` | 96 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::WireResultSink::Emit (kwp_session.cpp:350) <- __libcpp_operator_new` | 72 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileBlock (step_compiler.cpp:3096) <- __libcpp_operator_new` | 72 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnExecute (kwp_session.cpp:829) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 999 | 0 | 1 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:719) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:650) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 999 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:153) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ScanKernelTerm* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::WireResultSink::EncodeProjectedRow (kwp_session.cpp:302) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2646) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::WireResultSink::Emit (kwp_session.cpp:350) <- __libcpp_operator_new` | 36 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ChainRunner::AcceptTupleAt (step_vm.cpp:3198) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::WireResultSink::Batch* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:153) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 26 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ChainRunner::AcceptTupleAt (step_vm.cpp:3113) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2646) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 20 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::DescribeStar (command_dispatcher.cpp:9622) <- __libcpp_operator_new` | 18 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:150) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::DescribeStar (command_dispatcher.cpp:9623) <- __libcpp_operator_new` | 12 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::DescribeStar (command_dispatcher.cpp:9624) <- __libcpp_operator_new` | 12 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 10 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 9 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:688) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ChainFrame::Open (chain_frame.hpp:48) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:149) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileBlock (step_compiler.cpp:3056) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::Parser::CheckDistinctBindings (parser.cpp:3435) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::ReadBorrow::Position (read_borrow.hpp:119) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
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

## cores = 1, n = 1000, update1_group (1000 statements, 1 sessions, table overflow 0)

| kind | site | size | thread name | threads | allocs | / stmt | freed same thread | freed other thread | stacks |
|---|---|---|---|---|---|---|---|---|---|
| frame | `kds::server::CommandDispatcher::DispatchAsync` | 1,536 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| frame | `kds::server::CommandDispatcher::AwaitStatementWaits [ramp inlined]` | 352 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::catalog::Schema::FindColumn (schema.cpp:52) <- __libcpp_operator_new` | 2 B | kds_alloc_censu | 1 | 4,000 | 4.000 | 4000 | 0 | 4 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 1 | 2,000 | 2.000 | 2000 | 0 | 2 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 1 | 2,000 | 2.000 | 2000 | 0 | 2 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 10 B | kds_alloc_censu | 1 | 1,600 | 1.600 | 1600 | 0 | 1 |
| other | `kds::parser::Condition* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 456 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:736) <- __libcpp_operator_new` | 312 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::CommandDispatcher::WriteWalk::WriteWalk (command_dispatcher.cpp:15874) <- __libcpp_operator_new` | 240 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::CommandDispatcher::UpdateParsed (command_dispatcher.cpp:16792) <- __libcpp_operator_new` | 240 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::TransactionManager::Begin (manager.cpp:146) <- make_unique` | 168 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::TcpServer::SubmitStatement (tcp_server.cpp:840) <- std::__ndk1::unique_ptr std::__ndk1::make_unique[abi:ne210000]` | 160 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::Assignment* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 128 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::StepPredicate* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 120 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileAssignments (step_compiler.cpp:2700) <- __libcpp_operator_new` | 104 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::CommandDispatcher::UpdateParsed (command_dispatcher.cpp:16755) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::OneRelationScope (step_compiler.cpp:2796) <- __libcpp_operator_new` | 72 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::UndoLog::LogUndoWrite (undo_log.cpp:55) <- __libcpp_operator_new` | 72 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::TrailEntry* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::UndoLog::LogUndoWrite (undo_log.cpp:52) <- __libcpp_operator_new` | 52 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:650) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 999 | 0 | 1 |
| other | `kds::server::KwpSession::OnExecute (kwp_session.cpp:829) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 999 | 0 | 1 |
| other | `kds::server::CommandDispatcher::UpdateParsed::$_6::operator (command_dispatcher.cpp:17128) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:719) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::CommandDispatcher::UpdateParsed::$_6::operator (command_dispatcher.cpp:17261) <- __libcpp_operator_new` | 44 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::InstanceVisibility::PublishCommit (instance_visibility.cpp:340) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 935 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 29 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 26 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::EncodeAssigned (row_codec.cpp:1032) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::CommandDispatcher::WriteWalk::Judge (command_dispatcher.cpp:15937) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::TransactionManager::NoteOverwrite (manager.cpp:241) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::CommandDispatcher::UpdateParsed (command_dispatcher.cpp:16756) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 13 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 9 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileAssignments (step_compiler.cpp:2717) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ChainFrame::Open (chain_frame.hpp:48) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:688) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::CommandDispatcher::WriteWalk::WriteWalk (command_dispatcher.cpp:15873) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::ReadBorrow::Position (read_borrow.hpp:119) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 4 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::SendReady (kwp_session.cpp:441) <- __libcpp_operator_new` | 1 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wal::FileLogDevice::SyncTimed (file_log_device.cpp:767) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 1 | 872 | 0.872 | 872 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 7 B | kds_alloc_censu | 1 | 800 | 0.800 | 800 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 51 B | kds_alloc_censu | 1 | 457 | 0.457 | 457 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 50 B | kds_alloc_censu | 1 | 454 | 0.454 | 454 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 11 B | kds_alloc_censu | 1 | 400 | 0.400 | 400 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 200 | 0.200 | 200 | 0 | 1 |
| other | `kds::wal::FileLogDevice::SyncTimed (file_log_device.cpp:767) <- __libcpp_operator_new` | 16 B | kds-wal-writer | 1 | 128 | 0.128 | 128 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 49 B | kds_alloc_censu | 1 | 75 | 0.075 | 75 | 0 | 1 |

## cores = 4, n = 0, idle (0 statements, 0 sessions, table overflow 0)

| kind | site | size | thread name | threads | allocs | / stmt | freed same thread | freed other thread | stacks |
|---|---|---|---|---|---|---|---|---|---|
| other | `kds::stats::PlanStats::Merge (plan_stats.cpp:481) <- __libcpp_operator_new` | 126,976 B | kds_alloc_censu | 1 | 2 | 2.000 | 2 | 0 | 1 |

## cores = 4, n = 1000, point (8000 statements, 8 sessions, table overflow 0)

| kind | site | size | thread name | threads | allocs | / stmt | freed same thread | freed other thread | stacks |
|---|---|---|---|---|---|---|---|---|---|
| frame | `kds::server::CommandDispatcher::DispatchAsync` | 1,536 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| frame | `kds::exec::ExecuteChain [ramp inlined]` | 1,304 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| frame | `kds::exec::ChainRunner::RunStep [ramp inlined]` | 416 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| frame | `kds::exec::ChainRunner::Run [ramp inlined]` | 376 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| frame | `kds::server::CommandDispatcher::AwaitStatementWaits [ramp inlined]` | 352 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| frame | `kds::exec::ChainRunner::RunPointStep [ramp inlined]` | 184 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::StepPredicate* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 120 B | kds_alloc_censu | 4 | 16,000 | 2.000 | 16000 | 0 | 8 |
| other | `kds::exec::ChainRunner::Run (step_vm.cpp:302) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 16,000 | 2.000 | 16000 | 0 | 16 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 10 B | kds_alloc_censu | 4 | 12,800 | 1.600 | 12800 | 0 | 4 |
| other | `kds::server::CommandDispatcher::HandleSelect (command_dispatcher.cpp:13352) <- __libcpp_operator_new` | 2,448 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::CompileBound (step_compiler.cpp:3722) <- __libcpp_operator_new` | 704 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::parser::Condition* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 456 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:736) <- __libcpp_operator_new` | 312 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 7983 | 17 | 4 |
| other | `kds::exec::ChainRunner::Run (step_vm.cpp:303) <- __libcpp_operator_new` | 240 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::TcpServer::SubmitStatement (tcp_server.cpp:840) <- std::__ndk1::unique_ptr std::__ndk1::make_unique[abi:ne210000]` | 160 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::DescribeFields (command_dispatcher.cpp:9574) <- __libcpp_operator_new` | 120 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2646) <- __libcpp_operator_new` | 96 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::exec::CompileBlock (step_compiler.cpp:3096) <- __libcpp_operator_new` | 72 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::ScanKernelTerm* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:153) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::KwpSession::OnExecute (kwp_session.cpp:829) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 7975 | 17 | 4 |
| other | `kds::server::WireResultSink::EncodeProjectedRow (kwp_session.cpp:302) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2646) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 46 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::WireResultSink::Seal (kwp_session.cpp:359) <- __libcpp_operator_new` | 38 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::WireResultSink::Emit (kwp_session.cpp:350) <- __libcpp_operator_new` | 36 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::WireResultSink::EncodeProjectedRow (kwp_session.cpp:292) <- __libcpp_operator_new` | 36 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::WireResultSink::Batch* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:153) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::ChainRunner::AcceptTupleAt (step_vm.cpp:3198) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 26 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::ChainRunner::AcceptTupleAt (step_vm.cpp:3113) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2646) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 20 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::DescribeStar (command_dispatcher.cpp:9622) <- __libcpp_operator_new` | 18 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:150) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::DescribeStar (command_dispatcher.cpp:9623) <- __libcpp_operator_new` | 12 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::DescribeStar (command_dispatcher.cpp:9624) <- __libcpp_operator_new` | 12 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 10 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 9 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:149) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::parser::Parser::CheckDistinctBindings (parser.cpp:3435) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::ReadBorrow::Position (read_borrow.hpp:119) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::CompileBlock (step_compiler.cpp:3056) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::ChainFrame::Open (chain_frame.hpp:48) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:688) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 4 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:148) <- __libcpp_operator_new` | 4 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:146) <- __libcpp_operator_new` | 2 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::catalog::Schema::FindColumn (schema.cpp:52) <- __libcpp_operator_new` | 2 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::exec::CompileBound (step_compiler.cpp:4256) <- __libcpp_operator_new` | 2 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:146) <- __libcpp_operator_new` | 1 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::KwpSession::SendReady (kwp_session.cpp:441) <- __libcpp_operator_new` | 1 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:650) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 7,973 | 0.997 | 7948 | 17 | 4 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:719) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 7,973 | 0.997 | 7956 | 17 | 4 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 7 B | kds_alloc_censu | 4 | 6,400 | 0.800 | 6400 | 0 | 8 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 4,008 | 0.501 | 4008 | 0 | 4 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 47 B | kds_alloc_censu | 4 | 3,585 | 0.448 | 3585 | 0 | 4 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 11 B | kds_alloc_censu | 4 | 3,200 | 0.400 | 3200 | 0 | 4 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 4 | 2,408 | 0.301 | 1136 | 1272 | 4 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 1,600 | 0.200 | 1600 | 0 | 6 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 4 | 1,272 | 0.159 | 302 | 970 | 4 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 160 B | kds_alloc_censu | 4 | 765 | 0.096 | 236 | 529 | 4 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 46 B | kds_alloc_censu | 4 | 380 | 0.048 | 380 | 0 | 4 |

## cores = 4, n = 1000, insert1 (8000 statements, 8 sessions, table overflow 0)

| kind | site | size | thread name | threads | allocs | / stmt | freed same thread | freed other thread | stacks |
|---|---|---|---|---|---|---|---|---|---|
| frame | `kds::server::CommandDispatcher::DispatchAsync` | 1,536 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| frame | `kds::server::CommandDispatcher::AwaitStatementWaits [ramp inlined]` | 352 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 4 | 16,000 | 2.000 | 16000 | 0 | 8 |
| other | `kds::catalog::Schema::FindColumn (schema.cpp:52) <- __libcpp_operator_new` | 2 B | kds_alloc_censu | 4 | 16,000 | 2.000 | 16000 | 0 | 8 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 10 B | kds_alloc_censu | 4 | 12,800 | 1.600 | 12800 | 0 | 4 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 4 | 10,792 | 1.349 | 10553 | 239 | 8 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:736) <- __libcpp_operator_new` | 312 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 7980 | 20 | 4 |
| other | `kds::server::NormalizeInsertRows (command_dispatcher.cpp:8051) <- __libcpp_operator_new` | 240 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::txn::TransactionManager::Begin (manager.cpp:146) <- make_unique` | 168 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::TcpServer::SubmitStatement (tcp_server.cpp:840) <- std::__ndk1::unique_ptr std::__ndk1::make_unique[abi:ne210000]` | 160 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::parser::AstValue* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 160 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::catalog::LogCatRow (catalog.cpp:283) <- __libcpp_operator_new` | 128 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::parser::AstValue* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::parser::IndexColumnRef* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::txn::TrailEntry* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::KwpSession::OnStatementComplete (kwp_session.cpp:924) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::NormalizeInsertRows (command_dispatcher.cpp:8051) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::parser::Parser::ParseDeclaredColumnList (parser.cpp:2095) <- (shared library)` | 48 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::CommandDispatcher::InsertOneRow::$_4::operator (command_dispatcher.cpp:11260) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::CommandDispatcher::InsertParsed (command_dispatcher.cpp:10504) <- (shared library)` | 48 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::txn::UndoLog::LogUndoWrite (undo_log.cpp:55) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::parser::Parser::ParseDeclaredColumnList (parser.cpp:2125) <- (shared library)` | 48 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::storage::PageRef* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 15 |
| other | `kds::parser::IndexColumnRef* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::txn::InstanceVisibility::PublishCommit (instance_visibility.cpp:340) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 323 | 4492 | 4 |
| other | `kds::txn::UndoLog::LogUndoWrite (undo_log.cpp:52) <- __libcpp_operator_new` | 28 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::exec::EncodeRow (row_codec.cpp:981) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::parser::Parser::ParseInsert (parser.cpp:2751) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::NormalizeInsertRows (command_dispatcher.cpp:8051) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 9 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::ReadBorrow::Position (read_borrow.hpp:119) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:688) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 4 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::KwpSession::SendReady (kwp_session.cpp:441) <- __libcpp_operator_new` | 1 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::CommandDispatcher::LogInsert (command_dispatcher.cpp:9301) <- __libcpp_operator_new` | 44 B | kds_alloc_censu | 4 | 7,947 | 0.993 | 7947 | 0 | 8 |
| other | `kds::server::KwpSession::OnExecute (kwp_session.cpp:829) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 4 | 7,920 | 0.990 | 7894 | 18 | 4 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:650) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 4 | 7,920 | 0.990 | 7894 | 18 | 4 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:719) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 4 | 7,920 | 0.990 | 7902 | 18 | 4 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 57 B | kds_alloc_censu | 4 | 7,200 | 0.900 | 7200 | 0 | 4 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 7 B | kds_alloc_censu | 4 | 6,400 | 0.800 | 6400 | 0 | 8 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 92 B | kds_alloc_censu | 4 | 3,546 | 0.443 | 3546 | 0 | 8 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 62 B | kds_alloc_censu | 4 | 3,546 | 0.443 | 3546 | 0 | 8 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 46 B | kds_alloc_censu | 4 | 3,546 | 0.443 | 3546 | 0 | 8 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 94 B | kds_alloc_censu | 4 | 3,432 | 0.429 | 3432 | 0 | 8 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 63 B | kds_alloc_censu | 4 | 3,432 | 0.429 | 3432 | 0 | 8 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 47 B | kds_alloc_censu | 4 | 3,432 | 0.429 | 3432 | 0 | 8 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 11 B | kds_alloc_censu | 4 | 3,200 | 0.400 | 3200 | 0 | 4 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 4 | 2,792 | 0.349 | 1386 | 1406 | 8 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 1,600 | 0.200 | 1600 | 0 | 7 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 160 B | kds_alloc_censu | 4 | 1,503 | 0.188 | 445 | 1058 | 8 |
| other | `kds::btree::CollectKeyed (btree.cpp:769) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 3 | 1,162 | 0.145 | 1162 | 0 | 3 |
| other | `kds::wal::FileLogDevice::SyncTimed (file_log_device.cpp:767) <- __libcpp_operator_new` | 16 B | kds-wal-writer | 1 | 977 | 0.122 | 977 | 0 | 1 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 320 B | kds_alloc_censu | 4 | 912 | 0.114 | 288 | 624 | 8 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 55 B | kds_alloc_censu | 4 | 720 | 0.090 | 720 | 0 | 4 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 96 B | kds_alloc_censu | 4 | 635 | 0.079 | 635 | 0 | 7 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 4 | 635 | 0.079 | 635 | 0 | 7 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 635 | 0.079 | 635 | 0 | 7 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 90 B | kds_alloc_censu | 4 | 387 | 0.048 | 387 | 0 | 8 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 61 B | kds_alloc_censu | 4 | 387 | 0.048 | 387 | 0 | 8 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 45 B | kds_alloc_censu | 4 | 387 | 0.048 | 387 | 0 | 8 |

## cores = 4, n = 1000, named (752 statements, 8 sessions, table overflow 0)

| kind | site | size | thread name | threads | allocs | / stmt | freed same thread | freed other thread | stacks |
|---|---|---|---|---|---|---|---|---|---|
| frame | `kds::server::CommandDispatcher::DispatchAsync` | 1,536 B | kds_alloc_censu | 4 | 752 | 1.000 | 752 | 0 | 7 |
| frame | `kds::server::CommandDispatcher::AwaitStatementWaits [ramp inlined]` | 352 B | kds_alloc_censu | 4 | 752 | 1.000 | 752 | 0 | 8 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 4 | 1,504 | 2.000 | 1504 | 0 | 8 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 4 | 1,116 | 1.484 | 1100 | 16 | 8 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 9 B | kds_alloc_censu | 4 | 1,104 | 1.468 | 1104 | 0 | 4 |
| other | `kds::parser::AstValue* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 320 B | kds_alloc_censu | 4 | 752 | 1.000 | 752 | 0 | 8 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:736) <- __libcpp_operator_new` | 312 B | kds_alloc_censu | 4 | 752 | 1.000 | 744 | 8 | 4 |
| other | `kds::txn::TransactionManager::Begin (manager.cpp:146) <- make_unique` | 168 B | kds_alloc_censu | 4 | 752 | 1.000 | 752 | 0 | 8 |
| other | `kds::server::TcpServer::SubmitStatement (tcp_server.cpp:840) <- std::__ndk1::unique_ptr std::__ndk1::make_unique[abi:ne210000]` | 160 B | kds_alloc_censu | 4 | 752 | 1.000 | 752 | 0 | 7 |
| other | `kds::server::CommandDispatcher::InsertOneRow (command_dispatcher.cpp:11109) <- __libcpp_operator_new` | 160 B | kds_alloc_censu | 4 | 752 | 1.000 | 752 | 0 | 8 |
| other | `kds::parser::AstValue* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 160 B | kds_alloc_censu | 4 | 752 | 1.000 | 752 | 0 | 8 |
| other | `kds::parser::AstValue* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 4 | 752 | 1.000 | 752 | 0 | 8 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 4 | 752 | 1.000 | 752 | 0 | 4 |
| other | `kds::txn::TrailEntry* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 4 | 752 | 1.000 | 752 | 0 | 8 |
| other | `kds::server::KwpSession::OnStatementComplete (kwp_session.cpp:924) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 752 | 1.000 | 752 | 0 | 8 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:650) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 752 | 1.000 | 736 | 8 | 4 |
| other | `kds::server::KwpSession::OnExecute (kwp_session.cpp:829) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 752 | 1.000 | 736 | 8 | 4 |
| other | `kds::server::CommandDispatcher::InsertOneRow::$_4::operator (command_dispatcher.cpp:11260) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 752 | 1.000 | 752 | 0 | 8 |
| other | `kds::txn::UndoLog::LogUndoWrite (undo_log.cpp:55) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 752 | 1.000 | 752 | 0 | 4 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:719) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 752 | 1.000 | 744 | 8 | 4 |
| other | `kds::storage::PageRef* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 4 | 752 | 1.000 | 752 | 0 | 9 |
| other | `kds::txn::InstanceVisibility::PublishCommit (instance_visibility.cpp:340) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 4 | 752 | 1.000 | 121 | 291 | 4 |
| other | `kds::txn::UndoLog::LogUndoWrite (undo_log.cpp:52) <- __libcpp_operator_new` | 28 B | kds_alloc_censu | 4 | 752 | 1.000 | 752 | 0 | 4 |
| other | `kds::parser::Parser::ParseInsert (parser.cpp:2751) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 4 | 752 | 1.000 | 752 | 0 | 8 |
| other | `kds::exec::EncodeRow (row_codec.cpp:981) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 4 | 752 | 1.000 | 752 | 0 | 8 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 4 | 752 | 1.000 | 752 | 0 | 4 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 9 B | kds_alloc_censu | 4 | 752 | 1.000 | 752 | 0 | 8 |
| other | `kds::server::ReadBorrow::Position (read_borrow.hpp:119) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 752 | 1.000 | 752 | 0 | 8 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 752 | 1.000 | 752 | 0 | 4 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:688) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 752 | 1.000 | 752 | 0 | 4 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 4 B | kds_alloc_censu | 4 | 752 | 1.000 | 752 | 0 | 8 |
| other | `kds::server::KwpSession::SendReady (kwp_session.cpp:441) <- __libcpp_operator_new` | 1 B | kds_alloc_censu | 4 | 752 | 1.000 | 752 | 0 | 8 |
| other | `kds::server::CommandDispatcher::LogInsert (command_dispatcher.cpp:9301) <- __libcpp_operator_new` | 44 B | kds_alloc_censu | 4 | 749 | 0.996 | 749 | 0 | 8 |
| other | `kds::server::CommandDispatcher::InsertParsed (command_dispatcher.cpp:10504) <- (shared library)` | 48 B | kds_alloc_censu | 4 | 748 | 0.995 | 748 | 0 | 8 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 6 B | kds_alloc_censu | 4 | 552 | 0.734 | 552 | 0 | 8 |
| other | `kds::btree::CollectKeyed (btree.cpp:769) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 498 | 0.662 | 498 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 10 B | kds_alloc_censu | 3 | 400 | 0.532 | 400 | 0 | 3 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 50 B | kds_alloc_censu | 4 | 388 | 0.516 | 388 | 0 | 4 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 92 B | kds_alloc_censu | 4 | 367 | 0.488 | 367 | 0 | 8 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 62 B | kds_alloc_censu | 4 | 367 | 0.488 | 367 | 0 | 8 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 46 B | kds_alloc_censu | 4 | 367 | 0.488 | 367 | 0 | 8 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 4 | 364 | 0.484 | 257 | 107 | 8 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 49 B | kds_alloc_censu | 4 | 330 | 0.439 | 330 | 0 | 4 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 90 B | kds_alloc_censu | 4 | 234 | 0.311 | 234 | 0 | 8 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 61 B | kds_alloc_censu | 4 | 234 | 0.311 | 234 | 0 | 8 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 45 B | kds_alloc_censu | 4 | 234 | 0.311 | 234 | 0 | 8 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 7 B | kds_alloc_censu | 3 | 200 | 0.266 | 200 | 0 | 6 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 160 B | kds_alloc_censu | 4 | 114 | 0.152 | 32 | 82 | 8 |
| other | `kds::wal::FileLogDevice::SyncTimed (file_log_device.cpp:767) <- __libcpp_operator_new` | 16 B | kds-wal-writer | 1 | 100 | 0.133 | 100 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 94 B | kds_alloc_censu | 4 | 93 | 0.124 | 93 | 0 | 8 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 63 B | kds_alloc_censu | 4 | 93 | 0.124 | 93 | 0 | 8 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 47 B | kds_alloc_censu | 4 | 93 | 0.124 | 93 | 0 | 8 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 88 B | kds_alloc_censu | 4 | 53 | 0.070 | 53 | 0 | 7 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 60 B | kds_alloc_censu | 4 | 53 | 0.070 | 53 | 0 | 7 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 44 B | kds_alloc_censu | 4 | 53 | 0.070 | 53 | 0 | 7 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 320 B | kds_alloc_censu | 4 | 47 | 0.062 | 15 | 32 | 7 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 30 | 0.040 | 30 | 0 | 4 |

## cores = 4, n = 1000, ixinsert (8000 statements, 8 sessions, table overflow 0)

| kind | site | size | thread name | threads | allocs | / stmt | freed same thread | freed other thread | stacks |
|---|---|---|---|---|---|---|---|---|---|
| frame | `kds::server::CommandDispatcher::DispatchAsync` | 1,536 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| frame | `kds::server::CommandDispatcher::AwaitStatementWaits [ramp inlined]` | 352 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 4 | 16,000 | 2.000 | 16000 | 0 | 8 |
| other | `kds::storage::PageRef* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 4 | 16,000 | 2.000 | 16000 | 0 | 23 |
| other | `kds::catalog::Schema::FindColumn (schema.cpp:52) <- __libcpp_operator_new` | 2 B | kds_alloc_censu | 4 | 16,000 | 2.000 | 16000 | 0 | 8 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 10 B | kds_alloc_censu | 4 | 12,800 | 1.600 | 12800 | 0 | 4 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 4 | 10,429 | 1.304 | 10276 | 153 | 8 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:736) <- __libcpp_operator_new` | 312 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 7974 | 26 | 4 |
| other | `kds::server::NormalizeInsertRows (command_dispatcher.cpp:8051) <- __libcpp_operator_new` | 240 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::txn::TransactionManager::Begin (manager.cpp:146) <- make_unique` | 168 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::TcpServer::SubmitStatement (tcp_server.cpp:840) <- std::__ndk1::unique_ptr std::__ndk1::make_unique[abi:ne210000]` | 160 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::parser::AstValue* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 160 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::catalog::LogCatRow (catalog.cpp:283) <- __libcpp_operator_new` | 128 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::parser::AstValue* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::parser::IndexColumnRef* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::txn::TrailEntry* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 57 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::KwpSession::OnExecute (kwp_session.cpp:829) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 7966 | 26 | 4 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:650) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 7966 | 26 | 4 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:719) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 7974 | 26 | 4 |
| other | `kds::server::KwpSession::OnStatementComplete (kwp_session.cpp:924) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::NormalizeInsertRows (command_dispatcher.cpp:8051) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::parser::Parser::ParseDeclaredColumnList (parser.cpp:2095) <- (shared library)` | 48 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::CommandDispatcher::InsertOneRow::$_4::operator (command_dispatcher.cpp:11260) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::CommandDispatcher::InsertParsed (command_dispatcher.cpp:10504) <- (shared library)` | 48 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::txn::UndoLog::LogUndoWrite (undo_log.cpp:55) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::parser::Parser::ParseDeclaredColumnList (parser.cpp:2125) <- (shared library)` | 48 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::parser::IndexColumnRef* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::txn::InstanceVisibility::PublishCommit (instance_visibility.cpp:340) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 531 | 5680 | 4 |
| other | `kds::txn::UndoLog::LogUndoWrite (undo_log.cpp:52) <- __libcpp_operator_new` | 28 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::exec::EncodeRow (row_codec.cpp:981) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::parser::Parser::ParseInsert (parser.cpp:2751) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::NormalizeInsertRows (command_dispatcher.cpp:8051) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::AppendIndexEntry (index_maintain.cpp:255) <- __libcpp_operator_new` | 17 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 9 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::ReadBorrow::Position (read_borrow.hpp:119) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:688) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 4 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::KwpSession::SendReady (kwp_session.cpp:441) <- __libcpp_operator_new` | 1 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::CommandDispatcher::LogIndexWrite (command_dispatcher.cpp:9157) <- __libcpp_operator_new` | 21 B | kds_alloc_censu | 4 | 7,972 | 0.997 | 7972 | 0 | 4 |
| other | `kds::server::CommandDispatcher::LogInsert (command_dispatcher.cpp:9301) <- __libcpp_operator_new` | 44 B | kds_alloc_censu | 4 | 7,948 | 0.994 | 7948 | 0 | 8 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 7 B | kds_alloc_censu | 4 | 6,400 | 0.800 | 6400 | 0 | 8 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 92 B | kds_alloc_censu | 4 | 3,533 | 0.442 | 3533 | 0 | 8 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 62 B | kds_alloc_censu | 4 | 3,533 | 0.442 | 3533 | 0 | 8 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 46 B | kds_alloc_censu | 4 | 3,533 | 0.442 | 3533 | 0 | 8 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 94 B | kds_alloc_censu | 4 | 3,432 | 0.429 | 3432 | 0 | 8 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 63 B | kds_alloc_censu | 4 | 3,432 | 0.429 | 3432 | 0 | 8 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 47 B | kds_alloc_censu | 4 | 3,432 | 0.429 | 3432 | 0 | 8 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 11 B | kds_alloc_censu | 4 | 3,200 | 0.400 | 3200 | 0 | 4 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 4 | 2,429 | 0.304 | 1204 | 1225 | 8 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 1,600 | 0.200 | 1600 | 0 | 8 |
| other | `kds::btree::CollectKeyed (btree.cpp:769) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 3 | 1,328 | 0.166 | 1328 | 0 | 3 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 160 B | kds_alloc_censu | 4 | 1,285 | 0.161 | 380 | 905 | 8 |
| other | `kds::wal::FileLogDevice::SyncTimed (file_log_device.cpp:767) <- __libcpp_operator_new` | 16 B | kds-wal-writer | 1 | 964 | 0.120 | 963 | 0 | 1 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 320 B | kds_alloc_censu | 4 | 856 | 0.107 | 270 | 586 | 8 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 96 B | kds_alloc_censu | 4 | 639 | 0.080 | 639 | 0 | 8 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 4 | 639 | 0.080 | 639 | 0 | 8 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 639 | 0.080 | 639 | 0 | 8 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 90 B | kds_alloc_censu | 4 | 396 | 0.050 | 396 | 0 | 8 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 61 B | kds_alloc_censu | 4 | 396 | 0.050 | 396 | 0 | 8 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 45 B | kds_alloc_censu | 4 | 396 | 0.050 | 396 | 0 | 8 |
| other | `kds::storage::DevicePageStore::WriteBack (device_page_store.cpp:2359) <- __libcpp_operator_new` | 128 B | kds_alloc_censu | 4 | 169 | 0.021 | 169 | 0 | 4 |

## cores = 4, n = 1000, update1 (8000 statements, 8 sessions, table overflow 0)

| kind | site | size | thread name | threads | allocs | / stmt | freed same thread | freed other thread | stacks |
|---|---|---|---|---|---|---|---|---|---|
| frame | `kds::server::CommandDispatcher::DispatchAsync` | 1,536 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| frame | `kds::server::CommandDispatcher::AwaitStatementWaits [ramp inlined]` | 352 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::catalog::Schema::FindColumn (schema.cpp:52) <- __libcpp_operator_new` | 2 B | kds_alloc_censu | 4 | 32,000 | 4.000 | 32000 | 0 | 24 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 4 | 16,000 | 2.000 | 16000 | 0 | 8 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 10 B | kds_alloc_censu | 4 | 12,800 | 1.600 | 12800 | 0 | 4 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 4 | 9,478 | 1.185 | 8655 | 823 | 8 |
| other | `kds::parser::Condition* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 456 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:736) <- __libcpp_operator_new` | 312 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 7972 | 28 | 4 |
| other | `kds::server::CommandDispatcher::UpdateParsed (command_dispatcher.cpp:16792) <- __libcpp_operator_new` | 240 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::CommandDispatcher::WriteWalk::WriteWalk (command_dispatcher.cpp:15874) <- __libcpp_operator_new` | 240 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::txn::TransactionManager::Begin (manager.cpp:146) <- make_unique` | 168 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::TcpServer::SubmitStatement (tcp_server.cpp:840) <- std::__ndk1::unique_ptr std::__ndk1::make_unique[abi:ne210000]` | 160 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::parser::Assignment* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 128 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::exec::StepPredicate* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 120 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::exec::CompileAssignments (step_compiler.cpp:2700) <- __libcpp_operator_new` | 104 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::CommandDispatcher::UpdateParsed (command_dispatcher.cpp:16755) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::OneRelationScope (step_compiler.cpp:2796) <- __libcpp_operator_new` | 72 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::txn::UndoLog::LogUndoWrite (undo_log.cpp:55) <- __libcpp_operator_new` | 72 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::txn::TrailEntry* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::txn::UndoLog::LogUndoWrite (undo_log.cpp:52) <- __libcpp_operator_new` | 52 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::CommandDispatcher::UpdateParsed::$_6::operator (command_dispatcher.cpp:17128) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::CommandDispatcher::UpdateParsed::$_6::operator (command_dispatcher.cpp:17261) <- __libcpp_operator_new` | 44 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::txn::InstanceVisibility::PublishCommit (instance_visibility.cpp:340) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 649 | 4140 | 4 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 29 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 26 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::CommandDispatcher::WriteWalk::Judge (command_dispatcher.cpp:15937) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::exec::EncodeAssigned (row_codec.cpp:1032) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::txn::TransactionManager::NoteOverwrite (manager.cpp:241) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::CommandDispatcher::UpdateParsed (command_dispatcher.cpp:16756) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 13 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 9 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::CompileAssignments (step_compiler.cpp:2717) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::CommandDispatcher::WriteWalk::WriteWalk (command_dispatcher.cpp:15873) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::ReadBorrow::Position (read_borrow.hpp:119) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::ChainFrame::Open (chain_frame.hpp:48) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:688) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 4 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::KwpSession::SendReady (kwp_session.cpp:441) <- __libcpp_operator_new` | 1 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::KwpSession::OnExecute (kwp_session.cpp:829) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 4 | 7,195 | 0.899 | 7163 | 24 | 4 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:650) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 4 | 7,195 | 0.899 | 7163 | 24 | 4 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:719) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 4 | 7,195 | 0.899 | 7171 | 24 | 4 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 7 B | kds_alloc_censu | 4 | 6,400 | 0.800 | 6400 | 0 | 8 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 54 B | kds_alloc_censu | 4 | 3,601 | 0.450 | 3601 | 0 | 4 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 55 B | kds_alloc_censu | 4 | 3,594 | 0.449 | 3594 | 0 | 4 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 11 B | kds_alloc_censu | 4 | 3,200 | 0.400 | 3200 | 0 | 4 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 1,600 | 0.200 | 1600 | 0 | 7 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 4 | 1,478 | 0.185 | 636 | 842 | 8 |
| other | `kds::wal::FileLogDevice::SyncTimed (file_log_device.cpp:767) <- __libcpp_operator_new` | 16 B | kds-wal-writer | 1 | 1,100 | 0.138 | 1100 | 0 | 1 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 160 B | kds_alloc_censu | 4 | 1,009 | 0.126 | 275 | 734 | 8 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:650) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 805 | 0.101 | 801 | 4 | 4 |
| other | `kds::server::KwpSession::OnExecute (kwp_session.cpp:829) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 805 | 0.101 | 801 | 4 | 4 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:719) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 805 | 0.101 | 801 | 4 | 4 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 53 B | kds_alloc_censu | 4 | 703 | 0.088 | 703 | 0 | 4 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 320 B | kds_alloc_censu | 4 | 566 | 0.071 | 148 | 418 | 8 |

## cores = 4, n = 1000, named_point (8000 statements, 8 sessions, table overflow 0)

| kind | site | size | thread name | threads | allocs | / stmt | freed same thread | freed other thread | stacks |
|---|---|---|---|---|---|---|---|---|---|
| frame | `kds::server::CommandDispatcher::DispatchAsync` | 1,536 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| frame | `kds::exec::ExecuteChain [ramp inlined]` | 1,304 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| frame | `kds::exec::ChainRunner::RunStep [ramp inlined]` | 416 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| frame | `kds::exec::ChainRunner::Run [ramp inlined]` | 376 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| frame | `kds::server::CommandDispatcher::AwaitStatementWaits [ramp inlined]` | 352 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| frame | `kds::exec::ChainRunner::RunPointStep [ramp inlined]` | 184 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::ChainRunner::Run (step_vm.cpp:302) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 16,000 | 2.000 | 16000 | 0 | 16 |
| other | `kds::server::CommandDispatcher::HandleSelect (command_dispatcher.cpp:13352) <- __libcpp_operator_new` | 2,448 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::parser::SelectStmt::SelectStmt (ast.hpp:782) <- __libcpp_operator_new` | 456 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:736) <- __libcpp_operator_new` | 312 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 7990 | 10 | 4 |
| other | `kds::exec::ChainRunner::Run (step_vm.cpp:303) <- __libcpp_operator_new` | 240 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::parser::Bind (kept_parse.cpp:256) <- __libcpp_operator_new` | 176 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 7990 | 10 | 4 |
| other | `kds::server::TcpServer::SubmitStatement (tcp_server.cpp:840) <- std::__ndk1::unique_ptr std::__ndk1::make_unique[abi:ne210000]` | 160 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::DescribeFields (command_dispatcher.cpp:9574) <- __libcpp_operator_new` | 120 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::Step::Step (step_chain.hpp:677) <- __libcpp_operator_new` | 120 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 7990 | 5 | 8 |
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
| other | `kds::server::WireResultSink::Batch* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:714) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:153) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::ChainRunner::AcceptTupleAt (step_vm.cpp:3198) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 26 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::parser::Bind (kept_parse.cpp:275) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 7990 | 10 | 4 |
| other | `kds::exec::ChainRunner::AcceptTupleAt (step_vm.cpp:3113) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::parser::Bind (kept_parse.cpp:258) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 7990 | 10 | 4 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 20 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::DescribeStar (command_dispatcher.cpp:9622) <- __libcpp_operator_new` | 18 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:150) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::DescribeStar (command_dispatcher.cpp:9623) <- __libcpp_operator_new` | 12 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::DescribeStar (command_dispatcher.cpp:9624) <- __libcpp_operator_new` | 12 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 10 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 9 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::ReadBorrow::Position (read_borrow.hpp:119) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:149) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::parser::KeptParse::Fill (kept_parse.cpp:242) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::ChainFrame::Open (chain_frame.hpp:48) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 4 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:148) <- __libcpp_operator_new` | 4 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::Step::Step (step_chain.hpp:677) <- __libcpp_operator_new` | 2 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 7990 | 5 | 8 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:146) <- __libcpp_operator_new` | 2 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:146) <- __libcpp_operator_new` | 1 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::parser::Bind (kept_parse.cpp:260) <- __libcpp_operator_new` | 1 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::KwpSession::SendReady (kwp_session.cpp:441) <- __libcpp_operator_new` | 1 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::StepChain::StepChain (step_chain.hpp:1080) <- __libcpp_operator_new` | 704 B | kds_alloc_censu | 4 | 7,990 | 0.999 | 7990 | 0 | 8 |
| other | `kds::exec::StepChain::StepChain (step_chain.hpp:1080) <- __libcpp_operator_new` | 72 B | kds_alloc_censu | 4 | 7,990 | 0.999 | 7990 | 0 | 8 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 51 B | kds_alloc_censu | 4 | 6,400 | 0.800 | 6400 | 0 | 4 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 10 B | kds_alloc_censu | 4 | 6,400 | 0.800 | 6400 | 0 | 4 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 7 B | kds_alloc_censu | 4 | 6,400 | 0.800 | 6400 | 0 | 8 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:718) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 4 | 4,008 | 0.501 | 4003 | 5 | 4 |
| other | `kds::server::KwpSession::OnExecute (kwp_session.cpp:829) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 4 | 4,008 | 0.501 | 4000 | 5 | 4 |
| other | `kds::server::KwpSession::OnExecute (kwp_session.cpp:829) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 3,992 | 0.499 | 3982 | 5 | 4 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:718) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 3,992 | 0.499 | 3987 | 5 | 4 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 4 | 2,806 | 0.351 | 1292 | 1514 | 4 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 52 B | kds_alloc_censu | 4 | 1,600 | 0.200 | 1600 | 0 | 4 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 11 B | kds_alloc_censu | 4 | 1,600 | 0.200 | 1600 | 0 | 4 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 1,600 | 0.200 | 1600 | 0 | 5 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 4 | 1,514 | 0.189 | 435 | 1079 | 4 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 160 B | kds_alloc_censu | 4 | 754 | 0.094 | 256 | 498 | 4 |

## cores = 4, n = 1000, join_point (8000 statements, 8 sessions, table overflow 0)

| kind | site | size | thread name | threads | allocs | / stmt | freed same thread | freed other thread | stacks |
|---|---|---|---|---|---|---|---|---|---|
| frame | `kds::exec::ChainRunner::RunPointStep [ramp inlined]` | 184 B | kds_alloc_censu | 4 | 24,000 | 3.000 | 24000 | 0 | 15 |
| frame | `kds::server::CommandDispatcher::DispatchAsync` | 1,536 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 7 |
| frame | `kds::exec::ExecuteChain [ramp inlined]` | 1,304 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 7 |
| frame | `kds::exec::ChainRunner::RunStep [ramp inlined]` | 416 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 7 |
| frame | `kds::exec::ChainRunner::Run [ramp inlined]` | 376 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 7 |
| frame | `kds::server::CommandDispatcher::AwaitStatementWaits [ramp inlined]` | 352 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 7 |
| other | `kds::catalog::Schema::FindColumn (schema.cpp:52) <- __libcpp_operator_new` | 2 B | kds_alloc_censu | 4 | 64,000 | 8.000 | 64000 | 0 | 16 |
| other | `kds::exec::StepPredicate* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 120 B | kds_alloc_censu | 4 | 32,000 | 4.000 | 32000 | 0 | 8 |
| other | `kds::exec::CompileBound (step_compiler.cpp:3808) <- __libcpp_operator_new` | 6 B | kds_alloc_censu | 4 | 32,000 | 4.000 | 32000 | 0 | 8 |
| other | `kds::exec::CompileBound (step_compiler.cpp:3732) <- (shared library)` | 48 B | kds_alloc_censu | 4 | 24,000 | 3.000 | 24000 | 0 | 4 |
| other | `kds::exec::CompileBound (step_compiler.cpp:4256) <- __libcpp_operator_new` | 2 B | kds_alloc_censu | 4 | 24,000 | 3.000 | 24000 | 0 | 4 |
| other | `kds::exec::ChainRunner::Run (step_vm.cpp:302) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 4 | 16,000 | 2.000 | 16000 | 0 | 14 |
| other | `kds::exec::ChainRunner::Run (step_vm.cpp:302) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 4 | 16,000 | 2.000 | 16000 | 0 | 14 |
| other | `kds::exec::CompileBound (step_compiler.cpp:3808) <- __libcpp_operator_new` | 12 B | kds_alloc_censu | 4 | 16,000 | 2.000 | 16000 | 0 | 4 |
| other | `kds::exec::ChainRunner::Run (step_vm.cpp:302) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 16,000 | 2.000 | 16000 | 0 | 14 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 10 B | kds_alloc_censu | 4 | 12,800 | 1.600 | 12800 | 0 | 4 |
| other | `kds::server::CommandDispatcher::HandleSelect (command_dispatcher.cpp:13352) <- __libcpp_operator_new` | 2,448 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 7 |
| other | `kds::exec::CompileBound (step_compiler.cpp:3722) <- __libcpp_operator_new` | 2,112 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::exec::ChainRunner::Run (step_vm.cpp:303) <- __libcpp_operator_new` | 640 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 7 |
| other | `kds::parser::JoinClause* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 528 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 7 |
| other | `kds::exec::StepPredicate* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 480 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::parser::Condition* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 456 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 7 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:736) <- __libcpp_operator_new` | 312 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 7996 | 4 | 4 |
| other | `kds::exec::CompileBlock (step_compiler.cpp:3096) <- __libcpp_operator_new` | 288 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 7 |
| other | `kds::parser::SelectItem* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 288 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 7 |
| other | `kds::parser::JoinClause* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 264 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 7 |
| other | `kds::exec::StepPredicate* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 240 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::exec::CompileBlock::$_2::operator (step_compiler.cpp:3147) <- __libcpp_operator_new` | 216 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 7 |
| other | `kds::parser::Parser::ParseSelect (parser.cpp:3616) <- __libcpp_operator_new` | 168 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 7 |
| other | `kds::server::TcpServer::SubmitStatement (tcp_server.cpp:840) <- std::__ndk1::unique_ptr std::__ndk1::make_unique[abi:ne210000]` | 160 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 7 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 160 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::parser::SelectItem* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 144 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 7 |
| other | `kds::exec::CompileBlock (step_compiler.cpp:3096) <- __libcpp_operator_new` | 144 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 7 |
| other | `kds::exec::ChainRunner::AcceptTupleAt (step_vm.cpp:3198) <- __libcpp_operator_new` | 128 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::DescribeFields (command_dispatcher.cpp:9574) <- __libcpp_operator_new` | 120 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 7 |
| other | `kds::exec::CompileBound (step_compiler.cpp:3808) <- __libcpp_operator_new` | 96 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2638) <- __libcpp_operator_new` | 96 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:153) <- __libcpp_operator_new` | 88 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 7 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 73 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 7 |
| other | `kds::parser::SelectItem* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 72 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 7 |
| other | `kds::exec::CompileBlock (step_compiler.cpp:3096) <- __libcpp_operator_new` | 72 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 7 |
| other | `kds::exec::ChainRunner::AcceptTupleAt (step_vm.cpp:3198) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::exec::ScanKernelTerm* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::WireResultSink::EncodeProjectedRow (kwp_session.cpp:302) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::exec::CompileBound (step_compiler.cpp:3808) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2638) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 46 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 7 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:153) <- __libcpp_operator_new` | 44 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 7 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::WireResultSink::Seal (kwp_session.cpp:359) <- __libcpp_operator_new` | 38 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 7 |
| other | `kds::server::WireResultSink::Emit (kwp_session.cpp:350) <- __libcpp_operator_new` | 36 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::WireResultSink::EncodeProjectedRow (kwp_session.cpp:292) <- __libcpp_operator_new` | 36 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::exec::CompileBlock::$_2::operator (step_compiler.cpp:3155) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 7 |
| other | `kds::server::WireResultSink::Batch* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 7 |
| other | `kds::exec::CompileBlock (step_compiler.cpp:3057) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 7 |
| other | `kds::server::ReadBorrow::Position (read_borrow.hpp:119) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 7 |
| other | `kds::parser::Parser::CheckDistinctBindings (parser.cpp:3436) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 7 |
| other | `kds::exec::ChainRunner::AcceptTupleAt (step_vm.cpp:3198) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 26 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 7 |
| other | `kds::exec::CompileBlock (step_compiler.cpp:3171) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 7 |
| other | `kds::exec::CompileBlock (step_compiler.cpp:3169) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 7 |
| other | `kds::exec::ChainFrame::Open (chain_frame.hpp:48) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 7 |
| other | `kds::exec::ChainRunner::AcceptTupleAt (step_vm.cpp:3113) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2638) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::exec::CompileBound (step_compiler.cpp:3808) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2637) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:150) <- __libcpp_operator_new` | 22 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 7 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 20 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 7 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2640) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::ReadBorrow::Position (read_borrow.hpp:119) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 7 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2641) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::exec::CompileBlock (step_compiler.cpp:3057) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 7 |
| other | `kds::exec::CompileBlock::$_2::operator (step_compiler.cpp:3155) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 7 |
| other | `kds::parser::Parser::CheckDistinctBindings (parser.cpp:3436) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 7 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2637) <- __libcpp_operator_new` | 12 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:149) <- __libcpp_operator_new` | 11 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 7 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 10 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 7 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 9 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 7 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::parser::Parser::CheckDistinctBindings (parser.cpp:3435) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 7 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2641) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::ReadBorrow::Position (read_borrow.hpp:119) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 7 |
| other | `kds::exec::CompileBlock (step_compiler.cpp:3056) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 7 |
| other | `kds::exec::CompileBlock::$_2::operator (step_compiler.cpp:3155) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 7 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:688) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2640) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2637) <- __libcpp_operator_new` | 6 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:148) <- __libcpp_operator_new` | 4 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 7 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 4 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 7 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2641) <- __libcpp_operator_new` | 4 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2640) <- __libcpp_operator_new` | 4 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:146) <- __libcpp_operator_new` | 2 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 7 |
| other | `kds::server::KwpSession::SendReady (kwp_session.cpp:441) <- __libcpp_operator_new` | 1 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 7 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:146) <- __libcpp_operator_new` | 1 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 7 |
| other | `kds::server::KwpSession::OnExecute (kwp_session.cpp:829) <- __libcpp_operator_new` | 192 B | kds_alloc_censu | 4 | 7,927 | 0.991 | 7915 | 4 | 4 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:650) <- __libcpp_operator_new` | 192 B | kds_alloc_censu | 4 | 7,927 | 0.991 | 7915 | 4 | 4 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:719) <- __libcpp_operator_new` | 192 B | kds_alloc_censu | 4 | 7,927 | 0.991 | 7923 | 4 | 4 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 191 B | kds_alloc_censu | 4 | 7,169 | 0.896 | 7169 | 0 | 4 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 7 B | kds_alloc_censu | 4 | 6,400 | 0.800 | 6400 | 0 | 7 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 11 B | kds_alloc_censu | 4 | 3,200 | 0.400 | 3200 | 0 | 4 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 4 | 2,553 | 0.319 | 648 | 1905 | 4 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 4 | 1,905 | 0.238 | 249 | 1656 | 4 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 160 B | kds_alloc_censu | 4 | 1,602 | 0.200 | 391 | 1211 | 4 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 1,600 | 0.200 | 1600 | 0 | 6 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 190 B | kds_alloc_censu | 4 | 747 | 0.093 | 747 | 0 | 4 |

## cores = 4, n = 1000, range201 (8000 statements, 8 sessions, table overflow 0)

| kind | site | size | thread name | threads | allocs | / stmt | freed same thread | freed other thread | stacks |
|---|---|---|---|---|---|---|---|---|---|
| frame | `kds::server::CommandDispatcher::DispatchAsync` | 1,536 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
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
| other | `kds::server::CommandDispatcher::HandleSelect (command_dispatcher.cpp:13352) <- __libcpp_operator_new` | 2,448 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::WireResultSink::Emit (kwp_session.cpp:350) <- __libcpp_operator_new` | 2,304 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::WireResultSink::Emit (kwp_session.cpp:350) <- __libcpp_operator_new` | 1,152 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::parser::BoolExpr* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 976 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::parser::Condition* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 912 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::exec::CompileBound (step_compiler.cpp:3722) <- __libcpp_operator_new` | 704 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::WireResultSink::Emit (kwp_session.cpp:350) <- __libcpp_operator_new` | 576 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::parser::BoolExpr* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 488 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::parser::Condition* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 456 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:736) <- __libcpp_operator_new` | 312 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 7984 | 16 | 4 |
| other | `kds::server::WireResultSink::Emit (kwp_session.cpp:350) <- __libcpp_operator_new` | 288 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::ChainRunner::Run (step_vm.cpp:303) <- __libcpp_operator_new` | 240 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::TcpServer::SubmitStatement (tcp_server.cpp:840) <- std::__ndk1::unique_ptr std::__ndk1::make_unique[abi:ne210000]` | 160 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::WireResultSink::Emit (kwp_session.cpp:350) <- __libcpp_operator_new` | 144 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::ScanKernelTerm* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 128 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::DescribeFields (command_dispatcher.cpp:9574) <- __libcpp_operator_new` | 120 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2646) <- __libcpp_operator_new` | 96 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::WireResultSink::Emit (kwp_session.cpp:350) <- __libcpp_operator_new` | 72 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::CompileBlock (step_compiler.cpp:3096) <- __libcpp_operator_new` | 72 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::ScanKernelTerm* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:719) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 7984 | 16 | 4 |
| other | `kds::server::KwpSession::OnExecute (kwp_session.cpp:829) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 7976 | 16 | 4 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:153) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:650) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 7976 | 16 | 4 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::WireResultSink::EncodeProjectedRow (kwp_session.cpp:302) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2646) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::WireResultSink::Emit (kwp_session.cpp:350) <- __libcpp_operator_new` | 36 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::WireResultSink::Batch* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::ChainRunner::AcceptTupleAt (step_vm.cpp:3198) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:153) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 26 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::ChainRunner::AcceptTupleAt (step_vm.cpp:3113) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2646) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 20 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::DescribeStar (command_dispatcher.cpp:9622) <- __libcpp_operator_new` | 18 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:150) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::DescribeStar (command_dispatcher.cpp:9623) <- __libcpp_operator_new` | 12 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::DescribeStar (command_dispatcher.cpp:9624) <- __libcpp_operator_new` | 12 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 10 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 9 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:149) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::parser::Parser::CheckDistinctBindings (parser.cpp:3435) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::ReadBorrow::Position (read_borrow.hpp:119) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::CompileBlock (step_compiler.cpp:3056) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:688) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::exec::ChainFrame::Open (chain_frame.hpp:48) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 4 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:148) <- __libcpp_operator_new` | 4 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:146) <- __libcpp_operator_new` | 2 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::CompileBound (step_compiler.cpp:4256) <- __libcpp_operator_new` | 2 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:146) <- __libcpp_operator_new` | 1 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::KwpSession::SendReady (kwp_session.cpp:441) <- __libcpp_operator_new` | 1 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 7 B | kds_alloc_censu | 4 | 6,400 | 0.800 | 6400 | 0 | 8 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 11 B | kds_alloc_censu | 4 | 3,200 | 0.400 | 3200 | 0 | 4 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 67 B | kds_alloc_censu | 4 | 2,991 | 0.374 | 2991 | 0 | 4 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 65 B | kds_alloc_censu | 4 | 2,527 | 0.316 | 2527 | 0 | 4 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 66 B | kds_alloc_censu | 4 | 1,984 | 0.248 | 1984 | 0 | 4 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 1,600 | 0.200 | 1600 | 0 | 5 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 4 | 467 | 0.058 | 467 | 0 | 4 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 4 | 281 | 0.035 | 64 | 217 | 4 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 4 | 217 | 0.027 | 22 | 195 | 4 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 160 B | kds_alloc_censu | 4 | 189 | 0.024 | 59 | 130 | 4 |

## cores = 4, n = 1000, update1_group (8000 statements, 8 sessions, table overflow 0)

| kind | site | size | thread name | threads | allocs | / stmt | freed same thread | freed other thread | stacks |
|---|---|---|---|---|---|---|---|---|---|
| frame | `kds::server::CommandDispatcher::DispatchAsync` | 1,536 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| frame | `kds::server::CommandDispatcher::AwaitStatementWaits [ramp inlined]` | 352 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::catalog::Schema::FindColumn (schema.cpp:52) <- __libcpp_operator_new` | 2 B | kds_alloc_censu | 4 | 32,000 | 4.000 | 32000 | 0 | 24 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 4 | 16,000 | 2.000 | 16000 | 0 | 8 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 10 B | kds_alloc_censu | 4 | 12,800 | 1.600 | 12800 | 0 | 4 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 4 | 9,684 | 1.210 | 8697 | 987 | 8 |
| other | `kds::parser::Condition* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 456 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:736) <- __libcpp_operator_new` | 312 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 7986 | 14 | 4 |
| other | `kds::server::CommandDispatcher::UpdateParsed (command_dispatcher.cpp:16792) <- __libcpp_operator_new` | 240 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::CommandDispatcher::WriteWalk::WriteWalk (command_dispatcher.cpp:15874) <- __libcpp_operator_new` | 240 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::txn::TransactionManager::Begin (manager.cpp:146) <- make_unique` | 168 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::TcpServer::SubmitStatement (tcp_server.cpp:840) <- std::__ndk1::unique_ptr std::__ndk1::make_unique[abi:ne210000]` | 160 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::parser::Assignment* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 128 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::exec::StepPredicate* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 120 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::exec::CompileAssignments (step_compiler.cpp:2700) <- __libcpp_operator_new` | 104 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::CommandDispatcher::UpdateParsed (command_dispatcher.cpp:16755) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::OneRelationScope (step_compiler.cpp:2796) <- __libcpp_operator_new` | 72 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::txn::UndoLog::LogUndoWrite (undo_log.cpp:55) <- __libcpp_operator_new` | 72 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::txn::TrailEntry* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::txn::UndoLog::LogUndoWrite (undo_log.cpp:52) <- __libcpp_operator_new` | 52 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::CommandDispatcher::UpdateParsed::$_6::operator (command_dispatcher.cpp:17128) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:650) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 7978 | 14 | 4 |
| other | `kds::server::KwpSession::OnExecute (kwp_session.cpp:829) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 7978 | 14 | 4 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:719) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 7986 | 14 | 4 |
| other | `kds::server::CommandDispatcher::UpdateParsed::$_6::operator (command_dispatcher.cpp:17261) <- __libcpp_operator_new` | 44 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::txn::InstanceVisibility::PublishCommit (instance_visibility.cpp:340) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 3024 | 1445 | 4 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 29 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 26 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::EncodeAssigned (row_codec.cpp:1032) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::CommandDispatcher::WriteWalk::Judge (command_dispatcher.cpp:15937) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::txn::TransactionManager::NoteOverwrite (manager.cpp:241) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::CommandDispatcher::UpdateParsed (command_dispatcher.cpp:16756) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 13 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 9 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::CompileAssignments (step_compiler.cpp:2717) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::CommandDispatcher::WriteWalk::WriteWalk (command_dispatcher.cpp:15873) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::ReadBorrow::Position (read_borrow.hpp:119) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::exec::ChainFrame::Open (chain_frame.hpp:48) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:688) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 4 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 4 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::server::KwpSession::SendReady (kwp_session.cpp:441) <- __libcpp_operator_new` | 1 B | kds_alloc_censu | 4 | 8,000 | 1.000 | 8000 | 0 | 8 |
| other | `kds::wal::FileLogDevice::SyncTimed (file_log_device.cpp:767) <- __libcpp_operator_new` | 16 B | kds-wal-writer | 1 | 7,075 | 0.884 | 7075 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 7 B | kds_alloc_censu | 4 | 6,400 | 0.800 | 6400 | 0 | 8 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 50 B | kds_alloc_censu | 4 | 3,601 | 0.450 | 3601 | 0 | 4 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 51 B | kds_alloc_censu | 4 | 3,594 | 0.449 | 3594 | 0 | 4 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 11 B | kds_alloc_censu | 4 | 3,200 | 0.400 | 3200 | 0 | 4 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 4 | 1,684 | 0.210 | 652 | 1032 | 8 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 4 | 1,600 | 0.200 | 1600 | 0 | 7 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 160 B | kds_alloc_censu | 4 | 1,199 | 0.150 | 271 | 928 | 8 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 49 B | kds_alloc_censu | 4 | 703 | 0.088 | 703 | 0 | 4 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 320 B | kds_alloc_censu | 4 | 693 | 0.087 | 184 | 509 | 8 |
