#include "kds/exec/catalog_spills.hpp"

#include <algorithm>
#include <string>

#include "kds/catalog/well_known.hpp"
#include "kds/storage/heap/heap_chain.hpp"
#include "kds/storage/heap/heap_page.hpp"
#include "kds/storage/tagged_cell.hpp"
#include "kds/storage/varheap.hpp"
#include "kds/storage/visit.hpp"

namespace kds::exec {

Status ColumnSpills(const catalog::TableAccess& access, std::span<const std::byte> payload,
                    std::size_t col, std::vector<SpillRef>& out) {
    // **Only a tagged cell** (`IsTaggedCellType`), `SchemaCanSpill`'s own
    // rule. Column 0 is the Keystone word, a raw u64. Decoding any other
    // column as a cell reads a payload byte as a tag.
    if (col >= access.schema.columns.size()) return Status::OK();
    if (!catalog::IsTaggedCellType(access.schema.columns[col].type_val)) return Status::OK();
    // Invariant 13: a payload of another length is not interpreted, and a
    // row whose references are unknown collects nothing.
    if (payload.size() != access.layout.row_size) {
        return Status::Corruption("a " + std::to_string(payload.size()) +
                                  "-byte payload in a relation of " +
                                  std::to_string(access.layout.row_size) + "-byte rows");
    }
    // Exactly the column's width (`cell_ends`): `DecodeCell` sizes the cell
    // by its span, and the rest of the row is not this cell.
    const std::uint32_t offset = access.layout.offsets[col];
    auto cell = storage::DecodeCell(
        payload.subspan(offset, access.layout.cell_ends[col] - offset));
    // **A cell this build cannot read is not a licence to collect.** A
    // corrupt tag here means the row's references are unknown, and an
    // unknown reference must be treated as present - so the caller
    // fails rather than acting on a set that is missing one.
    if (!cell.ok()) return cell.status();
    if (cell.value().tag != storage::CellTag::kSpilled) return Status::OK();
    const varheap::VarHeapPtr ptr = varheap::DecodePtr(cell.value().varheap_ptr);
    out.push_back(SpillRef{ptr.page_id, ptr.slot, cell.value().len});
    return Status::OK();
}

Status RowSpills(const catalog::TableAccess& access, std::span<const std::byte> payload,
                 std::vector<SpillRef>& out) {
    for (std::size_t col = 0; col < access.layout.offsets.size(); ++col) {
        if (Status s = ColumnSpills(access, payload, col, out); !s.ok()) return s;
    }
    return Status::OK();
}

Status ReferencedSpills(const catalog::TableAccess& access, storage::PageStore& store,
                        std::set<VarHeapSlot>& out) {
    std::vector<SpillRef> row;
    return heap::ChainVisit(
        store, access.desc_page_id, storage::PageAccess::kRead,
        [&](PageId, heap::PageView& page, std::uint16_t slot) -> StatusOr<storage::VisitControl> {
            auto tuple = page.ReadTuple(slot);
            if (!tuple.ok()) {
                // A dead or unreadable slot points at nothing. NotFound is
                // the ordinary "retired slot" answer and is not an error.
                if (tuple.status().code() == StatusCode::kNotFound) {
                    return storage::VisitControl::kContinue;
                }
                return tuple.status();
            }
            row.clear();
            if (Status s = RowSpills(access, tuple.value().payload, row); !s.ok()) return s;
            for (const SpillRef& ref : row) {
                if (varheap::IsChained(ref.len)) {
                    return Status::Corruption("a system relation's row names a value of " +
                                              std::to_string(ref.len) +
                                              " bytes, longer than one var-heap page");
                }
                out.emplace(ref.page_id, ref.slot);
            }
            return storage::VisitControl::kContinue;
        });
}

}  // namespace kds::exec
