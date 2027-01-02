# 07-network-wire

Tree: worktree `audit-whole-engine` at `08b0c1efe` (`v3.7.12`). All claims are [source-read]; nothing was built or run.

## Coverage

- Every line of the slice's 32 files was read: the 13 headers under `include/kds/server/`, the 5 under `include/kds/wire/`, the 9 sources under `src/server/` and the 5 under `src/wire/` that `slices/07-network-wire.txt` names.
- Owning specs: `docs/spec/protocol.md` and `docs/spec/client-manual.md`, both read (the manual's configuration table and `SHOW META` prose with long table cells cut at 900 characters).
- Outside the slice, read where a finding needed it: `src/sched/epoll_io_backend.cpp` and the scheduler's poll loop, the listener setup and teardown in `src/server/expeditor.cpp`, the dispatcher's kept-parse, `RETURNING` and `DispatchInternal` paths, `src/wal/file_log_device.cpp`'s segment creation, `src/wal/stream.cpp:200-211`, the parser's select-item text.
- Not checked: whether a coroutine frame destroyed at shutdown after `TcpServer::Detach` cleared its session still reads that session (`src/server/tcp_server.cpp:366-368`).

## Findings

### 07-1. Running out of file descriptors spins every reactor silently, and a log segment roll in that state fail-stops the log

Lens: risk
Severity: high
Confidence: high for the links, each read in code; the chain was not run
Where: `src/server/tcp_server.cpp:382-386`, `src/server/kwp_load_server.cpp:251-254`, `src/wal/file_log_device.cpp:523-535`, `src/wal/file_log_device.cpp:760-765`, `src/wal/stream.cpp:209-211`
Scenario: Connections that have not finished a handshake hold no seat and are not capped (KG-370), and with `idle_session_timeout_s = 0` (the default) nothing ends them. A peer that can reach the port, with no credentials, opens sockets until the process meets `RLIMIT_NOFILE`. Two things follow.
  1. `accept4` fails `EMFILE`, `OnListenerReadable` returns without a word, and the listener is level-triggered, so the next `epoll_wait` returns at once: each reactor that listens turns at 100 % CPU for as long as the state lasts, with nothing logged.
  2. The next segment that is not already built ahead is opened by `BuildBody` (`::open`, `O_CREAT|O_EXCL`). `EMFILE` there is returned by `CreateSegmentTimed`, and the stream answers it with `FailStop`. Every later write is refused until a restart.
  So an unauthenticated peer can end writes on the instance, under `auth = scram` too.
Checked: no `RLIMIT_NOFILE` or `EMFILE` handling exists in `src/` or `include/` outside an errno name table. A body built ahead holds its descriptor already, so one roll may pass; the one after needs a new descriptor. A pooled body is opened by name too, and falls back to the same open. `max_connections` does not help, because the seat is taken where the handshake ends. KG-370 records the uncapped sockets and says the descriptor limit is the host's; neither the spin nor the log stop is recorded (grep of `docs/inflight`, `docs/pending`, `docs/spec`).
Proposal: (a) on `EMFILE`/`ENFILE`, log once and drop the listener's read interest until a timer re-arms it; (b) cap unauthenticated connections per core and give them a handshake deadline; (c) keep a few descriptors in reserve for the log, or refuse accepts above `RLIMIT_NOFILE` less a margin. Trade-off: (b) is a new bound that a burst of honest connects can meet; (c) costs a few descriptors.

### 07-2. The idle-portal timeout never releases the unnamed portal, and a live one exempts its connection from the idle-session timeout

Lens: risk
Severity: medium
Confidence: high
Where: `src/server/kwp_session.cpp:1322`, `include/kds/server/kwp_session.hpp:468`, `include/kds/server/kwp_session.hpp:329-334`, `src/server/tcp_server.cpp:1126-1129`
Scenario: The sweep skips a portal whose name equals `running_portal_`. That string is empty whenever no statement runs, and the unnamed portal's name is the empty string. A client binds the unnamed portal, executes it with `max_rows = 100` over a large result, receives `S_PORTAL_SUSPENDED` and goes quiet. The portal is never expired, so it keeps up to `kMaxPortalHeldBytes` (16 MiB) for the connection's life. `holds_live_portal()` also stays true, so `CloseIdleSessions` counts the connection as busy on every tick and `idle_session_timeout_s` never closes it. A portal bound and never executed has the same effect.
Checked: every assignment of `running_portal_` (`:916`, and the clears at `:966`, `:1000`, `:1030`, `:1291`). `protocol.md` §10 gives a 60 s timeout for any portal and exempts none. `tests/kwp_session_test.cpp:1795-1915` expires only portals named `p` and `q`. Not in `known-gaps.md` or `docs/pending/`.
Proposal: hold the running portal as `std::optional<std::string>` (or a flag beside the name), and add an unnamed-portal cell to the two sweeps' tests. Trade-off: a client that parks the unnamed portal for over 60 s starts to meet `RESOURCE_EXHAUSTED`, which is what the spec already says.

### 07-3. A connection is read without bound while its statement runs, and the backlog is then handled in one reactor turn

Lens: risk
Severity: medium
Confidence: high
Where: `src/server/tcp_server.cpp:567-610`, `:690-702`, `:726-740`, `src/wire/frame_codec.cpp:68`, `:119`
Scenario: Read interest stays armed while `in_flight` is set. Each read is fed to the decoder and no frame is popped, and only the pre-handshake state has a byte cap. A client starts a statement that waits (a lock, a long walk) and streams 8-byte `C_PING` frames behind it: server memory grows at the client's send rate for as long as the statement lasts. At completion `DrainFrames` handles every buffered non-dispatching frame in one loop with no bound and no yield, and each `PopFrame` erases from the front of the whole buffer, so the turn costs the square of the backlog and stalls every other session of that core. The reply side has no cap either: a client that sends `C_PING` and never reads grows the outbox until the keepalive user timeout.
Checked: `OnClientReadable`, `SyncWriteInterest` and the idle sweeps: none drops read interest. The frame ceiling (16 MiB) bounds one frame, not the buffer. The quadratic erase and the 4 KiB reads are H59 (rated low there); the unbounded buffer and the unyielding drain are not recorded. With `auth = scram` the peer must be authenticated, at any role.
Proposal: drop read interest once the decoder holds more than a cap (one maximum frame plus a margin) while a statement runs or while the outbox is over a cap; take a read cursor in the decoder (H59's fix); bound the frames handled per turn. Trade-off: a close from the peer is not seen while read interest is off, so hang-up needs to stay armed (`EPOLLRDHUP`), together with 07-4.

### 07-4. A peer that hangs up or half-closes while its statement runs makes the reactor spin until the statement ends

Lens: risk
Severity: medium
Confidence: high
Where: `src/server/tcp_server.cpp:567-575`, `:1330-1334`, `src/sched/epoll_io_backend.cpp` (`PollReady`)
Scenario: `read()` returns 0, and `CloseClient` with a statement in flight only sets `closing` and asks for the cancel. The descriptor stays registered for reading and is level-triggered, so every later `epoll_wait` returns at once, reads 0 and calls `CloseClient` again. A write parked on a lock or on its commit's sync, which takes no cancel (KG-097, KG-320), keeps its core at 100 % CPU for that time; a pooled client that times out and drops its connections under lock contention is the ordinary case. Apart from the spin, a client that only shuts down its sending side after its request is treated as gone: its statement is cancelled, and a write that commits is never answered.
Checked: no path unregisters or modifies the descriptor at `closing`; only `OnStatementComplete`'s close does. The cancel on a drop is documented (`client-manual.md` §2); the half-close reading and the spin are not recorded.
Proposal: where `closing` is set, set the descriptor's interest to none, or unregister it, and let completion close it. Trade-off: none seen for a full close. Answering a half-closed peer would be a separate choice, since TCP gives no way to tell the two apart at the first zero read.

### 07-5. A column heading longer than 65,535 bytes corrupts the result description

Lens: quiet-wrong
Severity: low
Confidence: high for the encoder; medium for reach
Where: `src/wire/row_codec.cpp:152-162`, `src/exec/query_layer.cpp:257-274`, `src/parser/parser.cpp:3333-3339`, `:4901`
Scenario: `EncodeRowDescription` writes the name's length as 16 bits and then appends every byte of the name. An unaliased expression in a query-layer `SELECT` is headed by its source text, whole. `SELECT CASE WHEN v = '<70,000 characters>' THEN 1 ELSE 0 END FROM t` announces a name of 4,464 or so bytes and sends over 70,000, so the client reads the rest of the name as type oid, length, flags and further fields. Most clients fail to decode; one that does not check reads rows under a wrong shape. The field count is truncated the same way.
Checked: no length bound on an item's text or on a statement below the 16 MiB frame was found (`src/parser`, `include/kds/parser`, `src/server`). A `varchar` literal of that length is legal, since long values spill.
Proposal: cut a heading at a fixed width when it is built (a few hundred bytes), and make the encoder refuse a name or a count past 16 bits. Trade-off: a long heading is no longer the whole source text.

### 07-6. A malformed frame behind a good one in the same read leaves the connection hanging with no error

Lens: risk
Severity: low
Confidence: high
Where: `src/wire/frame_codec.cpp:74-88`, `:103-106`, `src/server/tcp_server.cpp:726-728`, `src/server/kwp_load_server.cpp:312-313`
Scenario: `Feed` validates the header at the front of the buffer only. Where one read holds a valid frame followed by one whose length is out of range, `PopFrame` returns the first, then sets `failed_` and returns `nullopt` for the second. `DrainFrames` takes `nullopt` as "no whole frame yet" and returns. The client gets no `S_ERROR` and no close until it sends another byte, and a client that waits for an answer waits for good.
Checked: neither listener reads the decoder's failed state after the loop. `protocol.md` §2 requires framing corruption to end the connection.
Proposal: after the loop, test `decoder.failed()` and take the same fatal path as a failed `Feed`. Trade-off: none seen.

### 07-7. The default port offers `BULK_LOAD` and answers its frames as unknown

Lens: risk
Severity: low
Confidence: high
Where: `include/kds/wire/handshake.hpp:132-136`, `src/server/tcp_server.cpp:454`, `src/server/kwp_session.cpp:651-657`, `src/server/kwp_load_server.cpp:370`
Scenario: A client negotiates, sees `BULK_LOAD` in the intersection and sends `C_LOAD_BEGIN`. The session's frame switch has no case for the load frames and refuses with `kUnknownFrameType`, then discards to the next `C_SYNC`. Feature detection by the bit is therefore false on the port clients use. In the other direction the load endpoint sets the bit without intersecting it with the client's set, though `bulkinsert.md` §3.1 says both must set it.
Checked: `protocol.md` §3 states the rule "a bit is offered when the frame behind it is answered, and not before" and, in the same paragraph, lists `BULK_LOAD` as offered. Not recorded.
Proposal: take the bit out of the default port's set, and correct `protocol.md` §3; or serve the load frames there (07-12). Trade-off: removing it changes the offered set that a client may have pinned.

### 07-8. The load endpoint ignores a client's demand for TLS

Lens: risk
Severity: low
Confidence: high
Where: `src/server/kwp_load_server.cpp:336-375`, against `src/wire/handshake.cpp:56-64`
Scenario: A client that sets `TLS_REQUIRED` is refused on the default port where the channel is plaintext. The load endpoint never reads the client's capabilities, answers `S_HELLO` and takes the rows in plaintext. With `tls = on` and `kwp_port` open, that port stays plaintext.
Checked: `kwp_port` binds loopback only and is refused under `auth = scram` (`src/server/expeditor.cpp:1048`), which limits the exposure to the host. `client-manual.md` states the loopback bind and says nothing of TLS on this port.
Proposal: run the same `Negotiate` on both endpoints. Trade-off: none seen.

### 07-9. A spent portal keeps every batch it delivered, and a connection keeps its largest reply's buffers for life

Lens: risk
Severity: low
Confidence: high
Where: `src/server/kwp_session.cpp:1161-1167`, `:1191-1204`, `src/server/tcp_server.cpp:682`, `:950`
Scenario: `Deliver` moves `next_batch` on and frees no batch, and `Complete` only sets `complete_sent`. An uncapped `SELECT ... ORDER BY` that returned 200 MB stays in memory after its `S_COMPLETE`, until the portal is bound again or closed - and, for the unnamed portal, no timeout releases it (07-2). Separately `frames_out.clear()` and `outbox.erase()` keep their capacity, so a pool of connections that each once returned a large result holds that much for good.
Checked: a streamed `SELECT` takes its batches out as it ships them and is not affected. KG-352 records that the reply is unbounded while it is built, not that it is kept afterwards.
Proposal: move each batch out as it is sent, drop the sink's batches at `Complete`, and release a buffer whose capacity passes a threshold once it is empty. Trade-off: a connection that returns large results repeatedly allocates again each time.

### 07-10. Every execution of a named statement builds, copies and compares a statement text that the kept parse makes unnecessary

Lens: perf
Severity: low
Confidence: medium; the cost is counted from the source and not measured
Where: `src/server/kwp_session.cpp:286-336`, `:931`, `src/server/command_dispatcher.cpp:11922-11929`
Scenario: Paid per execution of a prepared statement, reads and writes alike. `BindKept` renders each parameter into a substituted text beside the values that fill the parse, `OnExecute` copies that text (H28), and `KeptFor` compares the whole text to find the parse the session already points at. The text is still read by the log line and by any route that parses it again.
Checked: `KeptFor` is the test that the bound parse belongs to the line being dispatched, and a template body sets its own bound statement, so the test cannot simply be dropped.
Proposal: match by identity (the address of the bound text) before comparing bytes, and build the text when a reader asks for it. Trade-off: the lazy text needs every reader of `line` found; the identity test alone is small and safe, and saves only the compare.

### 07-11. Two smaller reply-path costs: TLS copies each reply through four buffers, and `RETURNING` copies its kept description on the wire

Lens: perf
Severity: low
Confidence: high for the copies; not measured
Where: `src/server/tls_channel.cpp:217-276`, `:348-360`, `include/kds/server/result_sink.hpp:63`, `src/server/command_dispatcher.cpp:18067`, `:5108`
Scenario: (a) Per reply under `tls = on`: the plaintext is appended to `pending_plain`, encrypted into the memory BIO, drained in 4 KiB pieces and appended to the outbox, on top of H43's chain. (b) Per write with `RETURNING`: the statement shares its field list so that a sink can take a reference, but only the template's `CarrySink` overrides `DescribeKept`; the wire sink takes the default, which copies the vector and every name.
Checked: the one caller of `DescribeKept` and its overrides, by grep.
Proposal: (a) hand the plaintext to `SSL_write` directly when nothing is pending, and drain into the outbox's own tail; (b) let the wire sink hold the shared list. Trade-off: (a) must keep the retry rule for a partial write.

### 07-12. The load endpoint is a second server of about 830 lines on core 0, and it runs whole chunks and the commit's sync inside the I/O handler

Lens: dead (removal candidate), scaling
Severity: medium
Confidence: high for the structure; the stall's length is not measured
Where: `src/server/kwp_load_server.cpp:251-313`, `:574`, `:594-600`, `src/server/command_dispatcher.cpp:2152-2161`
Scenario: Each `C_LOAD_CHUNK` (up to 65,535 rows) is decoded and executed by one synchronous `ExecuteInsert` in the readable handler, and `C_LOAD_END` runs `COMMIT` through `DispatchInternal`, whose group commit blocks. Both are paid by every session on core 0: no other task runs there for the chunk, or for the log sync. Loads never use another core, whatever `cores` is. The endpoint has no TLS, no authentication and no sweeps, and repeats the transport (H86).
Checked: `bulkinsert.md` §3 describes the separate listener and its chunk flow control and states no cost to core 0's other sessions. The duplication is H86.
Proposal: serve the load frames through `KwpSession` on the default port, with a chunk run as a statement task, and delete the second listener and `kwp_port`. That gives loads TLS, roles, every core and a parked commit, and makes 07-7's bit true. Trade-off: a milestone, not a patch: a modal load state in `KwpSession`, and a retired config key.

### 07-13. Four small defects

Lens: risk
Severity: low
Confidence: high, except as noted
Where: as named
Scenario:
  - `src/server/tcp_server.cpp:484-492`: where `RegisterIoHandler` fails for an adopted connection, the client is erased without `UnregisterCancel`, so its cancel-registry entry stays. Reached only when `epoll_ctl` fails.
  - `src/server/tcp_server.cpp:733-736`: `C_TERMINATE` pipelined behind a large reply gets one best-effort flush and then the close, so what the socket did not take is lost. KG-372 records this for the idle close only.
  - `src/exec/type_literals.cpp:70`: a `DATE` parameter near the top of `int32` overflows a signed add in `CivilFromDays`. Undefined behaviour from client bytes; in practice it wraps to a year the literal parser refuses.
  - `src/server/kwp_session.cpp:728`: the authenticated path answers `handshake_.max_version` and not the negotiated version. Latent while only version 1 exists.
Checked: each at its line; none found in `known-gaps.md` or `docs/pending/`.
Proposal: unregister on the failure path; close after the outbox drains, with a bound; range-check the day count before converting; keep the negotiated version. Trade-off: a drain before close holds a slow peer's connection for its bound.

### 07-14. One function in the slice is dead

Lens: dead
Severity: low
Confidence: high
Where: `src/server/kwp_session.cpp:463`
Scenario: `WireResultSink::Reset` has no production caller. The rest of the mechanical list for this slice is not dead weight: `scram::Client`, `TlsContext::NewClient`, `TlsChannel::handshake_done`/`peer_closed`, the client-half encoders and decoders, `portal_count`/`statement_count` and `set_auth_gate_factory` are the other end of the protocol or test seams. `kNotice`, `kCompression` and `kAuthMtls` are reserved wire numbers and stay.
Checked: grep over `src/` and `include/`.
Proposal: delete `Reset`. Trade-off: none.

## Recorded and still open

- H28: `C_EXECUTE` copies the bound text (`src/server/kwp_session.cpp:931`).
- H43: one allocation per row and the copy chain on the reply path (`src/server/tcp_server.cpp:673-684`).
- H59: front erase per popped frame and 4 KiB reads (`src/wire/frame_codec.cpp:119`, `src/server/tcp_server.cpp:571`).
- H86: the load server's duplicate transport, without `CLOEXEC` and with an unbounded accept loop (`src/server/kwp_load_server.cpp:251-258`).
- KG-097, KG-320: statements that take no cancel; 07-4 makes each one a spin when the peer leaves.
- KG-352: an uncapped portal's reply is unbounded.
- KG-370: sockets before the handshake are not capped; 07-1 is a consequence it does not state.
- KG-371, KG-372, KG-373, KG-374: the connection-limit and idle-close notes, unchanged.

## Checked and sound

- Parameter and row decoding: every length is tested against the bytes left before it is used, and counts are 16 bits.
- The frame ceiling is applied before a payload is buffered, and the pre-handshake cap counts the decoder's bytes (H10 is fixed).
- SCRAM: failures close, digests are compared in constant time, and an unknown user takes the mock path.
- TLS: the error queue is cleared per call, and a channel is not entered again after a fatal error.
- Connection moves happen only at a transaction's head with no statement running; seat and cancel entry travel with the connection.
- A close during a statement defers the erase, so the coroutine's session and buffers outlive it while the reactor runs.
- Kept parses hold no catalog state, so DDL between bind and execute is met at compile.
- A cancel writes its flag before its kick, and a cancel that lands on `C_SYNC` answers `S_READY` (H21 is fixed).
