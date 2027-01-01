#include <string>
#include "kds/catalog/rows.hpp"

#include <cstring>

namespace kds::catalog {

namespace {

Status CheckSize(std::span<const std::byte> bytes, std::size_t expected) {
    if (bytes.size() != expected) {
        return Status::Corruption("catalog row size mismatch");
    }
    return Status::OK();
}

}  // namespace

// ---- sys.objects -----------------------------------------------------

std::array<std::byte, SysObjectRow::kOnDiskSize> SysObjectRow::Encode() const {
    std::array<std::byte, kOnDiskSize> buf{};
    std::byte* base = buf.data();
    std::memcpy(base + kOidOffset, &oid, sizeof(oid));
    std::memcpy(base + kNamespaceOidOffset, &namespace_oid, sizeof(namespace_oid));
    std::memcpy(base + kTypeOidOffset, &type_oid, sizeof(type_oid));
    std::memcpy(base + kPendingRootsOffset, &pending_roots, sizeof(pending_roots));
    std::memcpy(base + kNameOffset, name.data(), kCatalogNameMax);
    return buf;
}

StatusOr<SysObjectRow> SysObjectRow::Decode(std::span<const std::byte> bytes) {
    if (Status s = CheckSize(bytes, kOnDiskSize); !s.ok()) return s;

    SysObjectRow row{};
    const std::byte* base = bytes.data();
    std::memcpy(&row.oid, base + kOidOffset, sizeof(row.oid));
    std::memcpy(&row.namespace_oid, base + kNamespaceOidOffset, sizeof(row.namespace_oid));
    std::memcpy(&row.type_oid, base + kTypeOidOffset, sizeof(row.type_oid));
    std::memcpy(&row.pending_roots, base + kPendingRootsOffset, sizeof(row.pending_roots));
    std::memcpy(row.name.data(), base + kNameOffset, kCatalogNameMax);
    return row;
}

// ---- sys.tables --------------------------------------------------------

Status SysTableRow::CheckKeyForm() const {
    const bool has_cols = embedded_key_cols[0] != 0;
    // Positions are written first to last with 0 past the last: a position
    // after a 0 is no key this build wrote, nor is a bound on no position.
    bool gap = embedded_key_cols[0] == 0 && embedded_key_bits[0] != 0;
    for (std::size_t i = 1; i < embedded_key_cols.size(); ++i) {
        gap = gap || (embedded_key_cols[i] != 0 && embedded_key_cols[i - 1] == 0) ||
              (embedded_key_cols[i] == 0 && embedded_key_bits[i] != 0);
    }
    if (key_form <= kKeyFormEmbedded && has_cols == (key_form == kKeyFormEmbedded) && !gap) {
        return Status::OK();
    }
    return Status::Corruption("sys.tables row for oid " + std::to_string(oid) +
                              " carries key form " + std::to_string(key_form) +
                              (has_cols ? " with" : " without") +
                              " embedded key columns, which this build never writes");
}

std::array<std::byte, SysTableRow::kOnDiskSize> SysTableRow::Encode() const {
    std::array<std::byte, kOnDiskSize> buf{};
    std::byte* base = buf.data();
    std::memcpy(base + kOidOffset, &oid, sizeof(oid));
    std::memcpy(base + kNamespaceOidOffset, &namespace_oid, sizeof(namespace_oid));
    std::memcpy(base + kDescPageIdOffset, &desc_page_id, sizeof(desc_page_id));
    auto ct = static_cast<std::uint8_t>(clustered_type);
    std::memcpy(base + kClusteredTypeOffset, &ct, sizeof(ct));
    std::memcpy(base + kNextIdOffset, &next_id, sizeof(next_id));
    std::memcpy(base + kVarHeapPageIdOffset, &varheap_page_id, sizeof(varheap_page_id));
    std::memcpy(base + kEmbeddedKeyColsOffset, embedded_key_cols.data(),
                embedded_key_cols.size());
    std::memcpy(base + kEmbeddedKeyBitsOffset, embedded_key_bits.data(),
                embedded_key_bits.size());
    std::memcpy(base + kKeyFormOffset, &key_form, sizeof(key_form));
    std::memcpy(base + kAnchorPageIdOffset, &anchor_page_id, sizeof(anchor_page_id));
    std::memcpy(base + kSpareSlotsOffset, &spare_slots, sizeof(spare_slots));
    return buf;
}

StatusOr<SysTableRow> SysTableRow::Decode(std::span<const std::byte> bytes) {
    if (Status s = CheckSize(bytes, kOnDiskSize); !s.ok()) return s;

    SysTableRow row{};
    const std::byte* base = bytes.data();
    std::memcpy(&row.oid, base + kOidOffset, sizeof(row.oid));
    std::memcpy(&row.namespace_oid, base + kNamespaceOidOffset, sizeof(row.namespace_oid));
    std::memcpy(&row.desc_page_id, base + kDescPageIdOffset, sizeof(row.desc_page_id));
    std::uint8_t ct;
    std::memcpy(&ct, base + kClusteredTypeOffset, sizeof(ct));
    row.clustered_type = static_cast<ClusteredType>(ct);
    std::memcpy(&row.next_id, base + kNextIdOffset, sizeof(row.next_id));
    std::memcpy(&row.varheap_page_id, base + kVarHeapPageIdOffset, sizeof(row.varheap_page_id));
    std::memcpy(row.embedded_key_cols.data(), base + kEmbeddedKeyColsOffset,
                row.embedded_key_cols.size());
    std::memcpy(row.embedded_key_bits.data(), base + kEmbeddedKeyBitsOffset,
                row.embedded_key_bits.size());
    std::memcpy(&row.key_form, base + kKeyFormOffset, sizeof(row.key_form));
    // **Not checked here** (`CheckKeyForm`): the form is checked where a
    // relation is loaded for use, and this function is a copy.
    std::memcpy(&row.anchor_page_id, base + kAnchorPageIdOffset, sizeof(row.anchor_page_id));
    std::memcpy(&row.spare_slots, base + kSpareSlotsOffset, sizeof(row.spare_slots));
    return row;
}

// ---- sys.columns -----------------------------------------------------

std::array<std::byte, SysColumnRow::kOnDiskSize> SysColumnRow::Encode() const {
    std::array<std::byte, kOnDiskSize> buf{};
    std::byte* base = buf.data();
    std::memcpy(base + kOidOffset, &oid, sizeof(oid));
    std::memcpy(base + kRelIdOffset, &rel_id, sizeof(rel_id));
    std::memcpy(base + kPosOffset, &pos, sizeof(pos));
    std::memcpy(base + kNameOffset, name.data(), kCatalogNameMax);
    std::memcpy(base + kTypeValOffset, &type_val, sizeof(type_val));
    std::memcpy(base + kLenOffset, &len, sizeof(len));
    auto nn = static_cast<std::uint8_t>(notnull ? 1 : 0);
    std::memcpy(base + kNotNullOffset, &nn, sizeof(nn));
    std::memcpy(base + kCabinPolicyOffset, &cabin_policy, sizeof(cabin_policy));
    std::memcpy(base + kFlagsOffset, &flags, sizeof(flags));
    std::memcpy(base + kGenerationOffset, &generation, sizeof(generation));
    return buf;
}

StatusOr<SysColumnRow> SysColumnRow::Decode(std::span<const std::byte> bytes) {
    if (Status s = CheckSize(bytes, kOnDiskSize); !s.ok()) return s;

    SysColumnRow row{};
    const std::byte* base = bytes.data();
    std::memcpy(&row.oid, base + kOidOffset, sizeof(row.oid));
    std::memcpy(&row.rel_id, base + kRelIdOffset, sizeof(row.rel_id));
    std::memcpy(&row.pos, base + kPosOffset, sizeof(row.pos));
    std::memcpy(row.name.data(), base + kNameOffset, kCatalogNameMax);
    std::memcpy(&row.type_val, base + kTypeValOffset, sizeof(row.type_val));
    std::memcpy(&row.len, base + kLenOffset, sizeof(row.len));
    std::uint8_t nn;
    std::memcpy(&nn, base + kNotNullOffset, sizeof(nn));
    row.notnull = (nn != 0);
    std::memcpy(&row.cabin_policy, base + kCabinPolicyOffset, sizeof(row.cabin_policy));
    std::memcpy(&row.flags, base + kFlagsOffset, sizeof(row.flags));
    std::memcpy(&row.generation, base + kGenerationOffset, sizeof(row.generation));
    // Clean is a fact about a dropped column's cell; a live column's cell
    // holds its value.
    if (row.slot_clean() && !row.dropped()) {
        return Status::Corruption("sys.columns row oid " + std::to_string(row.oid) +
                                  " is flagged clean but not dropped");
    }
    // Pure, like its neighbours. `cabin_policy == kCabinPolicyUnset` is a
    // legitimate stored value ("nothing was said"), and turning it into the
    // effective policy is the reader's job through EffectiveCabinPolicy() -
    // a decode that substituted would erase the distinction the two values
    // exist to keep.
    return row;
}

// ---- sys.types --------------------------------------------------------

std::array<std::byte, SysTypeRow::kOnDiskSize> SysTypeRow::Encode() const {
    std::array<std::byte, kOnDiskSize> buf{};
    std::byte* base = buf.data();
    std::memcpy(base + kOidOffset, &oid, sizeof(oid));
    std::memcpy(base + kNameOffset, name.data(), kCatalogNameMax);
    std::memcpy(base + kTypeValOffset, &type_val, sizeof(type_val));
    std::memcpy(base + kLenOffset, &len, sizeof(len));
    return buf;
}

StatusOr<SysTypeRow> SysTypeRow::Decode(std::span<const std::byte> bytes) {
    if (Status s = CheckSize(bytes, kOnDiskSize); !s.ok()) return s;

    SysTypeRow row{};
    const std::byte* base = bytes.data();
    std::memcpy(&row.oid, base + kOidOffset, sizeof(row.oid));
    std::memcpy(row.name.data(), base + kNameOffset, kCatalogNameMax);
    std::memcpy(&row.type_val, base + kTypeValOffset, sizeof(row.type_val));
    std::memcpy(&row.len, base + kLenOffset, sizeof(row.len));
    return row;
}

// ---- sys.indexes -----------------------------------------------------

std::array<std::byte, SysIndexRow::kOnDiskSize> SysIndexRow::Encode() const {
    std::array<std::byte, kOnDiskSize> buf{};
    std::byte* base = buf.data();
    std::memcpy(base + kIndexOidOffset, &index_oid, sizeof(index_oid));
    std::memcpy(base + kTableOidOffset, &table_oid, sizeof(table_oid));
    std::memcpy(base + kRootPageIdOffset, &root_page_id, sizeof(root_page_id));
    std::memcpy(base + kKeyWidthOffset, &key_width, sizeof(key_width));
    std::memcpy(base + kEntryWidthOffset, &entry_width, sizeof(entry_width));
    std::memcpy(base + kNameOffset, name.data(), kCatalogNameMax);
    std::memcpy(base + kNkeysOffset, &nkeys, sizeof(nkeys));
    std::memcpy(base + kNcoveredOffset, &ncovered, sizeof(ncovered));
    std::memcpy(base + kFlagsOffset, &flags, sizeof(flags));
    std::memcpy(base + kReserved0Offset, &reserved0, sizeof(reserved0));
    // Element by element rather than one block copy of the array: the
    // on-disk stride is sizeof(uint16_t) by declaration, and a block copy
    // would silently adopt whatever stride the compiler chose for the
    // std::array (rules.md #2).
    for (std::size_t i = 0; i < kMaxIndexKeyColumns; ++i) {
        std::memcpy(base + kKeyColsOffset + i * sizeof(std::uint16_t), &key_cols[i],
                    sizeof(std::uint16_t));
    }
    for (std::size_t i = 0; i < kMaxIndexCoveredColumns; ++i) {
        std::memcpy(base + kCoveredColsOffset + i * sizeof(std::uint16_t), &covered_cols[i],
                    sizeof(std::uint16_t));
    }
    return buf;
}

StatusOr<SysIndexRow> SysIndexRow::Decode(std::span<const std::byte> bytes) {
    if (Status s = CheckSize(bytes, kOnDiskSize); !s.ok()) return s;

    SysIndexRow row{};
    const std::byte* base = bytes.data();
    std::memcpy(&row.index_oid, base + kIndexOidOffset, sizeof(row.index_oid));
    std::memcpy(&row.table_oid, base + kTableOidOffset, sizeof(row.table_oid));
    std::memcpy(&row.root_page_id, base + kRootPageIdOffset, sizeof(row.root_page_id));
    std::memcpy(&row.key_width, base + kKeyWidthOffset, sizeof(row.key_width));
    std::memcpy(&row.entry_width, base + kEntryWidthOffset, sizeof(row.entry_width));
    std::memcpy(row.name.data(), base + kNameOffset, kCatalogNameMax);
    std::memcpy(&row.nkeys, base + kNkeysOffset, sizeof(row.nkeys));
    std::memcpy(&row.ncovered, base + kNcoveredOffset, sizeof(row.ncovered));
    std::memcpy(&row.flags, base + kFlagsOffset, sizeof(row.flags));
    std::memcpy(&row.reserved0, base + kReserved0Offset, sizeof(row.reserved0));
    for (std::size_t i = 0; i < kMaxIndexKeyColumns; ++i) {
        std::memcpy(&row.key_cols[i], base + kKeyColsOffset + i * sizeof(std::uint16_t),
                    sizeof(std::uint16_t));
    }
    for (std::size_t i = 0; i < kMaxIndexCoveredColumns; ++i) {
        std::memcpy(&row.covered_cols[i], base + kCoveredColsOffset + i * sizeof(std::uint16_t),
                    sizeof(std::uint16_t));
    }

    // A count past its array would let every later reader index out of
    // bounds off one corrupt byte. Checked here, at the one door these rows
    // come through, rather than at each of them.
    if (row.nkeys == 0 || row.nkeys > kMaxIndexKeyColumns ||
        row.ncovered > kMaxIndexCoveredColumns) {
        return Status::Corruption("sys.indexes row claims " + std::to_string(row.nkeys) +
                                  " key and " + std::to_string(row.ncovered) +
                                  " covered columns, outside the declared limits");
    }
    // A bit nothing defines would be read as an index nobody declared: a
    // building index chosen by a reader, or worse.
    if ((row.flags & ~kIndexFlagsDefined) != 0) {
        return Status::Corruption("sys.indexes row carries flags " + std::to_string(row.flags) +
                                  ", which name a bit nothing defines");
    }
    // CI-Q6 (a): no unique index is built online, so no reader of a unique
    // index - the join cost model, the ON CONFLICT arbiter, the writers'
    // unique check - has to ask whether it is complete.
    if ((row.flags & kIndexFlagUnique) != 0 && (row.flags & kIndexFlagBuilding) != 0) {
        return Status::Corruption("sys.indexes row is both unique and building");
    }
    return row;
}

// ---- sys.patterns ----------------------------------------------------

std::array<std::byte, SysPatternRow::kOnDiskSize> SysPatternRow::Encode() const {
    std::array<std::byte, kOnDiskSize> buf{};
    std::byte* base = buf.data();
    std::memcpy(base + kOidOffset, &oid, sizeof(oid));
    std::memcpy(base + kFetchIdOffset, &fetch_id, sizeof(fetch_id));
    std::memcpy(base + kLastSeenOffset, &last_seen, sizeof(last_seen));
    std::memcpy(base + kBindingNamespaceOffset, &binding_namespace, sizeof(binding_namespace));
    std::memcpy(base + kBindingOidsOffset, binding_oids.data(), sizeof(binding_oids));
    std::memcpy(base + kBindingCountOffset, &binding_n, sizeof(binding_n));
    std::memcpy(base + kFingerprintVersionOffset, &fingerprint_version,
                sizeof(fingerprint_version));
    std::memcpy(base + kWaystoneRootOffset, &waystone_root, sizeof(waystone_root));
    std::memcpy(base + kUseCountOffset, &use_count, sizeof(use_count));
    std::memcpy(base + kStmtClassOffset, &stmt_class, sizeof(stmt_class));
    std::memcpy(base + kDirDepthOffset, &dir_depth, sizeof(dir_depth));
    std::memcpy(base + kFlagsOffset, &flags, sizeof(flags));
    std::memcpy(base + kOriginOffset, &origin, sizeof(origin));
    return buf;
}

StatusOr<SysPatternRow> SysPatternRow::Decode(std::span<const std::byte> bytes) {
    if (Status s = CheckSize(bytes, kOnDiskSize); !s.ok()) return s;

    SysPatternRow row{};
    const std::byte* base = bytes.data();
    std::memcpy(&row.oid, base + kOidOffset, sizeof(row.oid));
    std::memcpy(&row.fetch_id, base + kFetchIdOffset, sizeof(row.fetch_id));
    std::memcpy(&row.last_seen, base + kLastSeenOffset, sizeof(row.last_seen));
    std::memcpy(&row.binding_namespace, base + kBindingNamespaceOffset,
                sizeof(row.binding_namespace));
    std::memcpy(row.binding_oids.data(), base + kBindingOidsOffset, sizeof(row.binding_oids));
    std::memcpy(&row.binding_n, base + kBindingCountOffset, sizeof(row.binding_n));
    std::memcpy(&row.fingerprint_version, base + kFingerprintVersionOffset,
                sizeof(row.fingerprint_version));
    std::memcpy(&row.waystone_root, base + kWaystoneRootOffset, sizeof(row.waystone_root));
    std::memcpy(&row.use_count, base + kUseCountOffset, sizeof(row.use_count));
    std::memcpy(&row.stmt_class, base + kStmtClassOffset, sizeof(row.stmt_class));
    std::memcpy(&row.dir_depth, base + kDirDepthOffset, sizeof(row.dir_depth));
    std::memcpy(&row.flags, base + kFlagsOffset, sizeof(row.flags));
    std::memcpy(&row.origin, base + kOriginOffset, sizeof(row.origin));
    // Deliberately no validation of the decoded values - not of
    // fingerprint_version, not of the root/depth pair. This is a pure
    // decode, like every Decode() above it: the size check is the only
    // corruption signal it owns, and whether a version is current or a
    // root/depth pair is coherent are questions for the layer that acts on
    // them (P04), which is also the only layer that can do anything about
    // the answer.
    return row;
}

std::array<std::byte, SysStatisticsRow::kOnDiskSize> SysStatisticsRow::Encode() const {
    std::array<std::byte, kOnDiskSize> buf{};
    std::byte* base = buf.data();
    std::memcpy(base + kRelOidOffset, &rel_oid, sizeof(rel_oid));
    std::memcpy(base + kCountOffset, &count, sizeof(count));
    std::memcpy(base + kBandOffset, &band, sizeof(band));
    std::memcpy(base + kKindOffset, &kind, sizeof(kind));
    std::memcpy(base + kStateOffset, &state, sizeof(state));
    std::memcpy(base + kOriginOffset, &origin, sizeof(origin));
    std::memcpy(base + kFlagsOffset, &flags, sizeof(flags));
    std::memcpy(base + kVersionOffset, &version, sizeof(version));
    std::memcpy(base + kRowsOffset, &rows, sizeof(rows));
    std::memcpy(base + kLeavesOffset, &leaves, sizeof(leaves));
    std::memcpy(base + kMadeUsOffset, &made_us, sizeof(made_us));
    std::memcpy(base + kPieceOffset, piece.data(), piece.size());
    return buf;
}

StatusOr<SysStatisticsRow> SysStatisticsRow::Decode(std::span<const std::byte> bytes) {
    if (Status s = CheckSize(bytes, kOnDiskSize); !s.ok()) return s;

    SysStatisticsRow row{};
    const std::byte* base = bytes.data();
    std::memcpy(&row.rel_oid, base + kRelOidOffset, sizeof(row.rel_oid));
    std::memcpy(&row.count, base + kCountOffset, sizeof(row.count));
    std::memcpy(&row.band, base + kBandOffset, sizeof(row.band));
    std::memcpy(&row.kind, base + kKindOffset, sizeof(row.kind));
    std::memcpy(&row.state, base + kStateOffset, sizeof(row.state));
    std::memcpy(&row.origin, base + kOriginOffset, sizeof(row.origin));
    std::memcpy(&row.flags, base + kFlagsOffset, sizeof(row.flags));
    std::memcpy(&row.version, base + kVersionOffset, sizeof(row.version));
    std::memcpy(&row.rows, base + kRowsOffset, sizeof(row.rows));
    std::memcpy(&row.leaves, base + kLeavesOffset, sizeof(row.leaves));
    std::memcpy(&row.made_us, base + kMadeUsOffset, sizeof(row.made_us));
    std::memcpy(row.piece.data(), base + kPieceOffset, row.piece.size());
    return row;
}

std::array<std::byte, SysCabinRow::kOnDiskSize> SysCabinRow::Encode() const {
    std::array<std::byte, kOnDiskSize> buf{};
    std::byte* base = buf.data();
    std::memcpy(base + kCabinIdOffset, &cabin_id, sizeof(cabin_id));
    std::memcpy(base + kRelOidOffset, &rel_oid, sizeof(rel_oid));
    std::memcpy(base + kObservedCtOffset, &observed_ct, sizeof(observed_ct));
    std::memcpy(base + kExprIdOffset, &expr_id, sizeof(expr_id));
    std::memcpy(base + kColumnNoOffset, &column_no, sizeof(column_no));
    std::memcpy(base + kOriginOffset, &origin, sizeof(origin));
    std::memcpy(base + kStatusOffset, &status, sizeof(status));
    std::memcpy(base + kShapeOffset, &shape, sizeof(shape));
    return buf;
}

StatusOr<SysCabinRow> SysCabinRow::Decode(std::span<const std::byte> bytes) {
    if (Status s = CheckSize(bytes, kOnDiskSize); !s.ok()) return s;

    SysCabinRow row{};
    const std::byte* base = bytes.data();
    std::memcpy(&row.cabin_id, base + kCabinIdOffset, sizeof(row.cabin_id));
    std::memcpy(&row.rel_oid, base + kRelOidOffset, sizeof(row.rel_oid));
    std::memcpy(&row.observed_ct, base + kObservedCtOffset, sizeof(row.observed_ct));
    std::memcpy(&row.expr_id, base + kExprIdOffset, sizeof(row.expr_id));
    std::memcpy(&row.column_no, base + kColumnNoOffset, sizeof(row.column_no));
    std::memcpy(&row.origin, base + kOriginOffset, sizeof(row.origin));
    std::memcpy(&row.status, base + kStatusOffset, sizeof(row.status));
    std::memcpy(&row.shape, base + kShapeOffset, sizeof(row.shape));
    // Pure, like its neighbours: whether `origin` and `status` name real
    // values is the acting layer's question, and `column_no == 0` - a row
    // claiming a Cabin on the tuple key - is CreateCabin()'s to refuse, not this
    // function's to reinterpret.
    return row;
}

std::array<std::byte, SysFkeyRow::kOnDiskSize> SysFkeyRow::Encode() const {
    std::array<std::byte, kOnDiskSize> buf{};
    std::byte* base = buf.data();
    std::memcpy(base + kFkIdOffset, &fk_id, sizeof(fk_id));
    std::memcpy(base + kChildRelOidOffset, &child_rel_oid, sizeof(child_rel_oid));
    std::memcpy(base + kParentRelOidOffset, &parent_rel_oid, sizeof(parent_rel_oid));
    std::memcpy(base + kChildColumnNoOffset, &child_column_no, sizeof(child_column_no));
    std::memcpy(base + kFlagsOffset, &flags, sizeof(flags));
    return buf;
}

StatusOr<SysFkeyRow> SysFkeyRow::Decode(std::span<const std::byte> bytes) {
    if (Status s = CheckSize(bytes, kOnDiskSize); !s.ok()) return s;

    SysFkeyRow row{};
    const std::byte* base = bytes.data();
    std::memcpy(&row.fk_id, base + kFkIdOffset, sizeof(row.fk_id));
    std::memcpy(&row.child_rel_oid, base + kChildRelOidOffset, sizeof(row.child_rel_oid));
    std::memcpy(&row.parent_rel_oid, base + kParentRelOidOffset, sizeof(row.parent_rel_oid));
    std::memcpy(&row.child_column_no, base + kChildColumnNoOffset, sizeof(row.child_column_no));
    std::memcpy(&row.flags, base + kFlagsOffset, sizeof(row.flags));
    // Pure, like its neighbours: a `child_column_no == 0` - a foreign key
    // claiming the child's own tuple key - is CreateForeignKey()'s to refuse, and
    // whether the two oids name live relations is a question this function
    // has no catalog to ask.
    return row;
}

std::string ColumnTypeText(const SysColumnRow& col, std::string_view base_name) {
    if (col.type_val == kTypeValDecimal || col.type_val == kTypeValDecimalWide) {
        return std::string(base_name) + "(" + std::to_string(DecimalPrecisionOf(col.len)) + "," +
               std::to_string(DecimalScaleOf(col.len)) + ")";
    }
    // The place is always written: which one a bare `vector(N)` takes may move
    // between builds, and the column's does not.
    if (col.type_val == kTypeValVector) {
        return std::string(base_name) + "(" + std::to_string(VectorDimensionsOf(col.len)) + ")" +
               (VectorIsOutOfRow(col.len) ? " OUT OF ROW" : " IN ROW");
    }
    // `char`, and a varchar or a bytea that declared a width, are the other
    // types whose width is part of the name. Their `len` of 0 renders bare:
    // it means the instance's kds.inline_cell_width (row_layout.cpp), and
    // printing that number here would report as a *column* property
    // something the column does not have.
    if (col.type_val == kTypeValChar || (IsTaggedCellType(col.type_val) && col.len != 0)) {
        return std::string(base_name) + "(" + std::to_string(col.len) + ")";
    }
    // Every other type's width comes from its type_val, so `len` says
    // nothing a reader wants and the bare name is the whole truth.
    return std::string(base_name);
}

std::array<std::byte, SysViewRow::kOnDiskSize> SysViewRow::Encode() const {
    std::array<std::byte, kOnDiskSize> buf{};
    std::byte* base = buf.data();
    std::memcpy(base + kRowIdOffset, &row_id, sizeof(row_id));
    std::memcpy(base + kViewOidOffset, &view_oid, sizeof(view_oid));
    std::memcpy(base + kRefOidOffset, &ref_oid, sizeof(ref_oid));
    std::memcpy(base + kSeqOffset, &seq, sizeof(seq));
    std::memcpy(base + kRefColumnOffset, &ref_column, sizeof(ref_column));
    std::memcpy(base + kLenOffset, &len, sizeof(len));
    std::memcpy(base + kKindOffset, &kind, sizeof(kind));
    std::memcpy(base + kFlagsOffset, &flags, sizeof(flags));
    std::memcpy(base + kBytesOffset, bytes.data(), bytes.size());
    return buf;
}

StatusOr<SysViewRow> SysViewRow::Decode(std::span<const std::byte> in) {
    if (Status s = CheckSize(in, kOnDiskSize); !s.ok()) return s;
    SysViewRow row{};
    const std::byte* base = in.data();
    std::memcpy(&row.row_id, base + kRowIdOffset, sizeof(row.row_id));
    std::memcpy(&row.view_oid, base + kViewOidOffset, sizeof(row.view_oid));
    std::memcpy(&row.ref_oid, base + kRefOidOffset, sizeof(row.ref_oid));
    std::memcpy(&row.seq, base + kSeqOffset, sizeof(row.seq));
    std::memcpy(&row.ref_column, base + kRefColumnOffset, sizeof(row.ref_column));
    std::memcpy(&row.len, base + kLenOffset, sizeof(row.len));
    std::memcpy(&row.kind, base + kKindOffset, sizeof(row.kind));
    std::memcpy(&row.flags, base + kFlagsOffset, sizeof(row.flags));
    std::memcpy(row.bytes.data(), base + kBytesOffset, row.bytes.size());
    // A length past the chunk is a row no writer produces: refused here, so
    // `text()` never reads past the array.
    if (row.len > kViewChunkBytes) {
        return Status::Corruption("sys.views row " + std::to_string(row.row_id) + " claims " +
                                  std::to_string(row.len) + " bytes of a " +
                                  std::to_string(kViewChunkBytes) + "-byte chunk");
    }
    return row;
}

}  // namespace kds::catalog
