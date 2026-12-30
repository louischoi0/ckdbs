#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "kds/base/status.hpp"

// KWP/1 - the KDS wire protocol (docs/spec/protocol.md).
// This header holds the frame format, frame catalog, capability bits,
// durability levels, and the wire error-code taxonomy, plus the
// FrameHeader codec and FrameDecoder declarations whose bodies live in
// src/wire/frame_codec.cpp (docs/inflight/in-progress/protocol-wp.md P06) - the same
// declare-in-header/implement-in-cpp split as kds::storage::Keystone
// (keystone.hpp/.cpp) and kds::server::TcpServer (tcp_server.hpp/.cpp).
//
// Frame layout (docs/spec/protocol.md §2): every message in both directions is
// one frame: `{length u32 LE, type u8, flags u8, reserved u16, payload}`.
// `length` counts everything after itself (type..payload), i.e.
// `kMinFrameLength + payload.size()`, NOT the 4 `length` bytes themselves.
// Encoding is little-endian end to end (docs/spec/protocol.md D5) regardless
// of host byte order (rules.md §7's platform pin is still [OPEN], so
// nothing here may assume a little-endian host) - hence explicit
// shift/mask byte assembly in the .cpp rather than a host-native memcpy,
// the same "never assume implementation-defined layout" principle
// rules.md §5 applies to bit-packed fields, extended here to multi-byte
// wire integers.

namespace kds::wire {

// ---- Frame header (docs/spec/protocol.md §2) ------------------------------------

inline constexpr std::size_t kLengthOffset = 0;
inline constexpr std::size_t kTypeOffset = 4;
inline constexpr std::size_t kFlagsOffset = 5;
inline constexpr std::size_t kReservedOffset = 6;
inline constexpr std::size_t kFrameHeaderSize = 8;  // payload starts here

// type(1) + flags(1) + reserved(2): every frame's `length` field must be
// at least this even with an empty payload; less than this is a framing
// violation (bad length, resync impossible - docs/spec/protocol.md §2).
inline constexpr std::uint32_t kMinFrameLength = 4;

// Sanity ceiling on a frame's `length` field. **Ratified 2026-08-31 as
// KW-D2** (`instructions/v2.7.0/kw-ratification.md`), which confirmed the
// value this header already held rather than moving it.
//
// It is a ceiling on a *declared* length, not a sizing target: it exists so
// a corrupt or hostile `length` is refused before the decoder allocates
// against it. So it wants to sit far above any legitimate frame and far
// below what would let one connection exhaust the server. The largest
// legitimate frame is a row batch, whose target is `kRowBatchTargetBytes`
// (64 KiB, §9's builder), making this 256x the largest thing the server
// intends to send; a per-connection buffer bounded here is affordable.
inline constexpr std::uint32_t kMaxFrame = 16u * 1024u * 1024u;

// The size a server aims at when it seals an `S_ROW_BATCH`
// (docs/spec/protocol.md §7, "batch size server-chosen, default target
// <= 64 KiB per frame"). **Ratified 2026-08-31 with KW-D2**, which named it
// as the quantity `kMaxFrame` is a multiple of.
//
// A *target*, not a ceiling: a batch is sealed once appending the next row
// would carry it past this, so one row wider than the target still ships
// whole - the alternative is a row nothing can ever send. `kMaxFrame` is
// the ceiling, 256x above.
inline constexpr std::size_t kRowBatchTargetBytes = 64u * 1024u;

// Decoded form of the 8-byte frame header.
struct FrameHeader {
    std::uint32_t length;
    std::uint8_t type;
    std::uint8_t flags;
    std::uint16_t reserved;  // 0; receivers ignore (spec §2)

    // Packs the header into its 8-byte wire form (explicit little-endian
    // byte assembly - see file comment). Never fails: every FrameHeader
    // value is representable.
    std::array<std::byte, kFrameHeaderSize> Encode() const noexcept;

    // Unpacks a wire header. Fails with InvalidArgument if `bytes` is
    // shorter than kFrameHeaderSize. Does not validate `length` against
    // kMinFrameLength/kMaxFrame - callers (FrameDecoder) apply those
    // framing-level checks, since a bare header decode has no way to
    // know the caller's buffering policy.
    static StatusOr<FrameHeader> Decode(std::span<const std::byte> bytes);
};

// ---- Frame catalog (docs/spec/protocol.md §4) -----------------------------------
// Values are frozen and append-only from the moment any wire client
// exists: never renumber, never reuse a retired value. Client and server
// frame types are separate enums, not a shared numbering space - which
// one applies is determined by which side of the connection is decoding,
// not by the numeric value alone (mirrors how the spec itself lists them
// as two separate catalogs).

// **One registry per direction, and this is it** (unified 2026-08-31,
// milestone KW): a frame's meaning may not depend on which endpoint
// receives it, so the v0 load endpoint's frames share this numbering,
// appended at 16+.
enum class ClientFrameType : std::uint8_t {
    kHello = 1,
    kParse,
    kBind,
    kExecute,
    kContinue,
    kDescribe,
    kClose,
    kSync,
    kTxnBegin,
    kTxnCommit,
    kTxnAbort,
    kPing,
    kCancel,
    kTerminate,
    // The authentication sub-frame (§3's `[PROPOSED shape]`, proposed and
    // built 2026-08-31 as P07). One frame in each direction carrying one
    // SCRAM message, which is what §14 committed to: "KWP will carry these
    // same SCRAM message bodies in handshake frames; only this line
    // framing is protocol-specific" (`server/auth.hpp`). It takes the last
    // base-block number because it is the last frame the base block will
    // need - every other §4 frame is already numbered above.
    kAuth = 15,
    // The bulk-load block, gated by `kCapBulkLoad` (kwp_types.hpp): the
    // capability bit is bit 16 and the frames start at 16, so a reader of
    // either can find the other.
    kLoadBegin = 16,
    kLoadChunk,
    kLoadEnd,
    kLoadAbort,
};

enum class ServerFrameType : std::uint8_t {
    kHello = 1,
    kReady,
    kParseOk,
    kBindOk,
    kRowDesc,
    kRowBatch,
    kPortalSuspended,
    kComplete,
    kTxnOk,
    kError,
    kPong,
    kNotice,
    kAuth = 13,  // the server half of the exchange above
    kLoadReady = 16,
    kLoadAck,
};

// ---- Capabilities (docs/spec/protocol.md §3) ------------------------------------
// Bitset negotiated during the handshake; the session's active set is
// the intersection of the client's and server's bits.

enum class Capability : std::uint64_t {
    kStreaming = std::uint64_t{1} << 0,
    kCancel = std::uint64_t{1} << 1,
    kTlsRequired = std::uint64_t{1} << 2,
    kCompression = std::uint64_t{1} << 3,  // [OPEN] - shape not yet specified
    // `S_READY` carries `kReadySessionDefaults` in its frame flags (DJ-S2,
    // §3, §10): the session is at a new connection's settings. A flag on an
    // existing frame, so it is sent only to a client that offered this bit.
    kSessionDefaults = std::uint64_t{1} << 4,
    // `C_TXN_BEGIN` carries an access byte after its durability byte
    // (FB-S4, KG-272): a server offering this bit reads it; one that does
    // not would ignore it and open `READ WRITE`, so a client asks for
    // `READ ONLY` by the byte only where the bit was granted.
    kTxnAccess = std::uint64_t{1} << 5,
};

// `C_TXN_BEGIN`'s optional second byte, under `Capability::kTxnAccess`.
// Absent is `kSessionDefault`: the session's role decides, as a bare
// `BEGIN`'s does (`READ ONLY` on a `readonly` connection, CS-Q3 (a)).
enum class AccessMode : std::uint8_t {
    kSessionDefault = 0,
    kReadWrite = 1,
    kReadOnly = 2,
};

// `S_READY`'s frame flags, bit 0 (§3), under `Capability::kSessionDefaults`:
// the session's settings are a new connection's and it holds no statement
// and no portal.
inline constexpr std::uint8_t kReadySessionDefaults = 0x1;

// ---- Durability (docs/spec/protocol.md §9) --------------------------------------
// Per-transaction protocol field, carried by `C_TXN_BEGIN`. The numbering
// mirrors `docs/spec/wal.md` §1's D1/D2/D3 - **confirmed 2026-08-31**, when
// that document and `wal::DurabilityClass` both existed to be checked
// against: `kStrict`/`kGroup`/`kRelaxed` are 1/2/3 in both, so the wire
// value is the engine value and the engine class is a range check
// rather than a translation table.
//
// Zero is the wire's own value and has no engine counterpart: it means
// "whatever this session's default is", which is a statement about the
// session and not about a class (`Session::EffectiveDurability`).
enum class DurabilityLevel : std::uint8_t {
    kSessionDefault = 0,
    kStrict = 1,   // D1
    kGroup = 2,    // D2
    kRelaxed = 3,  // D3
};

// ---- Error taxonomy (docs/spec/protocol.md §11) ---------------------------------
// Wire-level error categories: deliberately a superset of
// kds::StatusCode (kds/base/status.hpp). kInternal/kProtocol have no
// engine-level Status equivalent - they are wire/session-only
// categories that can occur before or outside any engine call (e.g. a
// malformed frame is kProtocol, not any kind of Status). kUnsupported
// (parser-v2.md I18) and kCancelled (BA-S15) have engine codes and map
// from them.
// The Status -> ErrorCategory mapping table is the error registry
// (`wire/error_registry.hpp`, src/wire/error_registry.cpp), with its
// append-only golden-list guard.
//
// StatusCode::kTxnConflict maps to kTxnConflict with **retryable = 1**,
// which docs/spec/protocol.md §11 makes part of the compatibility surface;
// the registry takes the bit from kds::IsRetryable, never per category by
// hand (error_registry.hpp R1).
enum class ErrorCategory : std::uint16_t {
    kInvalidArgument = 0,
    kNotFound,
    kAlreadyExists,
    kOutOfSpace,
    kOutOfRange,
    kCorruption,
    kIoError,
    kInternal,
    kProtocol,
    kUnsupported,
    kTxnConflict,
    kCancelled,
    // Appended for StatusCode::kCardinalityViolation. Spec §11 says
    // categories "mirror engine Status" over an open-ended list, so a new
    // engine code earns a category rather than being folded into
    // kInvalidArgument - a client cannot fix a cardinality violation by
    // fixing its arguments. Appended at the end and never renumbered:
    // the numbering is the compatibility surface.
    kCardinalityViolation,
    // Appended for StatusCode::kResourceExhausted, same reasoning as
    // above: a client cannot fix a spent work budget by fixing its
    // arguments, so folding it into kInvalidArgument would misdirect.
    kResourceExhausted,
    // Appended for StatusCode::kUnknownOutcome (SS1,
    // docs/spec/crosscore.md §6 (the ship it names is retired)). It earns a category more
    // clearly than either above it: every other category in this list
    // means the statement did not take effect, and this one means nobody
    // can say whether it did. A client that cannot tell it apart cannot
    // write a correct retry loop, which is the whole reason categories
    // mirror engine Status rather than being coarsened.
    kUnknownOutcome,
    // Appended for StatusCode::kNotImplemented (2026-08-31), which is the
    // half of the refusal pair a later release can lift; base/status.hpp
    // carries the test that separates the two.
    kNotImplemented,
    // Appended for StatusCode::kFkViolation and kAssertionViolation
    // (2026-08-31, P12). Both earn a category on the rule above and on a
    // fact the newline protocol already established: `ErrorReply` gives
    // each of them a token a client switches on (`FK_VIOLATION`,
    // `ASSERTION_VIOLATION`), so folding either into kInvalidArgument here
    // would make the binary protocol *less* discriminating than the text
    // one it replaces - and a client library ported across would lose a
    // branch it already has.
    //
    // **After `kNotImplemented`, not before**, and the order is the whole
    // point of appending: `kNotImplemented` reached `main` first, so it is
    // 15 to anything already compiled against it. These two take 16 and 17.
    kFkViolation,
    kAssertionViolation,
    // Appended for StatusCode::kTransitionViolation (BV-Q3), 18, on the
    // same rule as the two above it.
    kTransitionViolation,
    // Appended for StatusCode::kReadOnlyTransaction (CS), 19.
    kReadOnlyTransaction,
    // Appended for StatusCode::kPlanUnmet (FO-S1), 20.
    kPlanUnmet,
    // Appended for StatusCode::kCheckViolation (GB-S2, GB-Q5), 21.
    kCheckViolation,
};

// Packs a wire error code as `category u16 << 16 | detail u16` (spec
// §11). Detail codes are append-only per category; the taxonomies are in
// `wire/error_registry.hpp` (`ProtocolDetail`, `ResourceDetail`).
constexpr std::uint32_t MakeErrorCode(ErrorCategory category, std::uint16_t detail) noexcept {
    return (static_cast<std::uint32_t>(category) << 16) | detail;
}

// ---- Handshake payloads (docs/spec/protocol.md §3) ------------------------------
// **They live in kwp_types.hpp, with their codecs**: `ClientHello` /
// `ServerHello` are the payloads, `EncodeClientHello` and friends their
// codecs, and the *negotiation* over them is `wire/handshake.hpp` (P07).

// ---- Frame codec (docs/inflight/in-progress/protocol-wp.md P06; bodies in frame_codec.cpp) -----

// One fully-received frame, as produced by FrameDecoder::PopFrame().
struct DecodedFrame {
    std::uint8_t type;
    std::uint8_t flags;
    std::vector<std::byte> payload;
};

// Encodes a complete frame (header + payload) ready to write to a
// socket. `header.length`/`header.reserved` are computed here; callers
// only supply `type`/`flags`/`payload`.
std::vector<std::byte> EncodeFrame(std::uint8_t type, std::uint8_t flags,
                                    std::span<const std::byte> payload);

// The same frame, appended to `out`. `write(out)` appends the payload
// itself, so nothing is built to be copied; the header is patched after it.
void PatchFrameHeader(std::vector<std::byte>& out, std::size_t at, std::uint8_t type,
                      std::uint8_t flags);
template <typename WritePayload>
void AppendFrame(std::vector<std::byte>& out, std::uint8_t type, std::uint8_t flags,
                 WritePayload&& write) {
    const std::size_t at = out.size();
    out.resize(at + kFrameHeaderSize);
    write(out);
    PatchFrameHeader(out, at, type, flags);
}

// Accumulates arbitrary byte chunks from a stream (TCP has no message
// boundaries - a chunk may split a frame anywhere, including mid-header)
// and yields complete frames as they close. Not thread-safe; one decoder
// per connection.
//
// Internal buffering here is a plain growing std::vector with front
// erasure on each popped frame - correctness-first for this standalone
// codec. The zero-allocation steady-state discipline docs/spec/sched.md and
// docs/inflight/in-progress/protocol-wp.md's standing instructions require is a property of
// the *reactor integration* (docs/inflight/in-progress/protocol-wp.md P13), not this class in
// isolation; revisit buffer reuse when this is wired into the real
// per-connection I/O path.
class FrameDecoder {
public:
    // Feeds newly-arrived bytes. Returns Corruption once a frame's
    // declared `length` is seen to violate kMinFrameLength/kMaxFrame -
    // checked as soon as a full header is buffered, even if the rest of
    // the frame hasn't arrived yet, so a hostile/broken peer can't force
    // unbounded buffering before the violation is caught. Once failed(),
    // every subsequent Feed() keeps failing without inspecting `bytes`:
    // per docs/spec/protocol.md §2, "on framing-level corruption where resync
    // is impossible, connection close" - a caller must not be able to
    // resync on garbage after this point.
    Status Feed(std::span<const std::byte> bytes);

    // Pops one fully-received frame, if any is buffered (FIFO order).
    // Returns std::nullopt if failed() or no complete frame is available
    // yet - never crashes on a partial buffer.
    std::optional<DecodedFrame> PopFrame();

    bool failed() const noexcept { return failed_; }

    // Bytes held and not yet popped: a partial frame, and any whole frames
    // behind it. What a caller's memory budget (the server's pre-auth cap)
    // must count, since `Feed` takes the bytes out of the caller's inbox.
    std::size_t buffered() const noexcept { return buffer_.size(); }

private:
    std::vector<std::byte> buffer_;
    bool failed_ = false;
};

}  // namespace kds::wire
