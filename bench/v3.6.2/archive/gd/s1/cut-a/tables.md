Run started 2026-12-02 17:53:48 UTC, 88.8 s; K = 1000 statements a session, warm-up 200.

## Per statement, by shape

Every site of a window, listed below or not.

| cores | rows | shape | statements | frames a statement | other allocations a statement | all a statement | frame bytes a statement | all bytes a statement | bytes a statement at listed sites | frees on another thread | of them frames | frames not freed in the window |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| 1 | - | idle 2.0 s | 0 | 0 frames in all | 2 allocations in all | 2 in all | - | - | - | 0 frees | 0 frames | 0 frames |
| 1 | 1,000 | `point` | 1,000 | 5.01 frames | 59.05 allocations | 64.07 allocations | 3,989 B | 18,027 B | 9,938 B | 0 frees | 0 frames | 0 frames |
| 1 | 1,000 | `insert1` | 1,000 | 2.00 frames | 49.29 allocations | 51.29 allocations | 1,888 B | 5,255 B | 4,673 B | 0 frees | 0 frames | 0 frames |
| 1 | 1,000 | `named` | 800 | 2.08 frames | 42.07 allocations | 44.15 allocations | 1,911 B | 9,408 B | 4,522 B | 0 frees | 0 frames | 0 frames |
| 1 | 1,000 | `ixinsert` | 1,000 | 2.08 frames | 52.53 allocations | 54.61 allocations | 1,912 B | 9,105 B | 4,773 B | 0 frees | 0 frames | 0 frames |
| 1 | 1,000 | `update1` | 1,000 | 2.00 frames | 51.28 allocations | 53.28 allocations | 1,888 B | 5,475 B | 5,094 B | 0 frees | 0 frames | 0 frames |
| 1 | 1,000 | `named_point` | 1,000 | 5.01 frames | 57.06 allocations | 62.07 allocations | 3,989 B | 13,802 B | 10,003 B | 0 frees | 0 frames | 0 frames |
| 1 | 1,000 | `join_point` | 1,000 | 5.01 frames | 120.05 allocations | 125.06 allocations | 3,989 B | 20,731 B | 16,754 B | 0 frees | 0 frames | 0 frames |
| 1 | 1,000 | `range201` | 1,000 | 8.04 frames | 274.10 allocations | 282.14 allocations | 4,965 B | 65,063 B | 53,918 B | 0 frees | 0 frames | 0 frames |
| 1 | 10,000 | `point` | 1,000 | 5.02 frames | 59.07 allocations | 64.09 allocations | 3,989 B | 14,078 B | 9,940 B | 0 frees | 0 frames | 0 frames |
| 1 | 10,000 | `insert1` | 1,000 | 2.00 frames | 49.29 allocations | 51.29 allocations | 1,888 B | 5,260 B | 4,680 B | 0 frees | 0 frames | 0 frames |
| 1 | 10,000 | `named` | 1,000 | 2.08 frames | 42.01 allocations | 44.09 allocations | 1,913 B | 9,924 B | 6,041 B | 0 frees | 0 frames | 0 frames |
| 1 | 10,000 | `ixinsert` | 1,000 | 2.12 frames | 52.66 allocations | 54.78 allocations | 1,923 B | 10,632 B | 6,567 B | 0 frees | 0 frames | 0 frames |
| 1 | 10,000 | `update1` | 1,000 | 2.00 frames | 51.28 allocations | 53.28 allocations | 1,888 B | 5,479 B | 5,097 B | 0 frees | 0 frames | 0 frames |
| 1 | 10,000 | `named_point` | 1,000 | 5.00 frames | 57.00 allocations | 62.00 allocations | 3,984 B | 10,392 B | 10,011 B | 0 frees | 0 frames | 0 frames |
| 1 | 10,000 | `join_point` | 1,000 | 5.03 frames | 120.12 allocations | 125.16 allocations | 3,994 B | 25,054 B | 16,767 B | 0 frees | 0 frames | 0 frames |
| 1 | 10,000 | `range201` | 1,000 | 8.03 frames | 274.10 allocations | 282.13 allocations | 4,961 B | 62,373 B | 53,931 B | 0 frees | 0 frames | 0 frames |
| 1 | 1,000 | `update1_group` | 1,000 | 2.00 frames | 52.01 allocations | 54.01 allocations | 1,888 B | 9,786 B | 5,079 B | 0 frees | 0 frames | 0 frames |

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
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:153) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ScanKernelTerm* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::WireResultSink::EncodeProjectedRow (kwp_session.cpp:302) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2646) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnExecute (kwp_session.cpp:829) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 999 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 46 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::WireResultSink::Seal (kwp_session.cpp:359) <- __libcpp_operator_new` | 38 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::WireResultSink::EncodeProjectedRow (kwp_session.cpp:292) <- __libcpp_operator_new` | 36 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::WireResultSink::Emit (kwp_session.cpp:350) <- __libcpp_operator_new` | 36 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ChainRunner::AcceptTupleAt (step_vm.cpp:3201) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:153) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::WireResultSink::Batch* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 26 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ChainRunner::AcceptTupleAt (step_vm.cpp:3116) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2646) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 20 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::DescribeStar (command_dispatcher.cpp:9622) <- __libcpp_operator_new` | 18 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:150) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::DescribeStar (command_dispatcher.cpp:9624) <- __libcpp_operator_new` | 12 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::DescribeStar (command_dispatcher.cpp:9623) <- __libcpp_operator_new` | 12 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 10 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 9 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:688) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ChainFrame::Open (chain_frame.hpp:48) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::ReadBorrow::Position (read_borrow.hpp:119) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:149) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileBlock (step_compiler.cpp:3056) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::Parser::CheckDistinctBindings (parser.cpp:3435) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:148) <- __libcpp_operator_new` | 4 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 4 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:146) <- __libcpp_operator_new` | 2 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::catalog::Schema::FindColumn (schema.cpp:52) <- __libcpp_operator_new` | 2 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileBound (step_compiler.cpp:4256) <- __libcpp_operator_new` | 2 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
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
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::TrailEntry* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::IndexColumnRef* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::NormalizeInsertRows (command_dispatcher.cpp:8051) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::UndoLog::LogUndoWrite (undo_log.cpp:55) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::Parser::ParseDeclaredColumnList (parser.cpp:2125) <- (shared library)` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnStatementComplete (kwp_session.cpp:924) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::CommandDispatcher::InsertParsed (command_dispatcher.cpp:10504) <- (shared library)` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::Parser::ParseDeclaredColumnList (parser.cpp:2095) <- (shared library)` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::CommandDispatcher::InsertOneRow::$_4::operator (command_dispatcher.cpp:11260) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::IndexColumnRef* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::InstanceVisibility::PublishCommit (instance_visibility.cpp:340) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 918 | 0 | 1 |
| other | `kds::storage::PageRef* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 2 |
| other | `kds::txn::UndoLog::LogUndoWrite (undo_log.cpp:52) <- __libcpp_operator_new` | 28 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::Parser::ParseInsert (parser.cpp:2751) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::NormalizeInsertRows (command_dispatcher.cpp:8051) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::EncodeRow (row_codec.cpp:981) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 9 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:688) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::ReadBorrow::Position (read_borrow.hpp:119) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 4 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::SendReady (kwp_session.cpp:441) <- __libcpp_operator_new` | 1 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::CommandDispatcher::LogInsert (command_dispatcher.cpp:9301) <- __libcpp_operator_new` | 44 B | kds_alloc_censu | 1 | 994 | 0.994 | 994 | 0 | 1 |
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
| other | `kds::wal::FileLogDevice::SyncTimed (file_log_device.cpp:767) <- __libcpp_operator_new` | 16 B | kds-wal-writer | 1 | 242 | 0.242 | 241 | 0 | 1 |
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
| frame | `kds::wal::Checkpointer::WriteOffReactor [ramp inlined]` | 312 B | kds_alloc_censu | 1 | 25 | 0.031 | 25 | 0 | 2 |
| frame | `kds::wal::Checkpointer::ParkOnLog [ramp inlined]` | 280 B | kds_alloc_censu | 1 | 24 | 0.030 | 24 | 0 | 4 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 1 | 1,600 | 2.000 | 1600 | 0 | 2 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 1 | 1,600 | 2.000 | 1600 | 0 | 2 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 10 B | kds_alloc_censu | 1 | 1,600 | 2.000 | 1600 | 0 | 1 |
| other | `kds::parser::AstValue* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 320 B | kds_alloc_censu | 1 | 800 | 1.000 | 800 | 0 | 1 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:736) <- __libcpp_operator_new` | 312 B | kds_alloc_censu | 1 | 800 | 1.000 | 800 | 0 | 1 |
| other | `kds::txn::TransactionManager::Begin (manager.cpp:146) <- make_unique` | 168 B | kds_alloc_censu | 1 | 800 | 1.000 | 800 | 0 | 1 |
| other | `kds::parser::AstValue* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 160 B | kds_alloc_censu | 1 | 800 | 1.000 | 800 | 0 | 1 |
| other | `kds::server::TcpServer::SubmitStatement (tcp_server.cpp:840) <- std::__ndk1::unique_ptr std::__ndk1::make_unique[abi:ne210000]` | 160 B | kds_alloc_censu | 1 | 800 | 1.000 | 800 | 0 | 1 |
| other | `kds::server::CommandDispatcher::InsertOneRow (command_dispatcher.cpp:11109) <- __libcpp_operator_new` | 160 B | kds_alloc_censu | 1 | 800 | 1.000 | 800 | 0 | 1 |
| other | `kds::parser::AstValue* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 1 | 800 | 1.000 | 800 | 0 | 1 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 1 | 800 | 1.000 | 800 | 0 | 1 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 1 | 800 | 1.000 | 800 | 0 | 1 |
| other | `kds::txn::TrailEntry* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 1 | 800 | 1.000 | 800 | 0 | 1 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:650) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 800 | 1.000 | 799 | 0 | 1 |
| other | `kds::txn::UndoLog::LogUndoWrite (undo_log.cpp:55) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 800 | 1.000 | 800 | 0 | 1 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:719) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 800 | 1.000 | 800 | 0 | 1 |
| other | `kds::server::KwpSession::OnStatementComplete (kwp_session.cpp:924) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 800 | 1.000 | 800 | 0 | 1 |
| other | `kds::server::KwpSession::OnExecute (kwp_session.cpp:829) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 800 | 1.000 | 799 | 0 | 1 |
| other | `kds::server::CommandDispatcher::InsertOneRow::$_4::operator (command_dispatcher.cpp:11260) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 800 | 1.000 | 800 | 0 | 1 |
| other | `kds::txn::InstanceVisibility::PublishCommit (instance_visibility.cpp:340) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 800 | 1.000 | 737 | 0 | 1 |
| other | `kds::storage::PageRef* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 800 | 1.000 | 800 | 0 | 2 |
| other | `kds::txn::UndoLog::LogUndoWrite (undo_log.cpp:52) <- __libcpp_operator_new` | 28 B | kds_alloc_censu | 1 | 800 | 1.000 | 800 | 0 | 1 |
| other | `kds::parser::Parser::ParseInsert (parser.cpp:2751) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 800 | 1.000 | 800 | 0 | 1 |
| other | `kds::exec::EncodeRow (row_codec.cpp:981) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 800 | 1.000 | 800 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 1 | 800 | 1.000 | 800 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 9 B | kds_alloc_censu | 1 | 800 | 1.000 | 800 | 0 | 1 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:688) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 800 | 1.000 | 800 | 0 | 1 |
| other | `kds::server::ReadBorrow::Position (read_borrow.hpp:119) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 800 | 1.000 | 800 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 800 | 1.000 | 800 | 0 | 1 |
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
| other | `kds::wal::FileLogDevice::SyncTimed (file_log_device.cpp:767) <- __libcpp_operator_new` | 16 B | kds-wal-writer | 1 | 196 | 0.245 | 196 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 94 B | kds_alloc_censu | 1 | 88 | 0.110 | 88 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 63 B | kds_alloc_censu | 1 | 88 | 0.110 | 88 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 47 B | kds_alloc_censu | 1 | 88 | 0.110 | 88 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 88 B | kds_alloc_censu | 1 | 57 | 0.071 | 57 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 60 B | kds_alloc_censu | 1 | 57 | 0.071 | 57 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 44 B | kds_alloc_censu | 1 | 57 | 0.071 | 57 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 33 | 0.041 | 33 | 0 | 1 |
| other | `kds::storage::DevicePageStore::StageWriteBack (device_page_store.cpp:2431) <- __libcpp_operator_new` | 120 B | kds_alloc_censu | 1 | 25 | 0.031 | 25 | 0 | 1 |
| other | `kds::storage::PageStoreCheckpointTarget::StageWrite (page_store_checkpoint_target.hpp:58) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 1 | 25 | 0.031 | 25 | 0 | 1 |
| other | `kds::storage::DevicePageStore::WriteBack (device_page_store.cpp:2099) <- __libcpp_operator_new` | 20 B | kds_alloc_censu | 1 | 17 | 0.021 | 17 | 0 | 1 |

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
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::TrailEntry* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::IndexColumnRef* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 57 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:650) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 999 | 0 | 1 |
| other | `kds::server::KwpSession::OnExecute (kwp_session.cpp:829) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 999 | 0 | 1 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:719) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::NormalizeInsertRows (command_dispatcher.cpp:8051) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::UndoLog::LogUndoWrite (undo_log.cpp:55) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::Parser::ParseDeclaredColumnList (parser.cpp:2125) <- (shared library)` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnStatementComplete (kwp_session.cpp:924) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::CommandDispatcher::InsertParsed (command_dispatcher.cpp:10504) <- (shared library)` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::Parser::ParseDeclaredColumnList (parser.cpp:2095) <- (shared library)` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::CommandDispatcher::InsertOneRow::$_4::operator (command_dispatcher.cpp:11260) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::IndexColumnRef* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::InstanceVisibility::PublishCommit (instance_visibility.cpp:340) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 939 | 0 | 1 |
| other | `kds::txn::UndoLog::LogUndoWrite (undo_log.cpp:52) <- __libcpp_operator_new` | 28 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::Parser::ParseInsert (parser.cpp:2751) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::NormalizeInsertRows (command_dispatcher.cpp:8051) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::EncodeRow (row_codec.cpp:981) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::AppendIndexEntry (index_maintain.cpp:255) <- __libcpp_operator_new` | 17 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 9 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:688) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::ReadBorrow::Position (read_borrow.hpp:119) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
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
| other | `kds::wal::FileLogDevice::SyncTimed (file_log_device.cpp:767) <- __libcpp_operator_new` | 16 B | kds-wal-writer | 1 | 275 | 0.275 | 275 | 0 | 1 |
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
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 1 | 2,000 | 2.000 | 2000 | 0 | 2 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 1 | 2,000 | 2.000 | 2000 | 0 | 2 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 10 B | kds_alloc_censu | 1 | 1,600 | 1.600 | 1600 | 0 | 1 |
| other | `kds::parser::Condition* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 456 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:736) <- __libcpp_operator_new` | 312 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::CommandDispatcher::UpdateParsed (command_dispatcher.cpp:16792) <- __libcpp_operator_new` | 240 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::CommandDispatcher::WriteWalk::WriteWalk (command_dispatcher.cpp:15874) <- __libcpp_operator_new` | 240 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::TransactionManager::Begin (manager.cpp:146) <- make_unique` | 168 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::TcpServer::SubmitStatement (tcp_server.cpp:840) <- std::__ndk1::unique_ptr std::__ndk1::make_unique[abi:ne210000]` | 160 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::Assignment* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 128 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::StepPredicate* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 120 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileAssignments (step_compiler.cpp:2700) <- __libcpp_operator_new` | 104 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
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
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::CommandDispatcher::UpdateParsed (command_dispatcher.cpp:16756) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 13 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 9 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::ReadBorrow::Position (read_borrow.hpp:119) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:688) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileAssignments (step_compiler.cpp:2717) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ChainFrame::Open (chain_frame.hpp:48) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::CommandDispatcher::WriteWalk::WriteWalk (command_dispatcher.cpp:15873) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 4 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::SendReady (kwp_session.cpp:441) <- __libcpp_operator_new` | 1 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:650) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 1 | 911 | 0.911 | 910 | 0 | 1 |
| other | `kds::server::KwpSession::OnExecute (kwp_session.cpp:829) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 1 | 911 | 0.911 | 910 | 0 | 1 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:719) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 1 | 911 | 0.911 | 911 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 7 B | kds_alloc_censu | 1 | 800 | 0.800 | 800 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 55 B | kds_alloc_censu | 1 | 457 | 0.457 | 457 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 54 B | kds_alloc_censu | 1 | 454 | 0.454 | 454 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 11 B | kds_alloc_censu | 1 | 400 | 0.400 | 400 | 0 | 1 |
| other | `kds::wal::FileLogDevice::SyncTimed (file_log_device.cpp:767) <- __libcpp_operator_new` | 16 B | kds-wal-writer | 1 | 277 | 0.277 | 277 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 200 | 0.200 | 200 | 0 | 1 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:650) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 89 | 0.089 | 89 | 0 | 1 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:719) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 89 | 0.089 | 89 | 0 | 1 |
| other | `kds::server::KwpSession::OnExecute (kwp_session.cpp:829) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 89 | 0.089 | 89 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 53 B | kds_alloc_censu | 1 | 75 | 0.075 | 75 | 0 | 1 |

## cores = 1, n = 1000, named_point (1000 statements, 1 sessions, table overflow 0)

| kind | site | size | thread name | threads | allocs | / stmt | freed same thread | freed other thread | stacks |
|---|---|---|---|---|---|---|---|---|---|
| frame | `kds::server::CommandDispatcher::DispatchAsync` | 1,536 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| frame | `kds::exec::ExecuteChain [ramp inlined]` | 1,304 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| frame | `kds::exec::ChainRunner::RunStep [ramp inlined]` | 416 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| frame | `kds::exec::ChainRunner::Run [ramp inlined]` | 376 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| frame | `kds::server::CommandDispatcher::AwaitStatementWaits [ramp inlined]` | 352 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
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
| other | `kds::exec::ChainRunner::AcceptTupleAt (step_vm.cpp:3201) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:153) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::DecodeBindParams (row_codec.cpp:486) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::WireResultSink::Batch* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:714) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 26 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ChainRunner::AcceptTupleAt (step_vm.cpp:3116) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::Bind (kept_parse.cpp:275) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::Bind (kept_parse.cpp:258) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 20 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::DescribeStar (command_dispatcher.cpp:9622) <- __libcpp_operator_new` | 18 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:150) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::DescribeStar (command_dispatcher.cpp:9624) <- __libcpp_operator_new` | 12 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::DescribeStar (command_dispatcher.cpp:9623) <- __libcpp_operator_new` | 12 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 10 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 9 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ChainFrame::Open (chain_frame.hpp:48) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:149) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::ReadBorrow::Position (read_borrow.hpp:119) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::KeptParse::Fill (kept_parse.cpp:242) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:148) <- __libcpp_operator_new` | 4 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 4 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:146) <- __libcpp_operator_new` | 2 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::Step::Step (step_chain.hpp:677) <- __libcpp_operator_new` | 2 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::SendReady (kwp_session.cpp:441) <- __libcpp_operator_new` | 1 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:146) <- __libcpp_operator_new` | 1 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::Bind (kept_parse.cpp:260) <- __libcpp_operator_new` | 1 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 51 B | kds_alloc_censu | 1 | 800 | 0.800 | 800 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 10 B | kds_alloc_censu | 1 | 800 | 0.800 | 800 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 7 B | kds_alloc_censu | 1 | 800 | 0.800 | 800 | 0 | 1 |
| other | `kds::server::KwpSession::OnExecute (kwp_session.cpp:829) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 1 | 514 | 0.514 | 513 | 0 | 1 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:718) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 1 | 514 | 0.514 | 514 | 0 | 1 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:718) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 486 | 0.486 | 486 | 0 | 1 |
| other | `kds::server::KwpSession::OnExecute (kwp_session.cpp:829) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 486 | 0.486 | 486 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 52 B | kds_alloc_censu | 1 | 200 | 0.200 | 200 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 11 B | kds_alloc_censu | 1 | 200 | 0.200 | 200 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 200 | 0.200 | 200 | 0 | 1 |

## cores = 1, n = 1000, join_point (1000 statements, 1 sessions, table overflow 0)

| kind | site | size | thread name | threads | allocs | / stmt | freed same thread | freed other thread | stacks |
|---|---|---|---|---|---|---|---|---|---|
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
| other | `kds::parser::SelectItem* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 288 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileBlock (step_compiler.cpp:3096) <- __libcpp_operator_new` | 288 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::JoinClause* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 264 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::StepPredicate* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 240 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileBlock::$_2::operator (step_compiler.cpp:3147) <- __libcpp_operator_new` | 216 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::Parser::ParseSelect (parser.cpp:3616) <- __libcpp_operator_new` | 168 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::TcpServer::SubmitStatement (tcp_server.cpp:840) <- std::__ndk1::unique_ptr std::__ndk1::make_unique[abi:ne210000]` | 160 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 160 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileBlock (step_compiler.cpp:3096) <- __libcpp_operator_new` | 144 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::SelectItem* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 144 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ChainRunner::AcceptTupleAt (step_vm.cpp:3201) <- __libcpp_operator_new` | 128 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::DescribeFields (command_dispatcher.cpp:9574) <- __libcpp_operator_new` | 120 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileBound (step_compiler.cpp:3808) <- __libcpp_operator_new` | 96 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2638) <- __libcpp_operator_new` | 96 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:153) <- __libcpp_operator_new` | 88 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 73 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileBlock (step_compiler.cpp:3096) <- __libcpp_operator_new` | 72 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::SelectItem* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 72 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ChainRunner::AcceptTupleAt (step_vm.cpp:3201) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ScanKernelTerm* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2638) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileBound (step_compiler.cpp:3808) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::WireResultSink::EncodeProjectedRow (kwp_session.cpp:302) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 46 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:153) <- __libcpp_operator_new` | 44 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::WireResultSink::Seal (kwp_session.cpp:359) <- __libcpp_operator_new` | 38 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::WireResultSink::EncodeProjectedRow (kwp_session.cpp:292) <- __libcpp_operator_new` | 36 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::WireResultSink::Emit (kwp_session.cpp:350) <- __libcpp_operator_new` | 36 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileBlock::$_2::operator (step_compiler.cpp:3155) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ChainRunner::AcceptTupleAt (step_vm.cpp:3201) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::Parser::CheckDistinctBindings (parser.cpp:3436) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileBlock (step_compiler.cpp:3057) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::ReadBorrow::Position (read_borrow.hpp:119) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::WireResultSink::Batch* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 26 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileBlock (step_compiler.cpp:3169) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ChainRunner::AcceptTupleAt (step_vm.cpp:3116) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2638) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ChainFrame::Open (chain_frame.hpp:48) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileBlock (step_compiler.cpp:3171) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileBound (step_compiler.cpp:3808) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2637) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:150) <- __libcpp_operator_new` | 22 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 20 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::ReadBorrow::Position (read_borrow.hpp:119) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileBlock (step_compiler.cpp:3057) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::Parser::CheckDistinctBindings (parser.cpp:3436) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2640) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2641) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileBlock::$_2::operator (step_compiler.cpp:3155) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2637) <- __libcpp_operator_new` | 12 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:149) <- __libcpp_operator_new` | 11 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 10 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 9 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2641) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:688) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::ReadBorrow::Position (read_borrow.hpp:119) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileBlock (step_compiler.cpp:3056) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2640) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::Parser::CheckDistinctBindings (parser.cpp:3435) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileBlock::$_2::operator (step_compiler.cpp:3155) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2637) <- __libcpp_operator_new` | 6 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2640) <- __libcpp_operator_new` | 4 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:148) <- __libcpp_operator_new` | 4 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2641) <- __libcpp_operator_new` | 4 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 4 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:146) <- __libcpp_operator_new` | 2 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::SendReady (kwp_session.cpp:441) <- __libcpp_operator_new` | 1 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:146) <- __libcpp_operator_new` | 1 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnExecute (kwp_session.cpp:829) <- __libcpp_operator_new` | 192 B | kds_alloc_censu | 1 | 991 | 0.991 | 990 | 0 | 1 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:650) <- __libcpp_operator_new` | 192 B | kds_alloc_censu | 1 | 991 | 0.991 | 990 | 0 | 1 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:719) <- __libcpp_operator_new` | 192 B | kds_alloc_censu | 1 | 991 | 0.991 | 991 | 0 | 1 |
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
| other | `kds::exec::CompileBlock (step_compiler.cpp:3096) <- __libcpp_operator_new` | 72 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::WireResultSink::Emit (kwp_session.cpp:350) <- __libcpp_operator_new` | 72 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:153) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:650) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 999 | 0 | 1 |
| other | `kds::exec::ScanKernelTerm* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnExecute (kwp_session.cpp:829) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 999 | 0 | 1 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:719) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2646) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::WireResultSink::EncodeProjectedRow (kwp_session.cpp:302) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::WireResultSink::Emit (kwp_session.cpp:350) <- __libcpp_operator_new` | 36 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:153) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ChainRunner::AcceptTupleAt (step_vm.cpp:3201) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::WireResultSink::Batch* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 26 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2646) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ChainRunner::AcceptTupleAt (step_vm.cpp:3116) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 20 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::DescribeStar (command_dispatcher.cpp:9622) <- __libcpp_operator_new` | 18 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:150) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::DescribeStar (command_dispatcher.cpp:9624) <- __libcpp_operator_new` | 12 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::DescribeStar (command_dispatcher.cpp:9623) <- __libcpp_operator_new` | 12 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 10 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 9 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:688) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ChainFrame::Open (chain_frame.hpp:48) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::ReadBorrow::Position (read_borrow.hpp:119) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:149) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileBlock (step_compiler.cpp:3056) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::Parser::CheckDistinctBindings (parser.cpp:3435) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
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

## cores = 1, n = 10000, point (1000 statements, 1 sessions, table overflow 0)

| kind | site | size | thread name | threads | allocs | / stmt | freed same thread | freed other thread | stacks |
|---|---|---|---|---|---|---|---|---|---|
| frame | `kds::server::CommandDispatcher::DispatchAsync` | 1,536 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| frame | `kds::exec::ExecuteChain [ramp inlined]` | 1,304 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| frame | `kds::exec::ChainRunner::RunStep [ramp inlined]` | 416 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| frame | `kds::exec::ChainRunner::Run [ramp inlined]` | 376 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| frame | `kds::server::CommandDispatcher::AwaitStatementWaits [ramp inlined]` | 352 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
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
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:153) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ScanKernelTerm* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:650) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 999 | 0 | 1 |
| other | `kds::server::WireResultSink::EncodeProjectedRow (kwp_session.cpp:302) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:719) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2646) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnExecute (kwp_session.cpp:829) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 999 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 46 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::WireResultSink::Seal (kwp_session.cpp:359) <- __libcpp_operator_new` | 38 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::WireResultSink::EncodeProjectedRow (kwp_session.cpp:292) <- __libcpp_operator_new` | 36 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::WireResultSink::Emit (kwp_session.cpp:350) <- __libcpp_operator_new` | 36 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ChainRunner::AcceptTupleAt (step_vm.cpp:3201) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:153) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::WireResultSink::Batch* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 26 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ChainRunner::AcceptTupleAt (step_vm.cpp:3116) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2646) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 20 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::DescribeStar (command_dispatcher.cpp:9622) <- __libcpp_operator_new` | 18 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:150) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::DescribeStar (command_dispatcher.cpp:9624) <- __libcpp_operator_new` | 12 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::DescribeStar (command_dispatcher.cpp:9623) <- __libcpp_operator_new` | 12 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 10 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 9 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:688) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ChainFrame::Open (chain_frame.hpp:48) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::ReadBorrow::Position (read_borrow.hpp:119) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:149) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileBlock (step_compiler.cpp:3056) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::Parser::CheckDistinctBindings (parser.cpp:3435) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:148) <- __libcpp_operator_new` | 4 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 4 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:146) <- __libcpp_operator_new` | 2 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::catalog::Schema::FindColumn (schema.cpp:52) <- __libcpp_operator_new` | 2 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileBound (step_compiler.cpp:4256) <- __libcpp_operator_new` | 2 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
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
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::TrailEntry* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::IndexColumnRef* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:650) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 999 | 0 | 1 |
| other | `kds::server::KwpSession::OnExecute (kwp_session.cpp:829) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 999 | 0 | 1 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:719) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::NormalizeInsertRows (command_dispatcher.cpp:8051) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::UndoLog::LogUndoWrite (undo_log.cpp:55) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::Parser::ParseDeclaredColumnList (parser.cpp:2125) <- (shared library)` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnStatementComplete (kwp_session.cpp:924) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::CommandDispatcher::InsertParsed (command_dispatcher.cpp:10504) <- (shared library)` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::Parser::ParseDeclaredColumnList (parser.cpp:2095) <- (shared library)` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::CommandDispatcher::InsertOneRow::$_4::operator (command_dispatcher.cpp:11260) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::IndexColumnRef* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::InstanceVisibility::PublishCommit (instance_visibility.cpp:340) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 968 | 0 | 1 |
| other | `kds::storage::PageRef* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 2 |
| other | `kds::txn::UndoLog::LogUndoWrite (undo_log.cpp:52) <- __libcpp_operator_new` | 28 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::Parser::ParseInsert (parser.cpp:2751) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::NormalizeInsertRows (command_dispatcher.cpp:8051) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::EncodeRow (row_codec.cpp:981) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 9 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:688) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::ReadBorrow::Position (read_borrow.hpp:119) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 4 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::SendReady (kwp_session.cpp:441) <- __libcpp_operator_new` | 1 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::CommandDispatcher::LogInsert (command_dispatcher.cpp:9301) <- __libcpp_operator_new` | 44 B | kds_alloc_censu | 1 | 994 | 0.994 | 994 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 58 B | kds_alloc_censu | 1 | 900 | 0.900 | 900 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 7 B | kds_alloc_censu | 1 | 800 | 0.800 | 800 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 94 B | kds_alloc_censu | 1 | 544 | 0.544 | 544 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 63 B | kds_alloc_censu | 1 | 544 | 0.544 | 544 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 47 B | kds_alloc_censu | 1 | 544 | 0.544 | 544 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 11 B | kds_alloc_censu | 1 | 400 | 0.400 | 400 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 96 B | kds_alloc_censu | 1 | 396 | 0.396 | 396 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 1 | 396 | 0.396 | 396 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 396 | 0.396 | 396 | 0 | 1 |
| other | `kds::wal::FileLogDevice::SyncTimed (file_log_device.cpp:767) <- __libcpp_operator_new` | 16 B | kds-wal-writer | 1 | 241 | 0.241 | 241 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 200 | 0.200 | 200 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 1 | 90 | 0.090 | 90 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 92 B | kds_alloc_censu | 1 | 60 | 0.060 | 60 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 62 B | kds_alloc_censu | 1 | 60 | 0.060 | 60 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 46 B | kds_alloc_censu | 1 | 60 | 0.060 | 60 | 0 | 1 |

## cores = 1, n = 10000, named (1000 statements, 1 sessions, table overflow 0)

| kind | site | size | thread name | threads | allocs | / stmt | freed same thread | freed other thread | stacks |
|---|---|---|---|---|---|---|---|---|---|
| frame | `kds::server::CommandDispatcher::DispatchAsync` | 1,536 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| frame | `kds::server::CommandDispatcher::AwaitStatementWaits [ramp inlined]` | 352 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| frame | `kds::wal::Checkpointer::WriteOffReactor [ramp inlined]` | 312 B | kds_alloc_censu | 1 | 38 | 0.038 | 38 | 0 | 2 |
| frame | `kds::wal::Checkpointer::ParkOnLog [ramp inlined]` | 280 B | kds_alloc_censu | 1 | 34 | 0.034 | 34 | 0 | 4 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 1 | 2,000 | 2.000 | 2000 | 0 | 2 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 1 | 2,000 | 2.000 | 2000 | 0 | 2 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 10 B | kds_alloc_censu | 1 | 1,600 | 1.600 | 1600 | 0 | 1 |
| other | `kds::parser::AstValue* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 320 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:736) <- __libcpp_operator_new` | 312 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::TransactionManager::Begin (manager.cpp:146) <- make_unique` | 168 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::AstValue* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 160 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::TcpServer::SubmitStatement (tcp_server.cpp:840) <- std::__ndk1::unique_ptr std::__ndk1::make_unique[abi:ne210000]` | 160 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::CommandDispatcher::InsertOneRow (command_dispatcher.cpp:11109) <- __libcpp_operator_new` | 160 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::AstValue* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::TrailEntry* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:650) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 999 | 0 | 1 |
| other | `kds::txn::UndoLog::LogUndoWrite (undo_log.cpp:55) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:719) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnStatementComplete (kwp_session.cpp:924) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnExecute (kwp_session.cpp:829) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 999 | 0 | 1 |
| other | `kds::server::CommandDispatcher::InsertOneRow::$_4::operator (command_dispatcher.cpp:11260) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::CommandDispatcher::InsertParsed (command_dispatcher.cpp:10504) <- (shared library)` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::InstanceVisibility::PublishCommit (instance_visibility.cpp:340) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 987 | 0 | 1 |
| other | `kds::storage::PageRef* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 2 |
| other | `kds::txn::UndoLog::LogUndoWrite (undo_log.cpp:52) <- __libcpp_operator_new` | 28 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::Parser::ParseInsert (parser.cpp:2751) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::EncodeRow (row_codec.cpp:981) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 9 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:688) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::ReadBorrow::Position (read_borrow.hpp:119) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 4 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::SendReady (kwp_session.cpp:441) <- __libcpp_operator_new` | 1 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::CommandDispatcher::LogInsert (command_dispatcher.cpp:9301) <- __libcpp_operator_new` | 44 B | kds_alloc_censu | 1 | 997 | 0.997 | 997 | 0 | 1 |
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
| other | `kds::wal::FileLogDevice::SyncTimed (file_log_device.cpp:767) <- __libcpp_operator_new` | 16 B | kds-wal-writer | 1 | 241 | 0.241 | 240 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 200 | 0.200 | 200 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 90 B | kds_alloc_censu | 1 | 85 | 0.085 | 85 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 61 B | kds_alloc_censu | 1 | 85 | 0.085 | 85 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 45 B | kds_alloc_censu | 1 | 85 | 0.085 | 85 | 0 | 1 |
| other | `kds::storage::DevicePageStore::WriteBack (device_page_store.cpp:2359) <- __libcpp_operator_new` | 128 B | kds_alloc_censu | 1 | 39 | 0.039 | 39 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 50 B | kds_alloc_censu | 1 | 39 | 0.039 | 39 | 0 | 1 |
| other | `kds::storage::DevicePageStore::StageWriteBack (device_page_store.cpp:2431) <- __libcpp_operator_new` | 120 B | kds_alloc_censu | 1 | 38 | 0.038 | 38 | 0 | 1 |
| other | `kds::storage::PageStoreCheckpointTarget::StageWrite (page_store_checkpoint_target.hpp:58) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 1 | 38 | 0.038 | 38 | 0 | 1 |
| other | `kds::storage::DevicePageStore::WriteBack (device_page_store.cpp:2242) <- __libcpp_operator_new` | 65,536 B | kds_alloc_censu | 1 | 23 | 0.023 | 23 | 0 | 1 |

## cores = 1, n = 10000, ixinsert (1000 statements, 1 sessions, table overflow 0)

| kind | site | size | thread name | threads | allocs | / stmt | freed same thread | freed other thread | stacks |
|---|---|---|---|---|---|---|---|---|---|
| frame | `kds::server::CommandDispatcher::DispatchAsync` | 1,536 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| frame | `kds::server::CommandDispatcher::AwaitStatementWaits [ramp inlined]` | 352 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| frame | `kds::wal::Checkpointer::WriteOffReactor [ramp inlined]` | 312 B | kds_alloc_censu | 1 | 54 | 0.054 | 54 | 0 | 2 |
| frame | `kds::wal::Checkpointer::ParkOnLog [ramp inlined]` | 280 B | kds_alloc_censu | 1 | 50 | 0.050 | 50 | 0 | 4 |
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
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::TrailEntry* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::IndexColumnRef* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 59 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:650) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 999 | 0 | 1 |
| other | `kds::server::KwpSession::OnExecute (kwp_session.cpp:829) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 999 | 0 | 1 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:719) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::NormalizeInsertRows (command_dispatcher.cpp:8051) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::UndoLog::LogUndoWrite (undo_log.cpp:55) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::Parser::ParseDeclaredColumnList (parser.cpp:2125) <- (shared library)` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnStatementComplete (kwp_session.cpp:924) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::CommandDispatcher::InsertParsed (command_dispatcher.cpp:10504) <- (shared library)` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::Parser::ParseDeclaredColumnList (parser.cpp:2095) <- (shared library)` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::CommandDispatcher::InsertOneRow::$_4::operator (command_dispatcher.cpp:11260) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::IndexColumnRef* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::InstanceVisibility::PublishCommit (instance_visibility.cpp:340) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 821 | 0 | 1 |
| other | `kds::txn::UndoLog::LogUndoWrite (undo_log.cpp:52) <- __libcpp_operator_new` | 28 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::Parser::ParseInsert (parser.cpp:2751) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::NormalizeInsertRows (command_dispatcher.cpp:8051) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::EncodeRow (row_codec.cpp:981) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::AppendIndexEntry (index_maintain.cpp:255) <- __libcpp_operator_new` | 17 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 9 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:688) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::ReadBorrow::Position (read_borrow.hpp:119) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 4 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::SendReady (kwp_session.cpp:441) <- __libcpp_operator_new` | 1 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::CommandDispatcher::LogIndexWrite (command_dispatcher.cpp:9157) <- __libcpp_operator_new` | 21 B | kds_alloc_censu | 1 | 997 | 0.997 | 997 | 0 | 1 |
| other | `kds::server::CommandDispatcher::LogInsert (command_dispatcher.cpp:9301) <- __libcpp_operator_new` | 44 B | kds_alloc_censu | 1 | 994 | 0.994 | 994 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 7 B | kds_alloc_censu | 1 | 800 | 0.800 | 800 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 94 B | kds_alloc_censu | 1 | 544 | 0.544 | 544 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 63 B | kds_alloc_censu | 1 | 544 | 0.544 | 544 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 47 B | kds_alloc_censu | 1 | 544 | 0.544 | 544 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 11 B | kds_alloc_censu | 1 | 400 | 0.400 | 400 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 96 B | kds_alloc_censu | 1 | 396 | 0.396 | 396 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 1 | 396 | 0.396 | 396 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 396 | 0.396 | 396 | 0 | 1 |
| other | `kds::wal::FileLogDevice::SyncTimed (file_log_device.cpp:767) <- __libcpp_operator_new` | 16 B | kds-wal-writer | 1 | 295 | 0.295 | 294 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 200 | 0.200 | 200 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 92 B | kds_alloc_censu | 1 | 60 | 0.060 | 60 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 62 B | kds_alloc_censu | 1 | 60 | 0.060 | 60 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 46 B | kds_alloc_censu | 1 | 60 | 0.060 | 60 | 0 | 1 |
| other | `kds::storage::DevicePageStore::StageWriteBack (device_page_store.cpp:2431) <- __libcpp_operator_new` | 120 B | kds_alloc_censu | 1 | 54 | 0.054 | 54 | 0 | 1 |
| other | `kds::storage::PageStoreCheckpointTarget::StageWrite (page_store_checkpoint_target.hpp:58) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 1 | 54 | 0.054 | 54 | 0 | 1 |
| other | `kds::storage::DevicePageStore::WriteBack (device_page_store.cpp:2359) <- __libcpp_operator_new` | 128 B | kds_alloc_censu | 1 | 41 | 0.041 | 41 | 0 | 1 |
| other | `kds::storage::DevicePageStore::WriteBack (device_page_store.cpp:2242) <- __libcpp_operator_new` | 65,536 B | kds_alloc_censu | 1 | 27 | 0.027 | 27 | 0 | 1 |

## cores = 1, n = 10000, update1 (1000 statements, 1 sessions, table overflow 0)

| kind | site | size | thread name | threads | allocs | / stmt | freed same thread | freed other thread | stacks |
|---|---|---|---|---|---|---|---|---|---|
| frame | `kds::server::CommandDispatcher::DispatchAsync` | 1,536 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| frame | `kds::server::CommandDispatcher::AwaitStatementWaits [ramp inlined]` | 352 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::catalog::Schema::FindColumn (schema.cpp:52) <- __libcpp_operator_new` | 2 B | kds_alloc_censu | 1 | 4,000 | 4.000 | 4000 | 0 | 4 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 1 | 2,000 | 2.000 | 2000 | 0 | 2 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 1 | 2,000 | 2.000 | 2000 | 0 | 2 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 10 B | kds_alloc_censu | 1 | 1,600 | 1.600 | 1600 | 0 | 1 |
| other | `kds::parser::Condition* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 456 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:736) <- __libcpp_operator_new` | 312 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::CommandDispatcher::UpdateParsed (command_dispatcher.cpp:16792) <- __libcpp_operator_new` | 240 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::CommandDispatcher::WriteWalk::WriteWalk (command_dispatcher.cpp:15874) <- __libcpp_operator_new` | 240 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::TransactionManager::Begin (manager.cpp:146) <- make_unique` | 168 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::TcpServer::SubmitStatement (tcp_server.cpp:840) <- std::__ndk1::unique_ptr std::__ndk1::make_unique[abi:ne210000]` | 160 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::Assignment* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 128 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::StepPredicate* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 120 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileAssignments (step_compiler.cpp:2700) <- __libcpp_operator_new` | 104 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::CommandDispatcher::UpdateParsed (command_dispatcher.cpp:16755) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::OneRelationScope (step_compiler.cpp:2796) <- __libcpp_operator_new` | 72 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::UndoLog::LogUndoWrite (undo_log.cpp:55) <- __libcpp_operator_new` | 72 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::TrailEntry* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::UndoLog::LogUndoWrite (undo_log.cpp:52) <- __libcpp_operator_new` | 52 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::CommandDispatcher::UpdateParsed::$_6::operator (command_dispatcher.cpp:17128) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::CommandDispatcher::UpdateParsed::$_6::operator (command_dispatcher.cpp:17261) <- __libcpp_operator_new` | 44 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::InstanceVisibility::PublishCommit (instance_visibility.cpp:340) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 949 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 29 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 26 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::EncodeAssigned (row_codec.cpp:1032) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::CommandDispatcher::WriteWalk::Judge (command_dispatcher.cpp:15937) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::TransactionManager::NoteOverwrite (manager.cpp:241) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::CommandDispatcher::UpdateParsed (command_dispatcher.cpp:16756) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 13 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 9 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::ReadBorrow::Position (read_borrow.hpp:119) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:688) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileAssignments (step_compiler.cpp:2717) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ChainFrame::Open (chain_frame.hpp:48) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::CommandDispatcher::WriteWalk::WriteWalk (command_dispatcher.cpp:15873) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 4 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::SendReady (kwp_session.cpp:441) <- __libcpp_operator_new` | 1 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:650) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 1 | 999 | 0.999 | 998 | 0 | 1 |
| other | `kds::server::KwpSession::OnExecute (kwp_session.cpp:829) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 1 | 999 | 0.999 | 998 | 0 | 1 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:719) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 1 | 999 | 0.999 | 999 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 7 B | kds_alloc_censu | 1 | 800 | 0.800 | 800 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 57 B | kds_alloc_censu | 1 | 463 | 0.463 | 463 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 1 | 440 | 0.440 | 440 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 11 B | kds_alloc_censu | 1 | 400 | 0.400 | 400 | 0 | 1 |
| other | `kds::wal::FileLogDevice::SyncTimed (file_log_device.cpp:767) <- __libcpp_operator_new` | 16 B | kds-wal-writer | 1 | 280 | 0.280 | 279 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 200 | 0.200 | 200 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 55 B | kds_alloc_censu | 1 | 82 | 0.082 | 82 | 0 | 1 |

## cores = 1, n = 10000, named_point (1000 statements, 1 sessions, table overflow 0)

| kind | site | size | thread name | threads | allocs | / stmt | freed same thread | freed other thread | stacks |
|---|---|---|---|---|---|---|---|---|---|
| frame | `kds::server::CommandDispatcher::DispatchAsync` | 1,536 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| frame | `kds::exec::ExecuteChain [ramp inlined]` | 1,304 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| frame | `kds::exec::ChainRunner::RunStep [ramp inlined]` | 416 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| frame | `kds::exec::ChainRunner::Run [ramp inlined]` | 376 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| frame | `kds::server::CommandDispatcher::AwaitStatementWaits [ramp inlined]` | 352 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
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
| other | `kds::exec::ChainRunner::AcceptTupleAt (step_vm.cpp:3201) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:153) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::DecodeBindParams (row_codec.cpp:486) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::WireResultSink::Batch* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:714) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 26 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ChainRunner::AcceptTupleAt (step_vm.cpp:3116) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::Bind (kept_parse.cpp:275) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::Bind (kept_parse.cpp:258) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 20 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::DescribeStar (command_dispatcher.cpp:9622) <- __libcpp_operator_new` | 18 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:150) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::DescribeStar (command_dispatcher.cpp:9624) <- __libcpp_operator_new` | 12 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::DescribeStar (command_dispatcher.cpp:9623) <- __libcpp_operator_new` | 12 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 10 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 9 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ChainFrame::Open (chain_frame.hpp:48) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:149) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::ReadBorrow::Position (read_borrow.hpp:119) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::KeptParse::Fill (kept_parse.cpp:242) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:148) <- __libcpp_operator_new` | 4 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 4 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:146) <- __libcpp_operator_new` | 2 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::Step::Step (step_chain.hpp:677) <- __libcpp_operator_new` | 2 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::SendReady (kwp_session.cpp:441) <- __libcpp_operator_new` | 1 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:146) <- __libcpp_operator_new` | 1 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::Bind (kept_parse.cpp:260) <- __libcpp_operator_new` | 1 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnExecute (kwp_session.cpp:829) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 1 | 994 | 0.994 | 993 | 0 | 1 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:718) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 1 | 994 | 0.994 | 994 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 52 B | kds_alloc_censu | 1 | 800 | 0.800 | 800 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 10 B | kds_alloc_censu | 1 | 800 | 0.800 | 800 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 7 B | kds_alloc_censu | 1 | 800 | 0.800 | 800 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 53 B | kds_alloc_censu | 1 | 200 | 0.200 | 200 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 11 B | kds_alloc_censu | 1 | 200 | 0.200 | 200 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 200 | 0.200 | 200 | 0 | 1 |

## cores = 1, n = 10000, join_point (1000 statements, 1 sessions, table overflow 0)

| kind | site | size | thread name | threads | allocs | / stmt | freed same thread | freed other thread | stacks |
|---|---|---|---|---|---|---|---|---|---|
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
| other | `kds::parser::SelectItem* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 288 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileBlock (step_compiler.cpp:3096) <- __libcpp_operator_new` | 288 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::JoinClause* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 264 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::StepPredicate* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 240 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileBlock::$_2::operator (step_compiler.cpp:3147) <- __libcpp_operator_new` | 216 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnExecute (kwp_session.cpp:829) <- __libcpp_operator_new` | 192 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 999 | 0 | 1 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:650) <- __libcpp_operator_new` | 192 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 999 | 0 | 1 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:719) <- __libcpp_operator_new` | 192 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::Parser::ParseSelect (parser.cpp:3616) <- __libcpp_operator_new` | 168 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::TcpServer::SubmitStatement (tcp_server.cpp:840) <- std::__ndk1::unique_ptr std::__ndk1::make_unique[abi:ne210000]` | 160 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 160 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileBlock (step_compiler.cpp:3096) <- __libcpp_operator_new` | 144 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::SelectItem* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 144 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ChainRunner::AcceptTupleAt (step_vm.cpp:3201) <- __libcpp_operator_new` | 128 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::DescribeFields (command_dispatcher.cpp:9574) <- __libcpp_operator_new` | 120 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileBound (step_compiler.cpp:3808) <- __libcpp_operator_new` | 96 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2638) <- __libcpp_operator_new` | 96 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:153) <- __libcpp_operator_new` | 88 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 73 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileBlock (step_compiler.cpp:3096) <- __libcpp_operator_new` | 72 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::SelectItem* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 72 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ChainRunner::AcceptTupleAt (step_vm.cpp:3201) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ScanKernelTerm* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2638) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileBound (step_compiler.cpp:3808) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::WireResultSink::EncodeProjectedRow (kwp_session.cpp:302) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 46 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:153) <- __libcpp_operator_new` | 44 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::WireResultSink::Seal (kwp_session.cpp:359) <- __libcpp_operator_new` | 38 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::WireResultSink::EncodeProjectedRow (kwp_session.cpp:292) <- __libcpp_operator_new` | 36 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::WireResultSink::Emit (kwp_session.cpp:350) <- __libcpp_operator_new` | 36 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileBlock::$_2::operator (step_compiler.cpp:3155) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ChainRunner::AcceptTupleAt (step_vm.cpp:3201) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::Parser::CheckDistinctBindings (parser.cpp:3436) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileBlock (step_compiler.cpp:3057) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::ReadBorrow::Position (read_borrow.hpp:119) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::WireResultSink::Batch* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 26 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileBlock (step_compiler.cpp:3169) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ChainRunner::AcceptTupleAt (step_vm.cpp:3116) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2638) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ChainFrame::Open (chain_frame.hpp:48) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileBlock (step_compiler.cpp:3171) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileBound (step_compiler.cpp:3808) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2637) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:150) <- __libcpp_operator_new` | 22 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 20 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::ReadBorrow::Position (read_borrow.hpp:119) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileBlock (step_compiler.cpp:3057) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::Parser::CheckDistinctBindings (parser.cpp:3436) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2640) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2641) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileBlock::$_2::operator (step_compiler.cpp:3155) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2637) <- __libcpp_operator_new` | 12 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:149) <- __libcpp_operator_new` | 11 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 10 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 9 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2641) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:688) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::ReadBorrow::Position (read_borrow.hpp:119) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileBlock (step_compiler.cpp:3056) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2640) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::Parser::CheckDistinctBindings (parser.cpp:3435) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileBlock::$_2::operator (step_compiler.cpp:3155) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2637) <- __libcpp_operator_new` | 6 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2640) <- __libcpp_operator_new` | 4 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:148) <- __libcpp_operator_new` | 4 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2641) <- __libcpp_operator_new` | 4 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 4 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:146) <- __libcpp_operator_new` | 2 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::SendReady (kwp_session.cpp:441) <- __libcpp_operator_new` | 1 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:146) <- __libcpp_operator_new` | 1 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 195 B | kds_alloc_censu | 1 | 898 | 0.898 | 898 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 7 B | kds_alloc_censu | 1 | 800 | 0.800 | 800 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 11 B | kds_alloc_censu | 1 | 400 | 0.400 | 400 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 200 | 0.200 | 200 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 194 B | kds_alloc_censu | 1 | 91 | 0.091 | 91 | 0 | 1 |
| other | `kds::storage::DevicePageStore::WriteBack (device_page_store.cpp:2359) <- __libcpp_operator_new` | 128 B | kds_alloc_censu | 1 | 26 | 0.026 | 26 | 0 | 1 |

## cores = 1, n = 10000, range201 (1000 statements, 1 sessions, table overflow 0)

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
| other | `kds::exec::CompileBlock (step_compiler.cpp:3096) <- __libcpp_operator_new` | 72 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::WireResultSink::Emit (kwp_session.cpp:350) <- __libcpp_operator_new` | 72 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:153) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ScanKernelTerm* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 56 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2646) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::WireResultSink::EncodeProjectedRow (kwp_session.cpp:302) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::WireResultSink::Emit (kwp_session.cpp:350) <- __libcpp_operator_new` | 36 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:153) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ChainRunner::AcceptTupleAt (step_vm.cpp:3201) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::WireResultSink::Batch* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 26 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ProjectColumns (step_compiler.cpp:2646) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ChainRunner::AcceptTupleAt (step_vm.cpp:3116) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 20 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::DescribeStar (command_dispatcher.cpp:9622) <- __libcpp_operator_new` | 18 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:150) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::DescribeStar (command_dispatcher.cpp:9624) <- __libcpp_operator_new` | 12 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::DescribeStar (command_dispatcher.cpp:9623) <- __libcpp_operator_new` | 12 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 10 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 9 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:688) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ChainFrame::Open (chain_frame.hpp:48) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::ReadBorrow::Position (read_borrow.hpp:119) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeRowDescription (row_codec.cpp:149) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileBlock (step_compiler.cpp:3056) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::Parser::CheckDistinctBindings (parser.cpp:3435) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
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
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:650) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 1 | 489 | 0.489 | 488 | 0 | 1 |
| other | `kds::server::KwpSession::OnExecute (kwp_session.cpp:829) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 1 | 489 | 0.489 | 488 | 0 | 1 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:719) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 1 | 489 | 0.489 | 489 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 68 B | kds_alloc_censu | 1 | 421 | 0.421 | 421 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 11 B | kds_alloc_censu | 1 | 400 | 0.400 | 400 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 200 | 0.200 | 200 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 66 B | kds_alloc_censu | 1 | 27 | 0.027 | 27 | 0 | 1 |

## cores = 1, n = 1000, update1_group (1000 statements, 1 sessions, table overflow 0)

| kind | site | size | thread name | threads | allocs | / stmt | freed same thread | freed other thread | stacks |
|---|---|---|---|---|---|---|---|---|---|
| frame | `kds::server::CommandDispatcher::DispatchAsync` | 1,536 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| frame | `kds::server::CommandDispatcher::AwaitStatementWaits [ramp inlined]` | 352 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::catalog::Schema::FindColumn (schema.cpp:52) <- __libcpp_operator_new` | 2 B | kds_alloc_censu | 1 | 4,000 | 4.000 | 4000 | 0 | 4 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 1 | 2,000 | 2.000 | 2000 | 0 | 2 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 40 B | kds_alloc_censu | 1 | 2,000 | 2.000 | 2000 | 0 | 2 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 10 B | kds_alloc_censu | 1 | 1,600 | 1.600 | 1600 | 0 | 1 |
| other | `kds::parser::Condition* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 456 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:736) <- __libcpp_operator_new` | 312 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::CommandDispatcher::UpdateParsed (command_dispatcher.cpp:16792) <- __libcpp_operator_new` | 240 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::CommandDispatcher::WriteWalk::WriteWalk (command_dispatcher.cpp:15874) <- __libcpp_operator_new` | 240 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::TransactionManager::Begin (manager.cpp:146) <- make_unique` | 168 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::TcpServer::SubmitStatement (tcp_server.cpp:840) <- std::__ndk1::unique_ptr std::__ndk1::make_unique[abi:ne210000]` | 160 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::parser::Assignment* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 128 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::StepPredicate* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 120 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileAssignments (step_compiler.cpp:2700) <- __libcpp_operator_new` | 104 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::LockTable::Tenant* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::LockTable::AcquireInner (lock_table.cpp:298) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::CommandDispatcher::UpdateParsed (command_dispatcher.cpp:16755) <- __libcpp_operator_new` | 80 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::OneRelationScope (step_compiler.cpp:2796) <- __libcpp_operator_new` | 72 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::UndoLog::LogUndoWrite (undo_log.cpp:55) <- __libcpp_operator_new` | 72 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::TrailEntry* std::__ndk1::vector::__emplace_back_slow_path (vector.h:1114) <- __libcpp_operator_new` | 64 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::UndoLog::LogUndoWrite (undo_log.cpp:52) <- __libcpp_operator_new` | 52 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:650) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 999 | 0 | 1 |
| other | `kds::server::KwpSession::OnBind (kwp_session.cpp:719) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnExecute (kwp_session.cpp:829) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 999 | 0 | 1 |
| other | `kds::server::CommandDispatcher::UpdateParsed::$_6::operator (command_dispatcher.cpp:17128) <- __libcpp_operator_new` | 48 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::CommandDispatcher::UpdateParsed::$_6::operator (command_dispatcher.cpp:17261) <- __libcpp_operator_new` | 44 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::InstanceVisibility::PublishCommit (instance_visibility.cpp:340) <- __libcpp_operator_new` | 32 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 935 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 29 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1061) <- __libcpp_operator_new` | 26 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::EncodeAssigned (row_codec.cpp:1032) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::CommandDispatcher::WriteWalk::Judge (command_dispatcher.cpp:15937) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::txn::TransactionManager::NoteOverwrite (manager.cpp:241) <- __libcpp_operator_new` | 24 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wal::FileLogDevice::SyncTimed (file_log_device.cpp:767) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::CommandDispatcher::UpdateParsed (command_dispatcher.cpp:16756) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 16 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 13 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 9 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::ReadBorrow::Position (read_borrow.hpp:119) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::CompileAssignments (step_compiler.cpp:2717) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::OnParse (kwp_session.cpp:688) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::exec::ChainFrame::Open (chain_frame.hpp:48) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::CommandDispatcher::WriteWalk::WriteWalk (command_dispatcher.cpp:15873) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::EncodeFrame (frame_codec.cpp:50) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::Complete (kwp_session.cpp:1060) <- __libcpp_operator_new` | 4 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::server::KwpSession::SendReady (kwp_session.cpp:441) <- __libcpp_operator_new` | 1 B | kds_alloc_censu | 1 | 1,000 | 1.000 | 1000 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 7 B | kds_alloc_censu | 1 | 800 | 0.800 | 800 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 51 B | kds_alloc_censu | 1 | 457 | 0.457 | 457 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 50 B | kds_alloc_censu | 1 | 454 | 0.454 | 454 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 11 B | kds_alloc_censu | 1 | 400 | 0.400 | 400 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 8 B | kds_alloc_censu | 1 | 200 | 0.200 | 200 | 0 | 1 |
| other | `kds::wire::FrameDecoder::PopFrame (frame_codec.cpp:110) <- __libcpp_operator_new` | 49 B | kds_alloc_censu | 1 | 75 | 0.075 | 75 | 0 | 1 |
