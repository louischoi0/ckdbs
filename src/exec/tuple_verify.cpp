#include "kds/exec/tuple_verify.hpp"

#include "kds/storage/keystone.hpp"

#include "kds/exec/row_codec.hpp"
#include "kds/storage/page_header.hpp"

namespace kds::exec {

VerifiedTuple VerifyTupleAt(storage::PageStore& store, PageId page_id, std::uint16_t slot,
                            std::uint64_t expected_tuple_key, std::uint32_t recorded_epoch,
                            std::uint64_t expected_owner) {
    VerifiedTuple out;

    auto bytes = store.GetForRead(page_id);
    if (!bytes.ok()) {
        out.outcome = VerifyOutcome::kPageGone;
        return out;
    }

    // BF-R10, before anything on the page is trusted: a row page of the
    // relation the location was recorded for.
    const std::uint8_t type = storage::RawPageType(bytes.value().bytes());
    if ((type != static_cast<std::uint8_t>(PageType::kHeap) &&
         type != static_cast<std::uint8_t>(PageType::kBtreeLeaf) &&
         type != static_cast<std::uint8_t>(PageType::kHeapData)) ||
        storage::GetOwnerOid(bytes.value().bytes()) != expected_owner) {
        out.outcome = VerifyOutcome::kNotThisRelation;
        return out;
    }

    heap::PageView page(bytes.value().bytes());

    // Rule 2, before the slot is read: a bumped epoch means tuples on this
    // page have moved, so nothing recorded against it may be trusted -
    // including the slot directory the read below would consult. Compared
    // at the entry formats' stored width (u32); see the header comment for
    // why the truncation is harmless.
    if (static_cast<std::uint32_t>(page.PageEpoch()) != recorded_epoch) {
        out.outcome = VerifyOutcome::kEpochMismatch;
        return out;
    }

    auto tuple = page.ReadTuple(slot);
    if (!tuple.ok()) {
        out.outcome = VerifyOutcome::kSlotGone;
        return out;
    }

    // The tuple *actually there* must be the one the entry named. A decode
    // failure counts as a mismatch rather than as corruption: the caller is
    // about to read this row through the authoritative path anyway, and if
    // the bytes really are damaged that path reports it - with the relation
    // and the schema in hand, which this function does not have.
    auto found_tuple_key = KeystoneIdOfPayload(tuple.value().payload);
    if (!found_tuple_key.ok() || found_tuple_key.value() != expected_tuple_key) {
        out.outcome = VerifyOutcome::kTupleKeyMismatch;
        return out;
    }

    // On a heap the slot carrying a key is not thereby the key's row: a
    // tombstone keeps its key after its Keystone entry is purged, and the
    // key named again is placed in another slot (the header's own section).
    if (type == static_cast<std::uint8_t>(PageType::kHeapData) && tuple.value().deleted) {
        out.outcome = VerifyOutcome::kHeapTombstone;
        return out;
    }

    out.outcome = VerifyOutcome::kOk;
    out.ref = std::move(bytes.value());
    out.page = heap::PageView(out.ref.bytes());
    return out;
}

std::uint32_t CurrentPageEpoch(storage::PageStore& store, PageId page_id) {
    auto bytes = store.GetForRead(page_id);
    if (!bytes.ok()) return 0;
    return CurrentPageEpoch(heap::PageView(bytes.value().bytes()));
}

std::uint32_t CurrentPageEpoch(const heap::PageView& page) {
    return static_cast<std::uint32_t>(page.PageEpoch());
}

}  // namespace kds::exec
