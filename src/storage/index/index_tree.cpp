#include "kds/storage/index/index_tree.hpp"

#include <cstring>
#include <string>

#include "kds/base/contention.hpp"
#include "kds/stats/leaf_stats.hpp"
#include "kds/storage/page_header.hpp"

namespace kds::index {

namespace {

bool IsLeafPage(std::span<const std::byte, kPageSize> page) {
    return storage::RawPageType(page) == static_cast<std::uint8_t>(PageType::kIndexLeaf);
}

// A page's type as the tree understands it. Anything else means the caller
// is not holding the tree it thinks it is - a clustered-tree root reached
// through here, or a corrupted child pointer - and is reported rather than
// parsed.
Status RequireType(std::span<const std::byte, kPageSize> page, PageId page_id, PageType want) {
    const std::uint8_t raw = storage::RawPageType(page);
    if (raw == static_cast<std::uint8_t>(want)) return Status::OK();
    return Status::Corruption("index page " + std::to_string(page_id) + " has page_type " +
                              std::to_string(raw) + ", expected " +
                              std::to_string(static_cast<std::uint8_t>(want)));
}

// The root-to-leaf path an insert descended, so a split can walk back up.
// path[0] is the root; path[depth] is the leaf.
struct Descent {
    std::array<PageId, storage::kMaxBtreeDepth> path{};
    std::uint16_t depth = 0;
    // The leaf, held: the pin rides in the struct (btree.cpp's Descent
    // says why; the same Shape C lived here). Peak pins (MG03): 1, and 2
    // for the span of `LeafStillCoversKey`, which takes the right sibling
    // shared and drops it before the descent returns.
    storage::PageRef leaf;
};

// **Does this leaf still hold `sort_key`?** (AT-S15: AT-S5c's question,
// one structure over.)
//
// A leaf covers `[its lower bound, right sibling's first sort key)`. A
// divide moves the **upper** half of a leaf to a new page spliced in on its
// right, so the upper end is the one that moves and the only one asked.
// The lower end does not move: it is the separator that routes here, which
// nothing rewrites, and a leaf never gives away its lowest entries.
//
// **Unlike the clustered tree there is no `min_key` to ask**, so the upper
// end is read off the right sibling's first entry. That is the separator
// its divide copied up, and it stays the sibling's first entry **because
// no leaf's first entry is ever removed** (index_tree.hpp; the purge
// refuses position 0, DD-Q3 (a)): an insert routed to the sibling sorts at
// or above it, and the sibling's own divide keeps its lower half. Were a
// first entry removed, it could rise above the separator, and this test
// would send a key the sibling does not cover back to the left leaf. **And it assumes every linked sibling has its
// separator in a parent**, which a divide gives because its separator is
// above every one the parent holds below it (index_page.hpp: no two entries
// share a sort key).
//
// **A key below the leaf's own last entry needs no sibling**: every entry
// here sorts below the sibling's first one. What pays the page read is a key
// at or above a mid-chain leaf's last entry.
//
// The caller holds this leaf; the sibling is taken shared and released
// here. The order is leaf-then-right-neighbour, which is a walk's order,
// and nothing in this file holds a page and asks for the one to its left
// or below it: the divide's walk up is bottom-up (a leaf, then its
// parents), and a descent releases a parent before it reads the child.
StatusOr<bool> LeafStillCoversKey(storage::PageStore& store, const IndexLeafView& leaf,
                                  const IndexLayout& layout,
                                  std::span<const std::byte> sort_key) {
    const PageId right = leaf.right_sibling();
    if (right == kInvalidPageId) return true;  // the rightmost leaf holds every key above it
    if (const std::uint16_t n = leaf.entry_count(); n != 0) {
        auto last = leaf.Entry(static_cast<std::uint16_t>(n - 1));
        if (!last.ok()) return last.status();
        if (std::memcmp(sort_key.data(), last.value().data(), sort_key.size()) < 0) return true;
    }
    auto bytes = store.GetForRead(right);
    if (!bytes.ok()) return bytes.status();
    if (Status s = RequireType(bytes.value().bytes(), right, PageType::kIndexLeaf); !s.ok()) {
        return s;
    }
    IndexLeafView sibling(bytes.value().bytes());
    if (Status s = sibling.CheckAgainst(layout, right); !s.ok()) return s;
    auto low = sibling.Entry(0);
    if (!low.ok()) {
        // A divide leaves both halves non-empty and no leaf's first entry is
        // removed, so a right sibling with none is not a state the tree makes.
        return Status::Corruption("index leaf " + std::to_string(right) +
                                  " is a right sibling holding no entries");
    }
    return std::memcmp(sort_key.data(), low.value().data(), sort_key.size()) < 0;
}

// Follows child pointers for `sort_key` from `root`, recording the path and
// validating every page's stored widths against `layout` on the way - the
// checked half of index_page.hpp's redundancy, applied at the one place
// every page of the tree passes through.
//
// Internal nodes are never modified by a descent, so they are fetched
// read-only; `leaf_for_write` says whether the *leaf* is about to be
// mutated, which is what keeps a read-only statement from scheduling a
// write-back of everything it read (page_store.hpp).
//
// ---- The window, and what closes it (AT-S15) ----------------------------
//
// btree.cpp's `DescendTo` states it for the clustered tree, and every word
// of it holds here: a write descent releases each parent before it reads
// the child (no latch coupling), takes its leaf exclusive at once below a
// level-1 node (DK's D1), and only at a root leaf drops a shared hold
// before it asks for the exclusive one (a page latch is never upgraded).
// Since AT-S5 a write runs where its session is, so another core's divide
// can land in either gap - and on a secondary index, whose keys are not a
// sequence, a divide is the ordinary insert, not the rare one.
//
// **What is checked is coverage itself** (`LeafStillCoversKey`), once the
// leaf is held exclusive - not the leaf across this descent's own fetches,
// which misses the parent-to-leaf gap. Every divide must write this leaf,
// so the answer cannot go stale under the `Descent` that holds it.
//
// **Progress** is btree.cpp's argument, and it holds here for the same
// reason: `IndexInsert` keeps the descent's exclusive hold on the old leaf
// across its whole walk up, so a re-descent that meets the leaf waits until
// the parent carries the separator that routes it past. **A stale root**
// (`Catalog::AdoptRoot`'s note) routes a key outside its subtree to that
// subtree's rightmost leaf, whose right sibling now bounds it; the descent
// moves right from there (D2) and places the entry where the current root
// routes it too, within `kMaxLeafHops`. What still fails every attempt
// alike, and exhausts the bound into a retryable refusal instead of an
// entry placed where no descent from the current root looks, is a stale
// root that is itself a leaf (no write moves right from the named root,
// DK-Q10), or a key more than `kMaxLeafHops` leaves past it.
// DK's D2, one move right, as btree.cpp's `HopRight` states it: the right
// link read under the leaf's hold, the leaf released, the right page fetched
// in the same mode. The caller asks the new leaf's coverage.
StatusOr<PageId> HopRight(storage::PageStore& store, storage::PageRef& leaf,
                          const IndexLayout& layout, storage::PageAccess access) {
    const PageId right = IndexLeafView(leaf.bytes()).right_sibling();
    leaf.Release();
    Contention::Add(Tally::kDescentHops);
    auto next = IndexFetchLeaf(store, right, layout, access);
    if (!next.ok()) return next.status();
    leaf = std::move(next.value());
    return right;
}

StatusOr<Descent> DescendTo(storage::PageStore& store, PageId root, const IndexLayout& layout,
                            std::span<const std::byte> sort_key, bool leaf_for_write) {
    for (int attempt = 0; attempt <= storage::kMaxDescentRestarts; ++attempt) {
        Descent d;
        PageId current = root;
        // DK's D1, as btree.cpp's `DescendTo` states it: at a level-1 node
        // the child is a leaf, so a write descent fetches it exclusive at
        // once; only a root leaf is read shared and fetched again.
        bool child_is_leaf = false;
        // Every path out of this loop returns, except the one `break` below
        // - the leaf gave the key away and the descent starts over.
        for (;;) {
            if (d.depth >= storage::kMaxBtreeDepth) {
                return Status::Corruption("index descent from page " + std::to_string(root) +
                                          " exceeded " + std::to_string(storage::kMaxBtreeDepth) +
                                          " levels; the child pointers are cyclic or corrupt");
            }
            d.path[d.depth] = current;

            const bool exclusive_now = leaf_for_write && child_is_leaf;
            auto bytes = exclusive_now ? store.Get(current) : store.GetForRead(current);
            if (!bytes.ok()) return bytes.status();

            if (IsLeafPage(bytes.value().bytes())) {
                if (Status s =
                        IndexLeafView(bytes.value().bytes()).CheckAgainst(layout, current);
                    !s.ok()) {
                    return s;
                }
                if (!leaf_for_write) {
                    d.leaf = std::move(bytes.value());
                    return d;
                }
                storage::PageRef leaf = std::move(bytes.value());
                if (!exclusive_now) {
                    // A root leaf: re-fetch for write. The frame is already
                    // resident, so this is a hash lookup that flips the dirty
                    // flag. The read handle is dropped **first**: it holds
                    // the page's latch shared, and a page latch is never
                    // upgraded (AM-S1, page_latch.hpp). Nothing turns a leaf
                    // into an internal node, so the check above still holds.
                    leaf.Release();
                    auto writable = store.Get(current);
                    if (!writable.ok()) return writable.status();
                    leaf = std::move(writable.value());
                }
                // A divide took the key's place to the right: move right
                // (DK's D2, as btree.cpp's `DescendTo` states it), up to
                // `kMaxLeafHops`, before starting over - never from the
                // named root (DK-Q10, `[quiet-wrong]`). The failed check
                // proved the key at or above the right leaf's first entry,
                // which no removal touches (DD keeps it, DK-R5), so the new
                // leaf's lower bound needs no asking.
                const int hops = d.depth > 0 ? storage::kMaxLeafHops : 0;
                bool covered = false;
                for (int hop = 0;; ++hop) {
                    const IndexLeafView relatched(leaf.bytes());
                    auto covers = LeafStillCoversKey(store, relatched, layout, sort_key);
                    if (!covers.ok()) return covers.status();
                    covered = covers.value();
                    if (covered || hop == hops) break;
                    auto right = HopRight(store, leaf, layout, storage::PageAccess::kWrite);
                    if (!right.ok()) return right.status();
                    d.path[d.depth] = right.value();
                }
                if (!covered) break;  // the hops are spent: start over from the root
                d.leaf = std::move(leaf);
                return d;
            }

            if (exclusive_now) {
                return Status::Corruption("index page " + std::to_string(current) +
                                          " is not a leaf, yet its parent's level is 1");
            }

            if (Status s =
                    RequireType(bytes.value().bytes(), current, PageType::kIndexInternal);
                !s.ok()) {
                return s;
            }
            IndexInternalView node(bytes.value().bytes());
            if (Status s = node.CheckAgainst(layout, current); !s.ok()) return s;

            child_is_leaf = node.level() == 1;
            current = node.ChildFor(sort_key);
            if (current == kInvalidPageId) {
                return Status::Corruption("index node " + std::to_string(d.path[d.depth]) +
                                          " routed to an invalid child");
            }
            ++d.depth;
        }
    }
    // Retryable, for btree.cpp's reason: nothing about the statement is
    // wrong, and the client's retry crosses a task boundary, where the
    // root is re-read from the anchor.
    Contention::Add(Tally::kRefusalIndexDescend);
    return Status::TxnConflict(
        "index descent from page " + std::to_string(root) + " gave up after " +
        std::to_string(storage::kMaxDescentRestarts + 1) +
        " attempts: each leaf it reached had already given the key away. Either the index is "
        "being divided faster than a descent can cross it, or this core is descending from a "
        "root that has since grown a level");
}

// ---- The parents a divide writes, found before it writes (AT-S16) --------
//
// btree.cpp's `SecureParents` states the window, the ruling (Q1:
// re-validate the recorded parent, re-descend on a miss), why every parent
// is found and held before anything is written, the root's grown-over mark,
// why the holds cannot deadlock, and why a restart makes progress - and
// every word of it holds here, where a divide is the ordinary insert rather
// than the below-mark one. The one difference is the question: routing is
// asked of the entry's sort key, which is exact for the same reason - the
// node below is held, and every change to the range routed to it is a
// divide of it.
struct Parents {
    storage::PinAllowance allowance;  // before `held`, so the holds drop first
    // held[i] is the parent of the node one level below it - held[0] the
    // leaf's - taken exclusive and checked to route the key to that node.
    std::array<storage::PageRef, storage::kMaxBtreeDepth> held;
    std::uint16_t count = 0;
    // Full all the way up: the divide grows a level over the root.
    bool grows = false;

    // The pages the divide creates, as btree.cpp's `Parents` counts them.
    std::size_t PagesToCreate() const noexcept {
        return grows ? std::size_t{count} + 2 : std::size_t{count};
    }
};

// The node one level above `path[below]` that routes `sort_key` to it,
// held exclusive: the recorded one first, then descents from the named
// root, `path[0]`, which rewrite the path above `below`.
StatusOr<storage::PageRef> FetchParent(storage::PageStore& store, const IndexLayout& layout,
                                       std::array<PageId, storage::kMaxBtreeDepth>& path,
                                       std::uint16_t below, std::span<const std::byte> sort_key) {
    const PageId child = path[below];
    const std::uint16_t at = static_cast<std::uint16_t>(below - 1);
    auto internal = [&](const storage::PageRef& ref, PageId page_id) -> Status {
        if (Status s = RequireType(ref.bytes(), page_id, PageType::kIndexInternal); !s.ok()) {
            return s;
        }
        return IndexInternalView(ref.bytes()).CheckAgainst(layout, page_id);
    };
    for (int attempt = 0; attempt <= storage::kMaxDescentRestarts; ++attempt) {
        if (attempt > 0) {
            if (at == 0) break;  // the recorded parent *is* the named root
            PageId current = path[0];
            for (std::uint16_t i = 0; i < at; ++i) {
                auto bytes = store.GetForRead(current);
                if (!bytes.ok()) return bytes.status();
                if (Status s = internal(bytes.value(), current); !s.ok()) return s;
                current = IndexInternalView(bytes.value().bytes()).ChildFor(sort_key);
                path[i + 1] = current;
            }
        }
        auto parent = store.Get(path[at]);
        if (!parent.ok()) return parent.status();
        if (Status s = internal(parent.value(), path[at]); !s.ok()) return s;
        if (IndexInternalView(parent.value().bytes()).ChildFor(sort_key) == child) {
            return std::move(parent.value());
        }
    }
    Contention::Add(Tally::kRefusalIndexParent);
    return Status::TxnConflict(
        "index insert could not find the parent of page " + std::to_string(child) +
        ": the path its descent recorded from root " + std::to_string(path[0]) +
        " is stale - no node at that level routes the key to the page any more. Either that root "
        "has since been grown past, or the index above the page is being divided faster than a "
        "descent can cross it. Nothing was written");
}

StatusOr<Parents> SecureParents(storage::PageStore& store, const Descent& descent,
                                const IndexLayout& layout, std::span<const std::byte> sort_key) {
    Parents out;
    std::array<PageId, storage::kMaxBtreeDepth> path = descent.path;
    for (std::uint16_t below = descent.depth; below > 0; --below) {
        if (out.count > 0) out.allowance.Grow(store);
        auto parent = FetchParent(store, layout, path, below, sort_key);
        if (!parent.ok()) return parent.status();
        const bool full = IndexInternalView(parent.value().bytes()).IsFull(layout);
        out.held[out.count++] = std::move(parent.value());
        if (!full) return out;
    }
    // Full all the way up: the divide grows a level over the named root,
    // which is held - the leaf, or the last parent taken.
    const bool grown_over = out.count == 0
                                ? IndexLeafView(descent.leaf.bytes()).grown_over()
                                : IndexInternalView(out.held[out.count - 1].bytes()).grown_over();
    if (grown_over) {
        Contention::Add(Tally::kRefusalIndexSecure);
        return Status::TxnConflict(
            "index insert would grow a level over page " + std::to_string(descent.path[0]) +
            ", which is no longer the root: another core grew one over it after this core read "
            "it. Nothing was written");
    }
    // The new root would stand at level `depth + 1`, and a node at level
    // `kMaxBtreeDepth` is one `CheckAgainst` and every descent refuse: grown,
    // the whole index would read as corrupt. An index reaches it, where the
    // clustered tree cannot, because its nodes hold as few separators as its
    // entry is wide allows - two at the widest.
    if (descent.depth + 1 >= storage::kMaxBtreeDepth) {
        return Status::OutOfSpace(
            "the index is at its greatest height, " + std::to_string(storage::kMaxBtreeDepth) +
            " levels, and this entry needs one more: its " +
            std::to_string(layout.leaf_entry_width()) + "-byte entries leave " +
            std::to_string(MaxInternalEntries(layout)) +
            " separators a node. Nothing was written to the index; an index with a narrower key "
            "or COVERING clause holds more rows");
    }
    out.grows = true;
    return out;
}

StatusOr<PageId> LeftmostLeaf(storage::PageStore& store, PageId root, const IndexLayout& layout) {
    PageId current = root;
    for (std::uint16_t level = 0;; ++level) {
        if (level >= storage::kMaxBtreeDepth) {
            return Status::Corruption("index from page " + std::to_string(root) + " exceeded " +
                                      std::to_string(storage::kMaxBtreeDepth) + " levels");
        }
        auto bytes = store.GetForRead(current);
        if (!bytes.ok()) return bytes.status();
        if (IsLeafPage(bytes.value().bytes())) {
            if (Status s = IndexLeafView(bytes.value().bytes()).CheckAgainst(layout, current);
                !s.ok()) {
                return s;
            }
            return current;
        }
        if (Status s = RequireType(bytes.value().bytes(), current, PageType::kIndexInternal); !s.ok()) {
            return s;
        }
        IndexInternalView node(bytes.value().bytes());
        if (Status s = node.CheckAgainst(layout, current); !s.ok()) return s;
        current = node.leftmost_child();
    }
}

// The byte-identical entry already in this leaf, if there is one.
//
// Complete for the index: the entry is its own sort key, so the leaf the
// descent lands on - checked to cover it - is the one place it can be.
StatusOr<bool> FindExactDuplicate(IndexLeafView& leaf, std::span<const std::byte> entry,
                                   std::uint16_t* at) {
    const std::uint16_t i = leaf.LowerBound(entry);
    if (i == leaf.entry_count()) return false;
    auto stored = leaf.Entry(i);
    if (!stored.ok()) return stored.status();
    if (std::memcmp(stored.value().data(), entry.data(), entry.size()) != 0) return false;
    *at = i;
    return true;
}

}  // namespace

Status FormatRoot(std::span<std::byte, kPageSize> page, const IndexLayout& layout,
                  std::uint64_t owner_oid) {
    auto leaf = IndexLeafView::CreateEmpty(page, layout, owner_oid);
    if (!leaf.ok()) return leaf.status();
    return Status::OK();
}

StatusOr<IndexInsertResult> IndexInsert(storage::PageStore& store, PageId root,
                                        const IndexLayout& layout,
                                        std::span<const std::byte> key, std::uint64_t tuple_key,
                                        std::span<const std::byte> covered,
                                        std::uint64_t owner_oid, PageId anchor_page,
                                        std::uint64_t rowid) {
    if (Status s = CheckIndexLayout(layout); !s.ok()) return s;
    if (key.size() != layout.key_width || covered.size() != layout.covered_width) {
        return Status::InvalidArgument(
            "index entry expects a " + std::to_string(layout.key_width) + "-byte key and " +
            std::to_string(layout.covered_width) + " covered bytes, was given " +
            std::to_string(key.size()) + " and " + std::to_string(covered.size()));
    }

    // The whole entry on the stack: bounded by kMaxIndexEntryWidth, which
    // CheckIndexLayout has already established.
    // It is also its own sort key (index_page.hpp). Uninitialized: the key,
    // the rowid and the covered bytes below write every byte of `entry`.
    std::array<std::byte, kMaxIndexEntryWidth> entry_buf;
    const std::size_t sort_key_len = layout.sort_key_width();
    std::span<std::byte> entry(entry_buf.data(), sort_key_len);
    if (Status s = EncodeIndexSortKey(layout, key, tuple_key, entry); !s.ok()) return s;
    if (layout.rowid_width != 0) {
        if (Status s = PutIndexRowid(layout, entry, rowid); !s.ok()) return s;
    }
    if (!covered.empty()) {
        std::memcpy(entry.data() + layout.covered_offset(), covered.data(), covered.size());
    }

    auto descent = DescendTo(store, root, layout, entry, /*leaf_for_write=*/true);
    if (!descent.ok()) return descent.status();
    const PageId leaf_id = descent.value().path[descent.value().depth];
    IndexLeafView leaf(descent.value().leaf.bytes());

    IndexInsertResult out;

    std::uint16_t dup_at = 0;
    auto duplicate = FindExactDuplicate(leaf, entry, &dup_at);
    if (!duplicate.ok()) return duplicate.status();
    if (duplicate.value()) {
        out.page_id = leaf_id;
        out.slot = dup_at;
        out.already_present = true;
        return out;  // nothing written, nothing to log: no hold handed out
    }

    if (auto slot = leaf.InsertEntry(entry); slot.ok()) {
        out.page_id = leaf_id;
        out.slot = slot.value();
        // Nothing recorded: the entry alone describes what changed, which is
        // what lets the caller log one small INDEX_INSERT instead of an 8 KB
        // page image. `changes()` is for pages no record type describes.
        out.held.push_back(std::move(descent.value().leaf));
        return out;  // the common case: one page touched
    } else if (slot.status().code() != StatusCode::kOutOfSpace) {
        return slot.status();
    }

    // ---- The leaf is full: divide it ------------------------------------
    //
    // Unlike the clustered tree, which refuses this case, dividing is the
    // ordinary path here - see the header for why that decides nothing about
    // heap pages.
    //
    // The parents the divide will write are found and held first (AT-S16):
    // a refusal there leaves the tree as it was, the entry not inserted.
    auto parents = SecureParents(store, descent.value(), layout, entry);
    if (!parents.ok()) return parents.status();
    // And every page it creates is claimed before it writes one
    // (btree.cpp's `PlaceUnderHold` says why): a refusal here leaves the
    // tree as it was.
    auto claims = store.ClaimNew(parents.value().PagesToCreate());
    if (!claims.ok()) return claims.status();
    // And a growth's anchor pinned (`UnlatchedPin`).
    if (parents.value().grows) {
        auto pinned = store.PinUnlatched(anchor_page);
        if (!pinned.ok()) return pinned.status();
        out.anchor = std::move(pinned.value());
    }
    // What the caller logs under (AT-S21): the leaf and every parent the
    // divide writes, handed out still held once it is done.
    auto hand_out = [&] {
        out.allowance = std::move(parents.value().allowance);
        out.held.push_back(std::move(descent.value().leaf));
        for (std::uint16_t i = 0; i < parents.value().count; ++i) {
            out.held.push_back(std::move(parents.value().held[i]));
        }
    };

    auto created = claims.value().CreateNew();
    if (!created.ok()) return created.status();
    auto& [new_leaf_id, new_leaf_bytes_ref] = created.value();
    const std::span<std::byte, kPageSize> new_leaf_bytes = new_leaf_bytes_ref.bytes();

    auto new_leaf = IndexLeafView::CreateEmpty(new_leaf_bytes, layout, owner_oid);
    if (!new_leaf.ok()) return new_leaf.status();

    // Divided through the descent's own hold: a held frame is never a victim
    // and its bytes do not move, so CreateNew() above cannot have left the
    // view stale.
    IndexLeafView& left = leaf;

    if (Status s = left.SplitInto(new_leaf.value()); !s.ok()) return s;
    stats::LeafStats::CountDivision(owner_oid);  // DF-S4

    // The separator is the **first entry of the right sibling**, copied up:
    // its sort key stays in the leaf, unlike an internal node's median,
    // which leaves. index_page.hpp's SplitInto documents the difference.
    // It is above every entry left behind and below the parent's next
    // separator, so the parent holds no equal one (index_page.hpp).
    auto first_right = new_leaf.value().Entry(0);
    if (!first_right.ok()) return first_right.status();
    std::array<std::byte, kMaxIndexEntryWidth> sep_buf{};
    std::span<std::byte> sep(sep_buf.data(), sort_key_len);
    std::memcpy(sep.data(), first_right.value().data(), sort_key_len);

    // Into whichever half the new entry belongs.
    const bool goes_right = std::memcmp(entry.data(), sep.data(), sort_key_len) >= 0;
    IndexLeafView& target = goes_right ? new_leaf.value() : left;
    auto slot = target.InsertEntry(entry);
    if (!slot.ok()) return slot.status();
    out.page_id = goes_right ? new_leaf_id : leaf_id;
    out.slot = slot.value();

    // Sibling link last, after the entries are in: the link is what makes
    // the new leaf reachable to a walk, so publishing it earlier would
    // expose a half-built page.
    new_leaf.value().set_right_sibling(left.right_sibling());
    left.set_right_sibling(new_leaf_id);

    out.Record(new_leaf_id);
    out.Record(leaf_id);
    // The new leaf is written; the descent's hold on the old one is what
    // keeps a descent from outrunning the promotion, so this pin goes now.
    new_leaf_bytes_ref.Release();

    // ---- Propagate the separator up the secured parents ------------------
    //
    // Each is already held (`SecureParents`), and every one but the last is
    // full by construction. A held frame is never a victim and its bytes do
    // not move, so a parent's view stays valid across the CreateNew() below.
    //
    // Peak pins (MG03): the leaf, the `k` held parents and the one node a
    // level creates - `2 + k`, and `3 + k` for a growth, whose anchor is
    // pinned. **Unbounded by a constant**, unlike the clustered tree's: an
    // index node holds as few separators as its entry is wide allows (eight
    // at a 1,000-byte entry, covered bytes included), so `k` is bounded only
    // by the depth. `DevicePageStore::kPinCeiling` is the ordinary case's,
    // `k = 1`, and `SecureParents` grants a pin of `PinAllowance` for each
    // parent past it, handed out with the holds.
    PageId child = new_leaf_id;
    std::uint16_t old_root_level = 0;  // the root is a leaf unless proven otherwise

    for (std::uint16_t i = 0; i < parents.value().count; ++i) {
        const PageId parent_id = parents.value().held[i].page_id();
        IndexInternalView parent(parents.value().held[i].bytes());
        const std::uint16_t level = parent.level();
        old_root_level = level;

        if (!parent.IsFull(layout)) {
            if (Status s = parent.InsertEntry(layout, sep, child); !s.ok()) return s;
            out.Record(parent_id);
            hand_out();
            return out;  // absorbed; the tree did not grow
        }

        // A full internal node divides too, and its median separator is
        // *pushed* up rather than copied - see IndexInternalView::SplitInto.
        auto created_node = claims.value().CreateNew();
        if (!created_node.ok()) return created_node.status();
        auto& [new_node_id, new_node_bytes_ref] = created_node.value();
        const std::span<std::byte, kPageSize> new_node_bytes = new_node_bytes_ref.bytes();

        auto new_node = IndexInternalView::CreateEmpty(new_node_bytes, layout, level,
                                                        /*leftmost_child=*/kInvalidPageId,
                                                        owner_oid);
        if (!new_node.ok()) return new_node.status();

        std::array<std::byte, kMaxIndexEntryWidth> up_buf{};
        std::span<std::byte> pushed(up_buf.data(), sort_key_len);
        if (Status s = parent.SplitInto(new_node.value(), pushed); !s.ok()) return s;

        // The pending (sep -> child) belongs to whichever half now covers it.
        IndexInternalView& into =
            std::memcmp(sep.data(), pushed.data(), sort_key_len) < 0 ? parent : new_node.value();
        if (Status s = into.InsertEntry(layout, sep, child); !s.ok()) return s;

        out.Record(new_node_id);
        out.Record(parent_id);

        std::memcpy(sep.data(), pushed.data(), sort_key_len);
        child = new_node_id;
    }

    // The split reached past the root: grow a level. The old root becomes the
    // new root's leftmost child, so no key changes page.
    const PageId old_root = descent.value().path[0];
    auto created_root = claims.value().CreateNew();
    if (!created_root.ok()) return created_root.status();
    auto& [new_root_id, new_root_bytes_ref] = created_root.value();
    const std::span<std::byte, kPageSize> new_root_bytes = new_root_bytes_ref.bytes();

    auto new_root = IndexInternalView::CreateEmpty(
        new_root_bytes, layout, static_cast<std::uint16_t>(old_root_level + 1), old_root,
        owner_oid);
    if (!new_root.ok()) return new_root.status();
    if (Status s = new_root.value().InsertEntry(layout, sep, child); !s.ok()) return s;

    // And the old root is marked, last, under the hold `SecureParents` took
    // (btree.cpp's `PromoteSeparator` says why last). A root here always
    // divided first, so its image is already recorded.
    if (parents.value().count == 0) {
        IndexLeafView(descent.value().leaf.bytes()).MarkGrownOver();
    } else {
        IndexInternalView(parents.value().held[parents.value().count - 1].bytes())
            .MarkGrownOver();
    }
    out.Record(new_root_id);
    out.new_root = new_root_id;
    hand_out();
    return out;
}

// **No coverage check here, and the reason is directional** (AT-S15, by
// btree.cpp's `BtreeSeekLeaf` argument). A seek names where a probe's walk
// starts, and the walk goes *forward* along `right_sibling` until its high
// bound. A divide only ever moves entries to the right, so a seek outrun
// by one - the parent read before another core's divide, the leaf after -
// lands to the **left** of where the key went, and the walk reaches that
// page next. A stale root lands further left, and the walk covers the
// distance. Landing early costs pages; landing late would cost rows, and
// nothing moves an entry left. Unlike `BtreeLookup` there is no miss to
// prove: no caller treats one leaf's silence as the index's.
StatusOr<PageId> IndexSeekLeaf(storage::PageStore& store, PageId root, const IndexLayout& layout,
                               std::span<const std::byte> sort_key) {
    auto leaf = IndexSeekLeafHeld(store, root, layout, sort_key);
    if (!leaf.ok()) return leaf.status();
    return leaf.value().page_id();
}

StatusOr<storage::PageRef> IndexSeekLeafHeld(storage::PageStore& store, PageId root,
                                             const IndexLayout& layout,
                                             std::span<const std::byte> sort_key) {
    if (sort_key.size() != layout.sort_key_width()) {
        return Status::InvalidArgument("index seek expects a " +
                                       std::to_string(layout.sort_key_width()) +
                                       "-byte sort key, was given " +
                                       std::to_string(sort_key.size()) +
                                       "; a partial key is zero-padded, never shortened");
    }
    auto descent = DescendTo(store, root, layout, sort_key, /*leaf_for_write=*/false);
    if (!descent.ok()) return descent.status();
    return std::move(descent.value().leaf);
}

StatusOr<storage::PageRef> IndexFetchLeaf(storage::PageStore& store, PageId leaf_id,
                                          const IndexLayout& layout, storage::PageAccess access) {
    auto bytes = store.Fetch(leaf_id, access);
    if (!bytes.ok()) return bytes.status();
    if (Status s = RequireType(bytes.value().bytes(), leaf_id, PageType::kIndexLeaf); !s.ok()) {
        return s;
    }
    if (Status s = IndexLeafView(bytes.value().bytes()).CheckAgainst(layout, leaf_id);
        !s.ok()) {
        return s;
    }
    return bytes;
}

StatusOr<storage::PageRef> IndexFetchLeafAtOrBelow(storage::PageStore& store, PageId root,
                                                   const IndexLayout& layout,
                                                   std::span<const std::byte> sort_key) {
    if (sort_key.size() != layout.sort_key_width()) {
        return Status::InvalidArgument("index seek expects a whole sort key");
    }
    // The descent's own leaf, held: no second fetch of it.
    auto descent = DescendTo(store, root, layout, sort_key, /*leaf_for_write=*/false);
    if (!descent.ok()) return descent.status();
    storage::PageRef leaf = std::move(descent.value().leaf);
    storage::PageChainGuard guard("index leaf chain");
    for (;;) {
        if (Status s = guard.Visit(leaf.page_id()); !s.ok()) return s;
        const IndexLeafView view(leaf.bytes());
        // Asked under the leaf's hold: a divide of it has to write it. "At
        // or below a key" and `LeafStillCoversKey`'s "strictly below the
        // sibling's first entry" are one question of one sibling.
        auto covers = LeafStillCoversKey(store, view, layout, sort_key);
        if (!covers.ok()) return covers.status();
        if (covers.value()) return leaf;
        // The right neighbour is taken before this leaf is let go: a
        // forward walk's order.
        auto next = IndexFetchLeaf(store, view.right_sibling(), layout, storage::PageAccess::kRead);
        if (!next.ok()) return next.status();
        leaf = std::move(next.value());
    }
}

StatusOr<std::uint64_t> IndexRemoveEntries(
    storage::PageStore& store, PageId root, const IndexLayout& layout,
    std::span<const std::vector<std::byte>> entries,
    const std::function<Status(storage::PageRef&)>& log_leaf) {
    // Every width asked before anything is removed: a refusal below a removal
    // would leave a leaf changed and unlogged (DD-R6).
    for (const std::vector<std::byte>& entry : entries) {
        if (entry.size() != layout.leaf_entry_width()) {
            return Status::InvalidArgument("an index removal names a whole entry");
        }
    }
    std::uint64_t removed = 0;
    std::size_t i = 0;
    while (i < entries.size()) {
        // The write descent's own leaf, held exclusive and asked whether it
        // still covers the entry: a divide since the caller copied it moved
        // it right, never left, and this is the leaf it is in if anywhere.
        auto descent = DescendTo(store, root, layout, entries[i], /*leaf_for_write=*/true);
        if (!descent.ok()) return descent.status();
        storage::PageRef& leaf = descent.value().leaf;
        IndexLeafView view(leaf.bytes());
        std::uint64_t here = 0;
        // A refusal after a removal still logs what this hold changed
        // before it is returned (DD-R6).
        Status stop = Status::OK();
        // Every following entry the same held leaf still covers is taken
        // under the same hold and logged in the same image. The entries
        // ascend, so each is above one this leaf covers; only its upper
        // bound is asked.
        for (;;) {
            const std::vector<std::byte>& entry = entries[i];
            const std::uint16_t at = view.LowerBound(entry);
            if (at > 0 && at < view.entry_count()) {
                auto stored = view.Entry(at);
                if (!stored.ok()) {
                    stop = stored.status();
                    break;
                }
                if (std::memcmp(stored.value().data(), entry.data(), entry.size()) == 0) {
                    if (stop = view.RemoveEntry(at); !stop.ok()) break;
                    ++here;
                }
            }
            // Position 0 is kept by rule (DD-Q3 (a)); an entry not found
            // was never here or is gone already.
            if (++i == entries.size()) break;
            auto covers = LeafStillCoversKey(store, view, layout, entries[i]);
            if (!covers.ok()) {
                stop = covers.status();
                break;
            }
            if (!covers.value()) break;
        }
        if (here > 0) {
            if (Status s = log_leaf(leaf); !s.ok()) return s;
            removed += here;
        }
        if (!stop.ok()) return stop;
    }
    return removed;
}

void PrecedingSortKey(std::span<std::byte> key) {
    for (std::size_t b = key.size(); b-- > 0;) {
        if (key[b] != std::byte{0}) {
            key[b] = static_cast<std::byte>(static_cast<std::uint8_t>(key[b]) - 1);
            return;
        }
        key[b] = std::byte{0xFF};  // borrow
    }
}

namespace {

// The walk rightwards from `leaf`, held: from its first entry, or, under a
// `low`, from the first one at or above it.
Status VisitRightwards(
    storage::PageStore& store, storage::PageRef leaf, const IndexLayout& layout,
    storage::PageAccess access, std::span<const std::byte> low,
    FunctionRef<StatusOr<storage::VisitControl>(PageId, IndexLeafView&, std::uint16_t)> fn) {
    // A cyclic sibling link would otherwise be an infinite loop inside a
    // request; the guard is a cycle check, not a length (G19).
    storage::PageChainGuard guard("index leaf chain");
    for (;;) {
        const PageId current = leaf.page_id();
        if (Status s = guard.Visit(current); !s.ok()) return s;
        IndexLeafView view(leaf.bytes());
        const std::uint16_t n = view.entry_count();
        std::uint16_t i = low.empty() ? std::uint16_t{0} : view.LowerBound(low);
        if (i < n) low = {};  // every entry from here on is above it
        for (; i < n; ++i) {
            auto outcome = storage::ResolveVisit(fn(current, view, i), "IndexVisit");
            if (!outcome.ok()) return outcome.status();
            if (outcome.value() == storage::VisitControl::kStop) return Status::OK();
        }
        const PageId next = view.right_sibling();
        if (next == kInvalidPageId) return Status::OK();
        leaf.Release();
        auto fetched = IndexFetchLeaf(store, next, layout, access);
        if (!fetched.ok()) return fetched.status();
        leaf = std::move(fetched.value());
    }
}

}  // namespace

Status IndexVisitAtOrAbove(
    storage::PageStore& store, PageId root, const IndexLayout& layout,
    std::span<const std::byte> low,
    FunctionRef<StatusOr<storage::VisitControl>(PageId, IndexLeafView&, std::uint16_t)> fn) {
    if (low.size() != layout.sort_key_width()) {
        return Status::InvalidArgument("an index visit starts at a whole sort key");
    }
    auto descent = DescendTo(store, root, layout, low, /*leaf_for_write=*/false);
    if (!descent.ok()) return descent.status();
    return VisitRightwards(store, std::move(descent.value().leaf), layout,
                           storage::PageAccess::kRead, low, fn);
}

Status IndexVisit(
    storage::PageStore& store, PageId root, const IndexLayout& layout,
    storage::PageAccess access,
    FunctionRef<StatusOr<storage::VisitControl>(PageId, IndexLeafView&, std::uint16_t)> fn) {
    auto first = LeftmostLeaf(store, root, layout);
    if (!first.ok()) return first.status();
    auto leaf = IndexFetchLeaf(store, first.value(), layout, access);
    if (!leaf.ok()) return leaf.status();
    return VisitRightwards(store, std::move(leaf.value()), layout, access, /*low=*/{}, fn);
}

StatusOr<std::uint16_t> IndexHeight(storage::PageStore& store, PageId root,
                                    const IndexLayout& layout) {
    auto bytes = store.GetForRead(root);
    if (!bytes.ok()) return bytes.status();
    if (IsLeafPage(bytes.value().bytes())) return std::uint16_t{1};
    if (Status s = RequireType(bytes.value().bytes(), root, PageType::kIndexInternal); !s.ok()) return s;

    IndexInternalView node(bytes.value().bytes());
    if (Status s = node.CheckAgainst(layout, root); !s.ok()) return s;
    return static_cast<std::uint16_t>(node.level() + 1);
}

StatusOr<std::uint32_t> IndexLeafCount(storage::PageStore& store, PageId root,
                                        const IndexLayout& layout) {
    auto first = LeftmostLeaf(store, root, layout);
    if (!first.ok()) return first.status();

    std::uint32_t leaves = 0;
    PageId current = first.value();
    storage::PageChainGuard guard("index leaf chain");
    for (;;) {
        if (Status s = guard.Visit(current); !s.ok()) return s;
        auto bytes = store.GetForRead(current);
        if (!bytes.ok()) return bytes.status();
        ++leaves;

        const PageId next = IndexLeafView(bytes.value().bytes()).right_sibling();
        if (next == kInvalidPageId) return leaves;
        current = next;
    }
}

StatusOr<std::uint64_t> IndexEntryCount(storage::PageStore& store, PageId root,
                                         const IndexLayout& layout) {
    std::uint64_t entries = 0;
    Status s = IndexVisit(store, root, layout, storage::PageAccess::kRead,
                          [&](PageId, IndexLeafView&, std::uint16_t) -> StatusOr<storage::VisitControl> {
                              ++entries;
                              return storage::VisitControl::kContinue;
                          });
    if (!s.ok()) return s;
    return entries;
}

}  // namespace kds::index
