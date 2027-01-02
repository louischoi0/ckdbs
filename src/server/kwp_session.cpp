#include "kds/server/kwp_session.hpp"

#include "kds/storage/miss_refusal.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <limits>
#include <utility>

#include "kds/base/float64.hpp"
#include "kds/base/interval.hpp"
#include "kds/base/uuid.hpp"
#include "kds/catalog/well_known.hpp"
#include "kds/exec/type_literals.hpp"
#include "kds/parser/fingerprint.hpp"
#include "kds/parser/plan_clause.hpp"

// The KWP/1 session (`docs/spec/protocol.md`). Every rule is argued on
// the header; this file is the frames.

namespace kds::server {

namespace {

using wire::ClientFrameType;
using wire::ErrorCategory;
using wire::ProtocolDetail;
using wire::ResourceDetail;
using wire::ServerFrameType;
using wire::Severity;

// `C_DESCRIBE` / `C_CLOSE` kinds. Two values, frozen with the frames.
constexpr std::uint8_t kKindStatement = 1;
constexpr std::uint8_t kKindPortal = 2;

// `S_READY.txn_state` (§3). The engine's own three states, in the same
// order `Session::State` numbers them - one numbering, not two.
constexpr std::uint8_t TxnStateOf(const Session& session) noexcept {
    return static_cast<std::uint8_t>(session.state());
}

// `S_TXN_OK.flags` bit 0 (§9): "for D3 the reply carries flags.RELAXED=1 so
// audit logs can distinguish ack semantics".
constexpr std::uint8_t kTxnOkRelaxed = 0x1;

wire::WireError Protocol(ProtocolDetail detail, std::string message) {
    return wire::ProtocolError(detail, std::move(message), Severity::kError);
}

// A vector parameter's bytes, admitted (`exec::AdmitVector`): 4 a dimension, N
// the description's `type_mod` or, where that is 0, the bytes' own. Both roads
// of a bind ask here, so one value is refused or taken by both.
StatusOr<std::string> VectorOf(const wire::BoundParam& param) {
    const std::span<const std::byte> bytes = *param.bytes;
    const std::size_t own = bytes.size() / catalog::kVectorElementBytes;
    const std::size_t dimensions = param.type_mod != 0 ? param.type_mod : own;
    if (!catalog::IsVectorDimensions(dimensions)) {
        return Status::InvalidArgument("C_BIND: a vector parameter of " +
                                       std::to_string(dimensions) + " dimensions, not 1 to " +
                                       std::to_string(catalog::kMaxVectorDimensions));
    }
    auto admitted = exec::AdmitVector(
        std::string(reinterpret_cast<const char*>(bytes.data()), bytes.size()),
        static_cast<std::uint32_t>(dimensions));
    if (!admitted.ok()) return admitted.status().WithContext("C_BIND");
    return admitted;
}

// ---- A bound parameter as a SQL literal ---------------------------------
//
// The header argues why substitution rather than value binding. This is the
// whole of it: one arm per storable type, each producing the literal text
// this engine's own lexer reads back as the same value.
//
// **Every arm renders through the type's own formatter** where one exists
// (`exec::FormatDate`, `FormatTimestamp`, `FormatDecimal`), which are the
// inverses of the `Parse*Literal` functions the encoder validates with. A
// second rendering here would be the drift `type_literals.hpp`'s "one
// parser per type, two callers, zero drift" header refuses.
StatusOr<std::string> LiteralOf(const wire::BoundParam& param) {
    if (!param.bytes.has_value()) return std::string("NULL");
    const std::span<const std::byte> bytes = *param.bytes;

    auto load_at = [&](std::size_t at, std::size_t width) -> std::uint64_t {
        std::uint64_t u = 0;
        for (std::size_t i = 0; i < width && at + i < bytes.size(); ++i) {
            u |= static_cast<std::uint64_t>(std::to_integer<std::uint8_t>(bytes[at + i]))
                 << (8 * i);
        }
        return u;
    };
    auto load = [&](std::size_t width) { return load_at(0, width); };
    auto signed_of = [&](std::size_t width) -> std::int64_t {
        const std::uint64_t u = load(width);
        const unsigned shift = static_cast<unsigned>(64 - 8 * width);
        // Sign-extend by shifting the value up to the top and back down as
        // a signed quantity - the same widening the row codec's decode
        // does, spelled once.
        return static_cast<std::int64_t>(u << shift) >> shift;
    };

    const std::int16_t want = wire::WireTypeLen(param.type_oid);
    if (want >= 0 && bytes.size() != static_cast<std::size_t>(want)) {
        return Status::InvalidArgument(
            "C_BIND: a parameter of type " + std::to_string(param.type_oid) + " carries " +
            std::to_string(bytes.size()) + " bytes where " + std::to_string(want) +
            " are its width; a disagreeing length is never interpreted");
    }

    switch (param.type_oid) {
        case catalog::kTypeValInt8:
        case catalog::kTypeValInt16:
        case catalog::kTypeValInt32:
        case catalog::kTypeValInt64:
            return std::to_string(signed_of(static_cast<std::size_t>(want)));
        case catalog::kTypeValUint64:
            // Unsigned, because the upper half of the range is exactly what
            // a `uint64` column exists to hold and a signed rendering would
            // spell it as a negative number.
            return std::to_string(load(8));
        case catalog::kTypeValBool:
            // `0`/`1`: this grammar has no boolean literal, which the row
            // encoder says in as many words.
            return load(1) != 0 ? std::string("1") : std::string("0");
        case catalog::kTypeValDate:
            return "'" + exec::FormatDate(static_cast<std::int32_t>(signed_of(4))) + "'";
        case catalog::kTypeValTimestamp:
            return "'" + exec::FormatTimestamp(signed_of(8)) + "'";
        case catalog::kTypeValDecimal:
            return exec::FormatDecimal(signed_of(8), catalog::DecimalScaleOf(param.type_mod));
        case catalog::kTypeValDecimalWide: {
            // 16 LE bytes, **low half first** (§6). The high half carries
            // the sign, so it is the one read as signed.
            const Int128 value =
                Int128FromHalves(static_cast<std::int64_t>(load_at(8, 8)),
                                 static_cast<std::int64_t>(load_at(0, 8)));
            return exec::FormatDecimalWide(value, catalog::DecimalScaleOf(param.type_mod));
        }
        case catalog::kTypeValUuid: {
            std::int64_t high = 0;
            std::int64_t low = 0;
            LoadUuid(bytes.first<kUuidBytes>(), high, low);  // `want` checked the width
            return "'" + exec::FormatUuid(high, low) + "'";
        }
        case catalog::kTypeValInterval: {
            const auto field = bytes.first<kIntervalBytes>();  // `want` checked the width
            if (!IntervalPadIsZero(field)) {
                return Status::InvalidArgument(
                    "C_BIND: the last four bytes of an interval parameter must be zero");
            }
            std::int64_t months = 0;
            std::int64_t micros = 0;
            LoadInterval(field, months, micros);
            return "'" + exec::FormatInterval(months, micros) + "'";
        }
        case catalog::kTypeValBytea:
            // Its literal, twice its bytes. A bound value is what its literal
            // lexes to (`kept_parse.hpp`, EA-R1), so it is no kind of its own.
            return "'" +
                   exec::FormatBytes({reinterpret_cast<const char*>(bytes.data()), bytes.size()}) +
                   "'";
        case catalog::kTypeValVector: {
            auto value = VectorOf(param);
            if (!value.ok()) return value.status();
            return "'" + exec::FormatVector(value.value()) + "'";
        }
        case catalog::kTypeValVarchar:
        case catalog::kTypeValChar: {
            std::string text(reinterpret_cast<const char*>(bytes.data()), bytes.size());
            if (text.find('\'') != std::string::npos) {
                return Status::InvalidArgument(
                    "C_BIND: a text parameter containing a single quote cannot be bound; this "
                    "engine's SQL text has no escape for a quote inside a string literal, so "
                    "the value has no spelling any statement can carry - through this protocol "
                    "or through the newline one (docs/inflight/known-gaps.md)");
            }
            return "'" + text + "'";
        }
        case catalog::kTypeValFloat: {
            auto bits = exec::AdmitFloat64(Float64Of(signed_of(8)));
            if (!bits.ok()) return bits.status().WithContext("C_BIND");
            return exec::FormatFloat64Bare(bits.value());
        }
        default:
            return Status::InvalidArgument("C_BIND: unknown parameter type " +
                                          std::to_string(param.type_oid));
    }
}

Status EndsInString() {
    return Status::InvalidArgument("C_BIND: the statement ends inside a string literal");
}

// **One scan over the statement text, and only one.**
//
// A placeholder is a `?` that is neither inside a string literal nor inside
// a comment. Both exclusions are the lexer's own rules read back
// (`src/parser/lexer.cpp`): a literal runs from `'` to the next `'` with no
// escaping, and `--` runs to the end of the line (so `WHERE v = ? -- don't`
// does not read its apostrophe as opening a literal).
//
// `on_placeholder` is called for each one, in order, and answers the text
// to splice in; `out`, when given, collects the rewritten statement. Two
// callers - `C_PARSE` counts, `C_BIND` substitutes - because counting is
// substituting with nothing to splice, and writing the scan twice is how
// one of the two comes to know a rule the other does not.
template <typename OnPlaceholder>
Status ScanPlaceholders(std::string_view sql, std::string* out,
                        OnPlaceholder&& on_placeholder) {
    bool in_string = false;
    for (std::size_t i = 0; i < sql.size(); ++i) {
        const char c = sql[i];
        if (!in_string && c == '-' && i + 1 < sql.size() && sql[i + 1] == '-') {
            const std::size_t eol = sql.find('\n', i);
            const std::size_t end = eol == std::string_view::npos ? sql.size() : eol;
            if (out != nullptr) out->append(sql.substr(i, end - i));
            i = end - 1;  // the loop's ++i lands on the newline, or ends
            continue;
        }
        if (c == '\'') in_string = !in_string;
        if (c != '?' || in_string) {
            if (out != nullptr) out->push_back(c);
            continue;
        }
        if (Status s = on_placeholder(out); !s.ok()) return s;
    }
    return in_string ? EndsInString() : Status::OK();
}

// One literal pasted where its `?` stood. A negative value pasted after a
// `-` would read `--` and open a line comment that eats the rest of the
// statement: `x -?` bound with -5 is `x --5 WHERE ...`, with no WHERE. A
// space keeps it a minus and a negative literal.
void Paste(std::string& dst, std::string_view literal) {
    if (!dst.empty() && dst.back() == '-' && !literal.empty() && literal.front() == '-') {
        dst += ' ';
    }
    dst += literal;
}

StatusOr<std::string> Substitute(std::string_view sql,
                                 const std::vector<wire::BoundParam>& params) {
    std::string out;
    out.reserve(sql.size() + params.size() * 8);
    std::size_t next = 0;
    Status scanned = ScanPlaceholders(sql, &out, [&](std::string* dst) -> Status {
        if (next >= params.size()) {
            return Status::InvalidArgument(
                "C_BIND: the statement has more '?' placeholders than the " +
                std::to_string(params.size()) + " parameters bound");
        }
        auto literal = LiteralOf(params[next++]);
        if (!literal.ok()) return literal.status();
        Paste(*dst, literal.value());
        return Status::OK();
    });
    if (!scanned.ok()) return scanned;
    if (next != params.size()) {
        return Status::InvalidArgument("C_BIND: " + std::to_string(params.size()) +
                                       " parameters were bound to a statement with " +
                                       std::to_string(next) + " '?' placeholders");
    }
    return out;
}

// **A kept parse's bind** (EA-S1, `parser/kept_parse.hpp`): every value in
// the form its substituted literal lexes to - a number through `LiteralOf`'s
// own spelling, a string from its bytes, so a quote binds - and the text the
// dispatch is handed, each `?` its literal or, for a string no literal can
// spell and a vector held as its bytes, left a `?`. Null where the text path
// answers the bind instead: a NULL among the values (a NULL literal is shape,
// the header's last rule), or a count the kept parse disagrees with, whose
// refusal is the text path's.
//
// The `?`s stand at `hole_offsets()`, in marker order, so the text is spans
// appended and no scan. `Paste`'s space is never owed: a `?` against a `-`
// keeps no parse. What the lexer reads and `ScanPlaceholders` refuses - a
// text ending inside a string literal - is refused here as there.
StatusOr<std::shared_ptr<const parser::BoundStatement>> BindKept(
    const std::shared_ptr<const parser::KeptParse>& kept, std::string_view sql,
    bool ends_in_string, const std::vector<wire::BoundParam>& params) {
    if (params.size() != kept->holes()) return std::shared_ptr<const parser::BoundStatement>();
    std::vector<parser::HoleValue> values;
    values.reserve(params.size());
    std::string text;
    text.reserve(sql.size() + params.size() * 8);
    std::size_t copied = 0;
    for (std::size_t i = 0; i < params.size(); ++i) {
        const wire::BoundParam& param = params[i];
        if (!param.bytes.has_value()) return std::shared_ptr<const parser::BoundStatement>();
        const std::size_t at = kept->hole_offsets()[i];
        text.append(sql.substr(copied, at - copied));
        copied = at + 1;
        if (param.type_oid == catalog::kTypeValVarchar || param.type_oid == catalog::kTypeValChar) {
            std::string value(reinterpret_cast<const char*>(param.bytes->data()),
                              param.bytes->size());
            if (value.find('\'') == std::string::npos) {
                text.append(1, '\'').append(value).append(1, '\'');
            } else {
                text += '?';
            }
            values.push_back(parser::HoleValueOfString(std::move(value)));
            continue;
        }
        // A vector a write gives a column whole, as its bytes: its text, and the
        // lexing and the parse of it, cost a write more than the write
        // (TYPE-AC-001-S0, H5). Anywhere else it is its literal, below.
        if (param.type_oid == catalog::kTypeValVector && kept->TakesBytes(i)) {
            auto bytes = VectorOf(param);
            if (!bytes.ok()) return bytes.status();
            text += '?';
            parser::HoleValue value;
            value.value.type = parser::ValueType::kVector;
            value.value.str_val = std::move(bytes.value());
            values.push_back(std::move(value));
            continue;
        }
        // Every other value through its own spelling.
        auto literal = LiteralOf(param);
        if (!literal.ok()) return literal.status();
        std::string& digits = literal.value();
        text += digits;
        if (param.type_oid == catalog::kTypeValInt8 || param.type_oid == catalog::kTypeValInt16 ||
            param.type_oid == catalog::kTypeValInt32 || param.type_oid == catalog::kTypeValInt64) {
            std::int64_t number = 0;
            std::from_chars(digits.data(), digits.data() + digits.size(), number);
            values.push_back(parser::HoleValueOfInteger(number, std::move(digits)));
            continue;
        }
        // Read as the lexer reads it.
        auto value = parser::HoleValueOfLiteral(digits);
        if (!value.ok()) return value.status();
        values.push_back(std::move(value.value()));
    }
    text.append(sql.substr(copied));
    if (ends_in_string) return EndsInString();
    // The count agrees (above), so a refusal here is a compared value's fold
    // (TMPL-AA-001-S3), or a value a `LIMIT`, an `OFFSET` or a `LIKE` does not
    // take: answered by the text path, as the substituted text's
    // dispatch answers it - at execution, and for a `SELECT` by the query
    // layer behind the native refusal (EA-R1).
    auto bound = parser::Bind(kept, std::move(values), std::move(text));
    if (!bound.ok()) return std::shared_ptr<const parser::BoundStatement>();
    return bound;
}

// The `?` count, by the same scan. Reported at `C_PARSE` so a client knows
// how many parameters `C_BIND` owes. `ends_in_string` answers whether every
// `C_BIND` of the text is refused for it (`EndsInString`).
std::uint32_t PlaceholderCount(std::string_view sql, bool* ends_in_string) {
    std::uint32_t n = 0;
    const Status scanned = ScanPlaceholders(sql, nullptr, [&](std::string*) {
        ++n;
        return Status::OK();
    });
    *ends_in_string = !scanned.ok();
    return n;
}

}  // namespace

// ---- WireResultSink ------------------------------------------------------

Status WireResultSink::Describe(std::vector<wire::FieldDescription> fields) {
    if (Status s = wire::CheckRowDescription(fields); !s.ok()) return s;
    fields_ = std::move(fields);
    described_ = true;
    return Status::OK();
}

Status WireResultSink::EncodeProjectedRow(std::span<const exec::ColumnRef> projection,
                                          std::span<const std::uint32_t> types,
                                          const exec::ChainFrame& frame, std::string& out) {
    out.clear();
    std::vector<std::byte> bytes;
    bytes.reserve(projection.size() * 12);
    for (std::size_t i = 0; i < projection.size(); ++i) {
        const std::uint32_t type_val =
            wire::WireValueType(i < types.size() ? types[i] : 0, projection[i].col_pos);
        const std::uint32_t type_mod = i < fields_.size() ? fields_[i].type_mod : 0;
        if (Status s = wire::EncodeValue(type_val, type_mod, frame.Get(projection[i]), bytes);
            !s.ok()) {
            return s;
        }
    }
    out.assign(reinterpret_cast<const char*>(bytes.data()), bytes.size());
    return Status::OK();
}

Status WireResultSink::EncodeValueRow(std::span<const std::uint32_t> types,
                                      std::span<const parser::AstValue> values,
                                      std::string& out) {
    out.clear();
    std::vector<std::byte> bytes;
    bytes.reserve(values.size() * 12);
    for (std::size_t i = 0; i < values.size(); ++i) {
        const std::uint32_t type_val = i < types.size() ? types[i] : 0;
        const std::uint32_t type_mod = i < fields_.size() ? fields_[i].type_mod : 0;
        if (Status s = wire::EncodeValue(type_val, type_mod, values[i], bytes); !s.ok()) return s;
    }
    out.assign(reinterpret_cast<const char*>(bytes.data()), bytes.size());
    return Status::OK();
}

Status WireResultSink::Emit(std::string_view row) {
    // A row travels in one frame, and a client reads a longer one as a broken
    // stream. The batch's row count is the 2 bytes beside it.
    if (constexpr std::size_t kMost = wire::kMaxFrame - wire::kMinFrameLength - 2;
        row.size() > kMost) {
        return Status::ResourceExhausted(
            "a row of " + std::to_string(row.size()) + " bytes is longer than one frame carries (" +
            std::to_string(kMost) + "); select fewer of its columns");
    }
    // **A capped portal's result is bounded** (DJ-S4, `kMaxPortalHeldBytes`):
    // its whole result is held until the client asks for it, so a row past
    // the bound fails the statement - which erases the portal and frees
    // what it held - rather than grow the buffer without one. An uncapped
    // sink is not counted: it streams, or answers at completion as before.
    if (batch_row_cap_ != 0) {
        held_bytes_ += row.size();
        if (held_too_much()) {
            return Status::ResourceExhausted(
                "a portal executed with max_rows = " + std::to_string(batch_row_cap_) +
                " holds its statement's whole result until it is delivered, and this one "
                "passed " + std::to_string(kMaxPortalHeldBytes) +
                " bytes (kMaxPortalHeldBytes); narrow the statement with LIMIT or WHERE, or "
                "execute it with max_rows = 0, which streams");
        }
    }
    // **Sealed before the row that would cross the target, not after.** A
    // batch that grew past `kRowBatchTargetBytes` and then sealed would
    // exceed the target by one row's width every time, which for a wide row
    // is not a rounding error. One row wider than the whole target still
    // ships whole, because the alternative is a row nothing can send.
    if (open_rows_ > 0 &&
        (open_.size() + row.size() > wire::kRowBatchTargetBytes ||
         open_rows_ == std::numeric_limits<std::uint16_t>::max() ||
         (batch_row_cap_ != 0 && open_rows_ >= batch_row_cap_))) {
        Seal();
    }
    const auto* p = reinterpret_cast<const std::byte*>(row.data());
    open_.insert(open_.end(), p, p + row.size());
    ++open_rows_;
    ++rows_;
    return Status::OK();
}

void WireResultSink::Seal() {
    Batch batch;
    batch.rows = open_rows_;
    batch.payload.reserve(open_.size() + 2);
    batch.payload.push_back(static_cast<std::byte>(open_rows_ & 0xFF));
    batch.payload.push_back(static_cast<std::byte>((open_rows_ >> 8) & 0xFF));
    batch.payload.insert(batch.payload.end(), open_.begin(), open_.end());
    batches_.push_back(std::move(batch));
    open_.clear();
    open_rows_ = 0;
}

void WireResultSink::Finish() {
    if (open_rows_ > 0) Seal();
}

void WireResultSink::DropRows() noexcept {
    std::vector<Batch>().swap(batches_);
    std::vector<std::byte>().swap(open_);
}

void WireResultSink::Reset() {
    described_ = false;
    fields_.clear();
    batches_.clear();
    open_.clear();
    open_rows_ = 0;
    rows_ = 0;
    batch_row_cap_ = 0;
    held_bytes_ = 0;
    stream_ = nullptr;
    streamed_ = false;
}

std::vector<WireResultSink::Batch> WireResultSink::TakeSealed() {
    if (!batches_.empty()) {
        streamed_ = true;
        // **A row has left, so the statement cannot be run again** (CE-R4),
        // and from here no fetch of its body may be refused a page
        // (DE-Q10 (iii), `storage/miss_refusal.hpp`): a refusal it could not
        // answer by a re-run would have to be answered by a wrong reply.
        storage::DisarmMissRefusal();
    }
    return std::exchange(batches_, {});
}

void WireResultSink::Rewind() {
    // The shape and the quota stay: the re-run describes the same result
    // and was asked for under the same `C_EXECUTE`. Only the rows go.
    batches_.clear();
    open_.clear();
    open_rows_ = 0;
    rows_ = 0;
    held_bytes_ = 0;
}

void WireResultSink::AtSliceBoundary() {
    if (Streams() && !batches_.empty()) stream_->ship();
}

const std::function<bool()>* WireResultSink::ResumeWhen() const noexcept {
    return Streams() ? &stream_->resume_when : nullptr;
}

// ---- KwpSession ----------------------------------------------------------

KwpSession::KwpSession(Session& session, wire::HandshakeConfig handshake,
                       wal::DurabilityClass server_durability,
                       const sched::Clock* clock) noexcept
    : handshake_(std::move(handshake)),
      server_durability_(server_durability),
      clock_(clock),
      session_(session) {}

sched::MonoTimeNs KwpSession::Now() const noexcept {
    return clock_ != nullptr ? clock_->Now() : 0;
}

void KwpSession::Send(std::vector<std::byte>& out, ServerFrameType type, std::uint8_t flags,
                      std::span<const std::byte> payload) {
    wire::AppendFrame(out, static_cast<std::uint8_t>(type), flags,
                      [&](std::vector<std::byte>& frame) {
                          frame.insert(frame.end(), payload.begin(), payload.end());
                      });
}

void KwpSession::SendError(std::vector<std::byte>& out, const wire::WireError& error) {
    Send(out, ServerFrameType::kError, 0, wire::EncodeError(error));
}

void KwpSession::SendReady(std::vector<std::byte>& out) {
    wire::PayloadWriter w;
    w.U8(TxnStateOf(session_));
    // DJ-S2: the flag only to a client that offered the bit - it is a new
    // meaning on an existing frame - and only while it is true now.
    const bool tell =
        (capabilities_ & static_cast<std::uint64_t>(wire::Capability::kSessionDefaults)) != 0;
    Send(out, ServerFrameType::kReady, tell && AtDefaults() ? wire::kReadySessionDefaults : 0,
         w.Take());
}

bool KwpSession::AtDefaults() const noexcept {
    return session_.AtDefaults() && statements_.empty() && portals_.empty();
}

FrameAction KwpSession::Refuse(std::vector<std::byte>& out, const wire::WireError& error) {
    SendError(out, error);
    // §5's whole pipelining contract: after an error the server discards
    // frames until the next `C_SYNC`. Armed here so every refusal in this
    // file gets it without remembering to.
    skipping_to_sync_ = true;
    FrameAction action;
    action.close = error.severity == Severity::kFatal;
    return action;
}

FrameAction KwpSession::OnFrame(const wire::DecodedFrame& frame, std::vector<std::byte>& out) {
    const auto type = static_cast<ClientFrameType>(frame.type);

    // `C_TERMINATE` is answered in every phase and in every posture,
    // which is what makes it the one frame a client can always send -
    // **including with a cancel pending**, since refusing the frame that
    // closes the connection would be refusing the thing a cancelled client
    // most likely wants next.
    if (type == ClientFrameType::kTerminate) {
        FrameAction action;
        action.close = true;
        return action;
    }

    // **Cancellation is observed here** (§10) when no walk took it first: a
    // running `SELECT` observes it at its slice boundary (BA-S15), and a
    // cancel that arrived between statements is learnt at the next frame,
    // which is refused rather than run. Consumed, so one cancel cancels one
    // statement.
    if (phase_ == Phase::kReady && session_.TakeCancel()) {
        session_.Poison();
        FrameAction refused =
            Refuse(out, wire::ErrorFromStatus(Status::Cancelled("cancelled by request")));
        // **A refused `C_SYNC` is still the barrier** (§3 item 4: `S_READY`
        // after every `C_SYNC`; §5's skip-to-sync ends at it). The frame
        // the error would skip to is this one, so it is answered now and
        // nothing is skipped after it - else a client that pipelined
        // `EXECUTE, SYNC` waits for an `S_READY` only a second sync brings.
        if (type == ClientFrameType::kSync) {
            skipping_to_sync_ = false;
            SendReady(out);
        }
        return refused;
    }

    // **A cancel connection** (§10): `C_CANCEL` as the first frame, matched
    // against the instance's registry, answered with nothing and closed -
    // a hit and a miss look the same from outside.
    if (phase_ == Phase::kAwaitHello && type == ClientFrameType::kCancel && cancels_ != nullptr) {
        if (auto request = wire::DecodeCancelRequest(frame.payload); request.ok()) {
            (void)cancels_->Cancel(request.value().session_id, request.value().cancel_key);
        }
        FrameAction action;
        action.close = true;
        return action;
    }

    if (phase_ == Phase::kAwaitHello) {
        if (type != ClientFrameType::kHello) {
            return Refuse(out, wire::ProtocolError(
                                   ProtocolDetail::kUnexpectedFrame,
                                   "the first frame on a connection must be C_HELLO",
                                   Severity::kFatal));
        }
        return OnHello(frame.payload, out);
    }
    if (phase_ == Phase::kAwaitAuth) {
        if (type != ClientFrameType::kAuth) {
            return Refuse(out, wire::ProtocolError(
                                   ProtocolDetail::kUnexpectedFrame,
                                   "this connection owes an authentication exchange; send C_AUTH",
                                   Severity::kFatal));
        }
        return OnAuth(frame.payload, out);
    }

    // ---- §5's skip-to-sync ----------------------------------------------
    if (skipping_to_sync_) {
        if (type != ClientFrameType::kSync) return FrameAction{};  // discarded, silently
        skipping_to_sync_ = false;
        SendReady(out);
        return FrameAction{};
    }

    switch (type) {
        case ClientFrameType::kSync:
            SendReady(out);
            return FrameAction{};
        case ClientFrameType::kPing:
            Send(out, ServerFrameType::kPong, 0, {});
            return FrameAction{};
        case ClientFrameType::kParse: return OnParse(frame.payload, out);
        case ClientFrameType::kBind: return OnBind(frame.payload, out);
        case ClientFrameType::kDescribe: return OnDescribe(frame.payload, out);
        case ClientFrameType::kExecute: return OnExecute(frame.payload, out);
        case ClientFrameType::kContinue: return OnContinue(frame.payload, out);
        case ClientFrameType::kClose: return OnClose(frame.payload, out);
        case ClientFrameType::kTxnBegin:
        case ClientFrameType::kTxnCommit:
        case ClientFrameType::kTxnAbort: return OnTxn(type, frame.payload, out);
        case ClientFrameType::kHello:
            return Refuse(out, Protocol(ProtocolDetail::kUnexpectedFrame,
                                        "C_HELLO after the handshake"));
        default:
            // Not fatal: a client built against a later version sending a
            // frame this build has never heard of is what capability bits
            // exist to survive, and skip-to-sync is how it recovers.
            return Refuse(out, Protocol(ProtocolDetail::kUnknownFrameType,
                                        "unknown client frame type " +
                                            std::to_string(frame.type)));
    }
}

FrameAction KwpSession::OnHello(std::span<const std::byte> payload, std::vector<std::byte>& out) {
    auto hello = wire::DecodeClientHello(payload);
    if (!hello.ok()) {
        return Refuse(out, wire::ProtocolError(ProtocolDetail::kBadMagic,
                                               hello.status().message(), Severity::kFatal));
    }
    auto outcome = wire::Negotiate(hello.value(), handshake_, auth_gate_ != nullptr,
                                   session_id_, cancel_key_);
    if (!outcome.accepted) return Refuse(out, outcome.error);
    capabilities_ = outcome.hello.capabilities;
    version_ = outcome.hello.version;

    if (outcome.auth_owed) {
        // **No `S_HELLO` yet.** The session id and the cancel key are what
        // §10's out-of-band cancel is built on, and an unauthenticated
        // connection must not learn either.
        phase_ = Phase::kAwaitAuth;
        return FrameAction{};
    }
    // **The handshake ends here where no exchange is owed, and the session
    // takes its seat** (DJ-S1, `connection_limits.hpp`). No gate stamped a
    // role, so nothing is reserved for it.
    if (auto refused = TakeSeat(/*gated=*/false, session_.role()); refused.has_value()) {
        return Refuse(out, *refused);
    }
    phase_ = Phase::kReady;
    Send(out, ServerFrameType::kHello, 0, wire::EncodeServerHello(outcome.hello));
    SendReady(out);
    return FrameAction{};
}

FrameAction KwpSession::OnAuth(std::span<const std::byte> payload, std::vector<std::byte>& out) {
    wire::PayloadReader r(payload);
    auto body = r.Text();
    if (!body.has_value() || !body->has_value()) {
        return Refuse(out, wire::ProtocolError(ProtocolDetail::kMalformedPayload,
                                               "C_AUTH: truncated payload", Severity::kFatal));
    }
    // The gate's own line protocol, byte for byte (`auth.hpp`: KWP carries
    // the same SCRAM message bodies; only the line framing is
    // protocol-specific). One gate serves both surfaces.
    AuthGate::Result result = auth_gate_->OnLine(**body);
    wire::PayloadWriter w;
    w.Text(result.reply);
    Send(out, ServerFrameType::kAuth, 0, w.Take());

    if (result.close) {
        FrameAction action;
        action.close = true;
        return action;
    }
    if (!result.authenticated) return FrameAction{};

    // **The seat is taken once the role is known** (DJ-S1): a connection
    // still in its exchange holds none, so a peer with no credentials
    // cannot fill the cap, and the reserve is asked for by the one role it
    // is for. Refused, the session has its `S_AUTH` and this in place of
    // `S_HELLO`.
    if (auto refused = TakeSeat(/*gated=*/true, result.role); refused.has_value()) {
        return Refuse(out, *refused);
    }

    session_.set_grant(Grant{result.role, result.capabilities});
    session_.set_user(result.username);
    auth_gate_.reset();
    phase_ = Phase::kReady;

    wire::ServerHello hello;
    hello.version = version_;
    // §3: the intersection, as the unauthenticated path answers - not the
    // server's whole set, which would report a bit the client never offered.
    hello.capabilities = capabilities_;
    hello.session_id = session_id_;
    hello.cancel_key = cancel_key_;
    hello.server_info = handshake_.server_info;
    Send(out, ServerFrameType::kHello, 0, wire::EncodeServerHello(hello));
    SendReady(out);
    return FrameAction{};
}

FrameAction KwpSession::OnParse(std::span<const std::byte> payload, std::vector<std::byte>& out) {
    wire::PayloadReader r(payload);
    auto name = r.Str();
    auto sql = r.Text();
    if (!name.has_value() || !sql.has_value() || !sql->has_value()) {
        return Refuse(out, Protocol(ProtocolDetail::kMalformedPayload,
                                    "C_PARSE: truncated payload"));
    }
    if (statements_.size() >= kMaxSessionStatements &&
        statements_.find(*name) == statements_.end()) {
        wire::WireError e = wire::ErrorFromStatus(
            Status::ResourceExhausted("this session already holds " +
                                      std::to_string(kMaxSessionStatements) +
                                      " named statements; close one before parsing another"),
            static_cast<std::uint16_t>(ResourceDetail::kStatementLimit));
        return Refuse(out, e);
    }

    Statement stmt;
    stmt.sql = std::move(**sql);
    stmt.param_count = PlaceholderCount(stmt.sql, &stmt.ends_in_string);
    // **The Waystone tie-in** (§5): the fingerprint is computed at PARSE,
    // and `pattern_id` goes back informational. `FingerprintOf` answers
    // nullopt for every statement that has no shape worth remembering - DDL,
    // session statements, anything that will not lex - and 0 is what a
    // client sees then, which is the same "no pattern" a `sys.patterns`
    // row can never carry (its version pin reserves 0).
    const auto fp = parser::FingerprintOf(stmt.sql);
    if (fp.has_value()) stmt.pattern_id = fp->pattern_id;
    // A `?` in a `PLAN` clause is no parameter of the statement's shape, so a
    // count the fingerprint does not share is what asks for the second read.
    if (stmt.param_count > (fp.has_value() ? fp->param_count : 0)) {
        if (Status s = parser::CheckNoBoundCap(stmt.sql); !s.ok()) {
            return Refuse(out, wire::ErrorFromStatus(s));
        }
    }
    if (!name->empty()) {
        if (auto kept = parser::KeptParse::Of(stmt.sql); kept.has_value()) {
            stmt.kept = std::make_shared<const parser::KeptParse>(std::move(*kept));
        }
    }
    // The unnamed statement is overwritten by the next PARSE (§5); a named
    // one survives until `C_CLOSE` or disconnect. One assignment does both.
    const std::uint64_t pattern_id = stmt.pattern_id;
    statements_[*name] = std::move(stmt);

    wire::PayloadWriter w;
    w.U64(pattern_id);
    Send(out, ServerFrameType::kParseOk, 0, w.Take());
    return FrameAction{};
}

FrameAction KwpSession::OnBind(std::span<const std::byte> payload, std::vector<std::byte>& out) {
    wire::PayloadReader r(payload);
    auto portal_name = r.Str();
    auto stmt_name = r.Str();
    if (!portal_name.has_value() || !stmt_name.has_value()) {
        return Refuse(out, Protocol(ProtocolDetail::kMalformedPayload,
                                    "C_BIND: truncated payload"));
    }
    Statement* stmt = FindStatement(*stmt_name);
    if (stmt == nullptr) {
        return Refuse(out, Protocol(ProtocolDetail::kUnknownStatement,
                                    "C_BIND names statement '" + *stmt_name +
                                        "', which this session does not hold"));
    }
    auto params = wire::DecodeBindParams(r.Rest());
    if (!params.ok()) {
        return Refuse(out, Protocol(ProtocolDetail::kMalformedPayload,
                                    params.status().message()));
    }
    std::shared_ptr<const parser::BoundStatement> kept;
    if (stmt->kept != nullptr) {
        auto bound_kept = BindKept(stmt->kept, stmt->sql, stmt->ends_in_string, params.value());
        if (!bound_kept.ok()) return Refuse(out, wire::ErrorFromStatus(bound_kept.status()));
        kept = std::move(bound_kept.value());
    }
    std::string substituted;
    if (kept == nullptr) {
        auto bound = Substitute(stmt->sql, params.value());
        if (!bound.ok()) return Refuse(out, wire::ErrorFromStatus(bound.status()));
        substituted = std::move(bound.value());
    }

    if (portals_.size() >= kMaxSessionPortals && portals_.find(*portal_name) == portals_.end()) {
        wire::WireError e = wire::ErrorFromStatus(
            Status::ResourceExhausted("this session already holds " +
                                      std::to_string(kMaxSessionPortals) +
                                      " portals; close one before binding another"),
            static_cast<std::uint16_t>(ResourceDetail::kPortalLimit));
        return Refuse(out, e);
    }

    Portal portal;
    portal.statement = *stmt_name;
    portal.sql = std::move(substituted);
    portal.bound = std::move(kept);
    portal.idle_since = Now();
    portals_[*portal_name] = std::move(portal);
    std::erase_if(expired_portals_, [&](const ExpiredPortal& e) { return e.name == *portal_name; });

    Send(out, ServerFrameType::kBindOk, 0, {});
    return FrameAction{};
}

FrameAction KwpSession::OnDescribe(std::span<const std::byte> payload,
                                   std::vector<std::byte>& out) {
    wire::PayloadReader r(payload);
    auto kind = r.U8();
    auto name = r.Str();
    if (!kind.has_value() || !name.has_value()) {
        return Refuse(out, Protocol(ProtocolDetail::kMalformedPayload,
                                    "C_DESCRIBE: truncated payload"));
    }
    if (*kind != kKindStatement && *kind != kKindPortal) {
        return Refuse(out, Protocol(ProtocolDetail::kMalformedPayload,
                                    "C_DESCRIBE: kind must be 1 (statement) or 2 (portal)"));
    }
    if (*kind == kKindStatement) {
        // **Refused, with the reason** (§6, amended). A result's shape here
        // is resolved by compiling the statement against a catalog and a
        // snapshot - which is what execution does - so the shape of an
        // unexecuted statement is not knowable without running it, and
        // running it to answer a describe would make a describe a side
        // effect. A client that needs the shape executes and reads
        // `S_ROW_DESC`.
        return Refuse(out, wire::ErrorFromStatus(Status::Unsupported(
                               "C_DESCRIBE of a statement is not answerable: this engine "
                               "resolves a result's shape by compiling the statement, which "
                               "happens at execution - describe the portal after C_EXECUTE")));
    }
    Portal* portal = FindPortal(*name);
    if (portal == nullptr) {
        return RefuseMissingPortal("C_DESCRIBE", *name, out);
    }
    if (!portal->executed || !portal->sink.described()) {
        return Refuse(out, wire::ErrorFromStatus(Status::Unsupported(
                               "portal '" + *name +
                               "' has no row description: it has not been executed, or its "
                               "statement produced a completion rather than a result set")));
    }
    std::vector<std::byte> desc;
    wire::EncodeRowDescription(portal->sink.fields(), desc);
    Send(out, ServerFrameType::kRowDesc, 0, desc);
    return FrameAction{};
}

FrameAction KwpSession::OnExecute(std::span<const std::byte> payload,
                                  std::vector<std::byte>& out) {
    wire::PayloadReader r(payload);
    auto name = r.Str();
    auto max_rows = r.U32();
    if (!name.has_value() || !max_rows.has_value()) {
        return Refuse(out, Protocol(ProtocolDetail::kMalformedPayload,
                                    "C_EXECUTE: truncated payload"));
    }
    Portal* portal = FindPortal(*name);
    if (portal == nullptr) {
        return RefuseMissingPortal("C_EXECUTE", *name, out);
    }
    if (portal->executed) {
        // Re-executing a portal would re-run its statement, which for a
        // write is a second write. `C_CONTINUE` is how more rows are asked
        // for; a fresh run needs a fresh `C_BIND`.
        return Refuse(out, Protocol(ProtocolDetail::kUnexpectedFrame,
                                    "portal '" + *name +
                                        "' has already been executed; use C_CONTINUE for more "
                                        "rows, or C_BIND again to run it afresh"));
    }
    portal->executed = true;
    portal->idle_since = Now();
    // The quota goes to the sink *before* the statement runs, so the
    // batches are sealed on the boundary the client asked for rather than
    // metered afterwards on one the sink chose.
    portal->batch_row_cap = *max_rows;
    portal->sink.set_batch_row_cap(*max_rows);
    running_portal_ = *name;
    // Cleared here and not only where it is set: a transaction dispatch the
    // caller declined to run (no dispatcher, no reactor) leaves the flag
    // standing, and the next portal's completion would then take the
    // transaction arm and answer `S_TXN_OK` where the client is waiting for
    // rows. The flag belongs to the dispatch in flight, so every dispatch
    // states it.
    running_txn_ = false;

    // The kept parse rides on the engine session for this statement alone
    // (`Session::bound_statement`), and `OnStatementComplete` takes it off.
    session_.set_bound_statement(portal->bound);

    FrameAction action;
    action.dispatch = true;
    action.sql = portal->bound != nullptr ? portal->bound->text : portal->sql;
    action.sink = &portal->sink;
    return action;
}

void KwpSession::OnStatementComplete(const DispatchOutcome& outcome,
                                     std::vector<std::byte>& out) {
    session_.set_bound_statement(nullptr);
    // ---- Transaction control (§9) ---------------------------------------
    if (running_txn_) {
        running_txn_ = false;
        if (Status failed = OutcomeStatus(outcome); !failed.ok()) {
            (void)Refuse(out, wire::ErrorFromStatus(failed, outcome.resource_detail));
            return;
        }
        // **`S_TXN_OK` is sent only after the WAL ack point of the chosen
        // class** (§9), and it already has been: the dispatcher waits
        // inline for D1 and D2 before it returns, so by the time an
        // outcome reaches here the acknowledgement it represents is the
        // one the class promised.
        //
        // The RELAXED flag is set on the class the commit *used*, read
        // through the same precedence chain the commit read it through -
        // not on the byte `C_TXN_BEGIN` carried, which may have said
        // "session default".
        const bool relaxed = running_txn_begin_ ? TxnIsRelaxed() : running_relaxed_;
        Send(out, ServerFrameType::kTxnOk, relaxed ? kTxnOkRelaxed : 0, {});
        return;
    }

    Portal* portal = RunningPortal();
    if (portal == nullptr) {
        // The portal was closed while its statement ran - a client may
        // pipeline `C_CLOSE` behind `C_EXECUTE`. The statement still ran
        // and its writes stand; there is simply nobody to deliver rows to.
        running_portal_.reset();
        return;
    }
    portal->sink.set_stream(nullptr);
    portal->sink.Finish();

    // **The status the dispatcher carried**, falling back to recovering one
    // from the rendered line.
    //
    // The carried one is the whole taxonomy: `NotFound`, `Unsupported`,
    // `Corruption` and the rest reach the client as themselves. The
    // fallback is `StatusFromErrorReply`, which recovers exactly the four
    // spellings `ErrorReply` gives a token to and folds every other into
    // `InvalidArgument` - a floor for a reply that carried no status.
    if (Status failed = OutcomeStatus(outcome); !failed.ok()) {
        // **XG-R8: the portal goes with the statement that failed.**
        //
        // The client cannot close it: after this `Refuse` arms §5's skip,
        // a `C_CLOSE` pipelined behind the statement is discarded, and a
        // kept portal would leak toward `kMaxSessionPortals`. Erased here
        // rather than admitting `C_CLOSE` into the skip, so the client's
        // close is a no-op; `protocol.md` §7 states the lifecycle - a
        // portal ceases to exist when its statement fails.
        //
        // No `sink.Reset()`: the whole portal goes, and `portal` dangles
        // from here on - nothing below reads it.
        //
        // DJ-S4: a capped portal refused for what it held names its own
        // detail; the dispatcher never learns why the sink refused a row.
        const std::uint16_t detail =
            portal->sink.held_too_much()
                ? static_cast<std::uint16_t>(ResourceDetail::kPortalHeldBytes)
                : outcome.resource_detail;
        portals_.erase(*running_portal_);
        running_portal_.reset();
        // **The detail the dispatcher named, where it named one** (AO-S6c-c).
        // `protocol.md` §11's details live on the wire error and a `Status`
        // carries none, so the dispatcher hands the answer up beside the
        // status; `kNoDetail` everywhere else, which is what
        // `ErrorFromStatus` defaults to and what every refusal but the
        // borrow cap's still means.
        (void)Refuse(out, wire::ErrorFromStatus(failed, detail));
        return;
    }

    if (portal->sink.described()) {
        SendRowDescOnce(*portal, out);
        // A write's RETURNING rows complete under the write's own tag
        // (BU-Q17).
        portal->complete_tag = outcome.returning ? outcome.response : "SELECT";
        portal->rows_affected =
            outcome.returning ? outcome.rows_affected : portal->sink.row_count();
    } else {
        // No result set: the reply *is* the completion tag. A multi-line
        // diagnostic answer (`SHOW META`, `DESCRIBE`, `ANALYZE`) is carried
        // as a one-column TEXT result set instead - see `Deliver`.
        // The count the dispatcher already holds, not a number parsed back
        // out of the sentence it rendered - the three DML replies do not
        // share a spelling, so a parser here would answer 0 for the
        // commonest write in the engine (`DispatchOutcome::rows_affected`).
        portal->complete_tag = outcome.response;
        portal->rows_affected = outcome.rows_affected;
    }
    Deliver(*running_portal_, *portal, out);
    running_portal_.reset();
    // **`RESET SESSION` drops the protocol's half too** (DJ-S2): every
    // statement and portal, the portal that carried the reset included - its
    // completion has just been written, and a `C_CLOSE` pipelined behind it
    // closes an absent name, which is silent. After the delivery, so `portal`
    // is not read again.
    if (outcome.session_reset) {
        statements_.clear();
        portals_.clear();
        expired_portals_.clear();
    }
}

void KwpSession::ArmStream(WireResultSink::Stream* stream) {
    if (running_txn_) return;
    if (Portal* portal = RunningPortal(); portal != nullptr) {
        portal->sink.set_stream(stream);
    }
}

void KwpSession::SendRowDescOnce(Portal& portal, std::vector<std::byte>& out) {
    if (portal.desc_sent) return;
    wire::AppendFrame(out, static_cast<std::uint8_t>(ServerFrameType::kRowDesc), 0,
                      [&](std::vector<std::byte>& frame) {
                          wire::EncodeRowDescription(portal.sink.fields(), frame);
                      });
    portal.desc_sent = true;
}

void KwpSession::StreamRunning(std::vector<std::byte>& out) {
    Portal* portal = RunningPortal();
    if (portal == nullptr || !portal->sink.described()) return;
    // **`S_ROW_DESC` ahead of the first batch**, as at completion: the
    // head described the result before the walk began, so the shape is
    // final by the first slice boundary. `AtSliceBoundary` ships only a
    // sink holding a sealed batch.
    SendRowDescOnce(*portal, out);
    for (const WireResultSink::Batch& batch : portal->sink.TakeSealed()) {
        Send(out, ServerFrameType::kRowBatch, 0, batch.payload);
    }
    portal->idle_since = Now();
}

FrameAction KwpSession::OnContinue(std::span<const std::byte> payload,
                                   std::vector<std::byte>& out) {
    wire::PayloadReader r(payload);
    auto name = r.Str();
    auto max_rows = r.U32();
    if (!name.has_value() || !max_rows.has_value()) {
        return Refuse(out, Protocol(ProtocolDetail::kMalformedPayload,
                                    "C_CONTINUE: truncated payload"));
    }
    Portal* portal = FindPortal(*name);
    if (portal == nullptr) {
        return RefuseMissingPortal("C_CONTINUE", *name, out);
    }
    if (!portal->executed) {
        return Refuse(out, Protocol(ProtocolDetail::kUnexpectedFrame,
                                    "portal '" + *name +
                                        "' has not been executed; C_CONTINUE resumes a "
                                        "suspended portal"));
    }
    if (portal->complete_sent) {
        // A portal that has answered `S_COMPLETE` is spent: a further
        // `C_CONTINUE` is refused, never answered with its rows again.
        return Refuse(out, Protocol(ProtocolDetail::kUnexpectedFrame,
                                    "portal '" + *name +
                                        "' has already completed; bind again to run its "
                                        "statement afresh"));
    }
    // **`max_rows` is not re-read here.** The quota was applied when the
    // batches were sealed, so a `C_CONTINUE` naming a different one cannot
    // change a boundary that already exists - and honouring it would be a
    // second quota model. The field stays on the wire because §7 puts it
    // there; what it does is resume.
    (void)max_rows;
    Deliver(*name, *portal, out);
    return FrameAction{};
}

// A reply the engine has never typed - `ANALYZE`'s plan, `BACKUP STATUS` -
// as a one-column TEXT result set, one row per line. Every `SHOW` and
// `DESCRIBE` is a typed `sys` view since BO (`docs/spec/sys-views.md` SV5).
//
// §10 calls these "ordinary statements returning ordinary result sets", and
// one column of text is the ordinary result set such an answer can honestly
// be: the alternative is either a bespoke typed shape per diagnostic - a
// second model of every one of them - or a completion tag with newlines
// inside it, which is not a tag. The line separator is the newline
// protocol's own two-character `\n` escape, which is what the dispatcher
// wrote.
void KwpSession::DeliverTextLines(std::string_view reply, std::vector<std::byte>& out) {
    std::vector<wire::FieldDescription> fields(1);
    fields[0].name = "line";
    fields[0].type_oid = catalog::kTypeValVarchar;
    fields[0].type_len = -1;
    fields[0].flags = wire::kFieldFlagDiagnosticLine;
    std::vector<std::byte> desc;
    wire::EncodeRowDescription(fields, desc);
    Send(out, ServerFrameType::kRowDesc, 0, desc);

    wire::RowBatchWriter batch;
    catalog::Schema schema;
    catalog::SysColumnRow col{};
    col.type_val = catalog::kTypeValVarchar;
    schema.columns.push_back(col);
    std::uint64_t lines = 0;
    std::string_view rest = reply;
    while (true) {
        const std::size_t at = rest.find("\\n");
        parser::AstValue value;
        value.type = parser::ValueType::kStr;
        value.str_val = std::string(rest.substr(0, at));
        const std::array<parser::AstValue, 1> row{value};
        if (Status s = batch.AppendRow(schema, row); !s.ok()) {
            // Reported, never truncated. A short answer counted as complete
            // is a diagnostic that lies about what the server said.
            (void)Refuse(out, wire::ErrorFromStatus(s));
            return;
        }
        ++lines;
        if (at == std::string_view::npos) break;
        rest = rest.substr(at + 2);
    }
    if (batch.row_count() > 0) Send(out, ServerFrameType::kRowBatch, 0, batch.Finish());
    wire::PayloadWriter w;
    w.Text("SELECT");
    w.U64(lines);
    Send(out, ServerFrameType::kComplete, 0, w.Take());
}

void KwpSession::Complete(Portal& portal, std::vector<std::byte>& out) {
    wire::PayloadWriter w;
    w.Text(portal.complete_tag);
    w.U64(portal.rows_affected);
    Send(out, ServerFrameType::kComplete, 0, w.Take());
    portal.complete_sent = true;
    portal.sink.DropRows();
}

void KwpSession::Deliver(const std::string& name, Portal& portal, std::vector<std::byte>& out) {
    portal.idle_since = Now();

    // A completion with no result set: one `S_COMPLETE`, or - for a reply
    // that carries lines rather than a tag - a text result set. Delivered
    // whole either way: both are bounded by the reply the dispatcher
    // already built, and neither has batches to meter.
    if (!portal.sink.described()) {
        if (portal.complete_tag.find("\\n") != std::string::npos) {
            DeliverTextLines(portal.complete_tag, out);
            portal.complete_sent = true;
            return;
        }
        Complete(portal, out);
        return;
    }

    // **No quota arithmetic here.** The `max_rows` a `C_EXECUTE` asked for
    // was given to the sink before the statement ran, so the batches are
    // already sealed on the boundary the client named: one batch per
    // `C_EXECUTE`/`C_CONTINUE` is exactly the quota; metering at this end
    // could only stop on a boundary the sink had already chosen.
    auto& batches = portal.sink.batches();
    // A batch is freed as it is sent: nothing reads it again.
    const auto ship = [&] {
        const auto payload = std::exchange(batches[portal.next_batch].payload, {});
        Send(out, ServerFrameType::kRowBatch, 0, payload);
        ++portal.next_batch;
    };
    if (portal.next_batch < batches.size()) ship();
    // An uncapped portal seals at the size target alone, so its remaining
    // batches all go now; a capped one stops after the batch above.
    if (portal.batch_row_cap == 0) {
        while (portal.next_batch < batches.size()) ship();
    }

    if (portal.next_batch < batches.size()) {
        wire::PayloadWriter w;
        w.Str(name);
        Send(out, ServerFrameType::kPortalSuspended, 0, w.Take());
        return;
    }
    Complete(portal, out);
}

FrameAction KwpSession::OnClose(std::span<const std::byte> payload, std::vector<std::byte>& out) {
    wire::PayloadReader r(payload);
    auto kind = r.U8();
    auto name = r.Str();
    if (!kind.has_value() || !name.has_value()) {
        return Refuse(out, Protocol(ProtocolDetail::kMalformedPayload,
                                    "C_CLOSE: truncated payload"));
    }
    if (*kind == kKindPortal) {
        portals_.erase(*name);
        std::erase_if(expired_portals_, [&](const ExpiredPortal& e) { return e.name == *name; });
    } else if (*kind == kKindStatement) {
        statements_.erase(*name);
        // Its portals go with it: a portal is a binding *of* a statement,
        // and one left behind would name text nothing holds.
        for (auto it = portals_.begin(); it != portals_.end();) {
            it = it->second.statement == *name ? portals_.erase(it) : std::next(it);
        }
        std::erase_if(expired_portals_,
                      [&](const ExpiredPortal& e) { return e.statement == *name; });
    } else {
        return Refuse(out, Protocol(ProtocolDetail::kMalformedPayload,
                                    "C_CLOSE: kind must be 1 (statement) or 2 (portal)"));
    }
    // No reply frame: §4 has none for CLOSE, and `C_SYNC` is the barrier a
    // pipelining client waits on.
    return FrameAction{};
}

FrameAction KwpSession::OnTxn(ClientFrameType type, std::span<const std::byte> payload,
                              std::vector<std::byte>& out) {
    std::string sql;
    if (type == ClientFrameType::kTxnBegin) {
        wire::PayloadReader r(payload);
        auto durability = r.U8();
        if (!durability.has_value()) {
            return Refuse(out, Protocol(ProtocolDetail::kMalformedPayload,
                                        "C_TXN_BEGIN: truncated payload"));
        }
        // The access byte (FB-S4), optional: a client that sends one byte
        // is the session default, as before. Validated before anything is
        // dispatched, so a refused one opens nothing.
        const char* access = "";
        if (!r.Exhausted()) {
            const std::uint8_t mode = *r.U8();
            switch (static_cast<wire::AccessMode>(mode)) {
                case wire::AccessMode::kSessionDefault: break;
                case wire::AccessMode::kReadWrite: access = " READ WRITE"; break;
                case wire::AccessMode::kReadOnly: access = " READ ONLY"; break;
                default:
                    return Refuse(out, Protocol(ProtocolDetail::kMalformedPayload,
                                                "C_TXN_BEGIN: access " + std::to_string(mode) +
                                                    " is not 0 (session default), 1 (read "
                                                    "write) or 2 (read only)"));
            }
        }
        sql = "BEGIN";
        switch (static_cast<wire::DurabilityLevel>(*durability)) {
            case wire::DurabilityLevel::kSessionDefault: break;
            case wire::DurabilityLevel::kStrict: sql += " DURABILITY strict"; break;
            case wire::DurabilityLevel::kGroup: sql += " DURABILITY group"; break;
            case wire::DurabilityLevel::kRelaxed: sql += " DURABILITY relaxed"; break;
            default:
                return Refuse(out, Protocol(ProtocolDetail::kMalformedPayload,
                                            "C_TXN_BEGIN: durability " +
                                                std::to_string(*durability) +
                                                " is not 0 (session default), 1 (strict), "
                                                "2 (group) or 3 (relaxed)"));
        }
        sql += access;
    } else {
        sql = type == ClientFrameType::kTxnCommit ? "COMMIT" : "ROLLBACK";
    }

    // Transaction control has no portal and no rows: it dispatches through
    // the same path with no sink, and `OnStatementComplete`'s transaction arm is `Deliver`'s
    // completion arm specialised to `S_TXN_OK`.
    running_portal_.reset();
    running_txn_ = true;
    // **`flags.RELAXED` names the class of the transaction the frame is
    // about, and the two verbs read it at opposite moments.**
    //
    // A `COMMIT`/`ROLLBACK` *ends* the transaction, and `Session::Finish()`
    // clears the transaction rung with it - so read after the dispatch,
    // `EffectiveDurability` would answer about the *next* statement. Read
    // here, while the transaction it describes is still open.
    //
    // A `BEGIN` is the mirror: the rung it sets does not exist yet, so its
    // answer is taken after the dispatch instead (`OnStatementComplete`).
    // One rule - the class of *this* transaction - read where the
    // transaction exists.
    running_txn_begin_ = type == ClientFrameType::kTxnBegin;
    running_relaxed_ = TxnIsRelaxed();
    FrameAction action;
    action.dispatch = true;
    action.sql = std::move(sql);
    action.sink = nullptr;
    return action;
}

void KwpSession::ExpireIdlePortals() {
    if (clock_ == nullptr) return;
    const sched::MonoTimeNs now = clock_->Now();
    for (auto it = portals_.begin(); it != portals_.end();) {
        // A portal whose statement is in flight is not idle: the running
        // statement holds `&sink` (the session's result sink), and its
        // completion needs the portal to answer; erasing it would free the
        // sink under a parked statement and drop its reply.
        if (now - it->second.idle_since < kPortalIdleTimeoutNs || it->first == running_portal_) {
            ++it;
            continue;
        }
        if (expired_portals_.size() >= kMaxSessionPortals) expired_portals_.pop_front();
        expired_portals_.push_back({it->first, it->second.statement});
        it = portals_.erase(it);
    }
}

FrameAction KwpSession::RefuseMissingPortal(std::string_view frame, const std::string& name,
                                            std::vector<std::byte>& out) {
    if (std::any_of(expired_portals_.begin(), expired_portals_.end(),
                    [&](const ExpiredPortal& e) { return e.name == name; })) {
        return Refuse(out, wire::ErrorFromStatus(
                               Status::ResourceExhausted(
                                   std::string(frame) + " names portal '" + name +
                                   "', released after " +
                                   std::to_string(kPortalIdleTimeoutNs / 1'000'000'000) +
                                   " s idle; bind it again"),
                               static_cast<std::uint16_t>(ResourceDetail::kPortalIdleTimeout)));
    }
    return Refuse(out, Protocol(ProtocolDetail::kUnknownPortal,
                                std::string(frame) + " names portal '" + name +
                                    "', which this session does not hold"));
}


std::optional<wire::WireError> KwpSession::TakeSeat(bool gated, Role role) {
    const bool reserve = gated && role == Role::kAdmin;
    if (seat_.Take(limits_, reserve)) return std::nullopt;
    // DJ-R4: the key's name and value, and - where a reserve stands - which
    // side of it this session is on.
    std::string why = "this server holds max_connections = " +
                      std::to_string(limits_->max_connections.load(std::memory_order_relaxed)) +
                      " sessions";
    if (gated && limits_->reserved_admin_connections != 0) {
        const std::string seats = std::to_string(limits_->reserved_admin_connections);
        why += reserve ? " and the reserved_admin_connections = " + seats + " past them"
                       : ", and the reserved_admin_connections = " + seats +
                             " past them are for a session whose role is admin; this session is " +
                             std::string(RoleName(role));
    }
    return wire::FatalErrorFromStatus(
        Status::ResourceExhausted(why + "; this connection is not served"),
        static_cast<std::uint16_t>(ResourceDetail::kConnectionLimit));
}

KwpSession::Portal* KwpSession::FindPortal(const std::string& name) {
    auto it = portals_.find(name);
    return it == portals_.end() ? nullptr : &it->second;
}

KwpSession::Statement* KwpSession::FindStatement(const std::string& name) {
    auto it = statements_.find(name);
    return it == statements_.end() ? nullptr : &it->second;
}

}  // namespace kds::server
