#pragma once

#include <cstdint>
#include <optional>

#include "kds/base/common.hpp"
#include "kds/storage/heap/heap_page.hpp"
#include "kds/storage/page_store.hpp"

// **The one verifier.** Whether the tuple a remembered location names is
// still the tuple that was remembered.
//
// Two subsystems ask this question, and they are deliberately made to ask it
// through the same code. A Waystone trail entry names `(page_id, slot)` for
// a tuple key it recorded (`docs/spec/waystone-concpets.md` §2 rules 1-2); a Cabin entry
// carries the same triple as an advisory *hint* on top of an authoritative
// tuple key (`docs/spec/cabin.md` C6, which requires the check to run "under the
// same rules as waystone entries - shared validation code, not a parallel
// implementation, two verifiers would be where the bugs live").
//
// ---- What a failure means, and what it does not --------------------------
//
// Every outcome below other than kOk is a **miss**, never an error. The
// caller falls back to the authoritative path - a descent, a walk, or a tuple key
// resolution - and the statement's answer is unchanged. That is what makes
// both structures deletable: a trail wholesale (invariant 8), a Cabin value
// at a time (§1's corollary).
//
// The outcomes are kept distinct only so a caller can *count* them. No
// caller may treat one as more authoritative than another - a caller that
// could tell "the page went away" from "someone else's row is there" would
// be tempted to trust the second.
//
// ---- The epoch check (docs/spec/heap-and-tuple.md §3.1a R4, PX04) -------
//
// **The page epoch is checked here**, once for both callers (Waystone spec
// §2 rule 2, the Cabin's `page_epoch`). The recorded epoch
// comes in from the caller's entry; the page's current epoch is read off
// the fetched bytes; a mismatch is a miss like every other outcome. A btree
// leaf division bumps its page's epoch (`btree.cpp`), so the check fires in
// production on a renumbered slot; the hand-bumped-epoch contract tests pin
// it from both suites.
//
// R4's pairing rule holds in both directions: the epoch never *accepts* a
// location on its own (the Keystone-id check below still runs on an epoch
// match), it only rejects a whole page's worth of recorded locations at
// once. The stored width is the entry formats' u32; the header's u64 is
// compared truncated, which reintroduces a wrap only after 2^32 epoch bumps
// of one page and is harmless anyway - a wrap collision merely readmits a
// location to the id check.
//
// ---- The class and owner check (BF-R10) ------------------------------------
//
// **The page must still be a row page of the relation the location was
// recorded for**: `kHeap` or `kBtreeLeaf`, carrying that relation's oid in
// `owner_oid` (`page.md` §2a). A dropped relation's pages are freed and
// handed out again (BF-R5, BF-R6), Keystone ids collide across relations by
// design, and the epoch is 0 on most pages - so without this a location
// remembered for a dropped relation, read on a page another relation now
// owns, validates whenever that relation's row there carries the expected
// tuple key. **It is the authority for a hint that outlives a freed removed
// leaf** (BTREE-AB-001 F3, the S2 proof's G2): an unlinked leaf's page is
// freed after a grace that waits for tasks and transactions, not for hints,
// so a hint naming it can be read on its next owner's page, and this is what
// makes that read a miss. For a dropped relation's pages it stays defence:
// no reader reaches a freed page there (BF-R8's mount-time argument). The
// header bytes are already in hand, so it costs a branch.
//
// ---- A heap's delete-marked slot (`heap-and-tuple.md` §3.1b, §4.1d) -------
//
// **On a `kHeapData` page a delete-marked slot is a miss.** A btree's key
// has one position, so the slot carrying a key is the key's row, deleted or
// not. A heap's key is bound by its Keystone index, not by the slot: the
// slot release's index purge removes a tombstone's entry once every reader
// is past its delete (`index.md` IX2a) whether or not that job retired the
// slot, and an `INSERT` naming the key then meets no entry, retires nothing
// and is placed by space. The tombstone still carries the key until a later
// job retires it, so a location recorded at it would validate and read "the
// key's row, deleted" while the key's live row sits in another slot - a
// committed row missed (sim seed 1000000015779). The descent a miss falls
// to asks the index, which is the authority; a reader still owed the
// deleted row finds it there too. The slot's flag is in the tuple already
// read, so it costs a branch.
//
// ---- What this deliberately does not check -------------------------------
//
// **Visibility.** MVCC is applied by the code that decodes the tuple,
// exactly as it would be on the authoritative path. A verifier that filtered
// by snapshot would be a second visibility rule.

namespace kds::exec {

enum class VerifyOutcome : std::uint8_t {
    // The tuple at `(page_id, slot)` carries the expected Keystone id.
    kOk,
    // The page could not be fetched.
    kPageGone,
    // The slot is retired, dead, or past the directory's end.
    kSlotGone,
    // The page's page epoch no longer matches the recorded one: tuples
    // on this page have moved since the location was recorded, so every
    // location recorded against it is untrusted at once (R4). Checked
    // before the slot is read - the point of an epoch is rejecting a page
    // without trusting anything on it.
    kEpochMismatch,
    // A tuple is there and it is a **different** one. This is the check that
    // makes a stale remembered location a miss rather than somebody else's
    // row, and it is the one the corrupted-trail contract test exists to
    // prove load-bearing.
    kTupleKeyMismatch,
    // The page is not a row page of the expected relation (BF-R10): freed
    // and reused, or never one. Checked before the epoch.
    kNotThisRelation,
    // A heap data page's slot carries the key and is delete-marked: the
    // key's row may be in another slot, which only the Keystone index says.
    kHeapTombstone,
};

struct VerifiedTuple {
    VerifyOutcome outcome = VerifyOutcome::kPageGone;

    // The page, **held**, and a view of it, set only when `outcome == kOk`,
    // so the caller reads the row without asking the store for a page this
    // call just had in hand. Empty otherwise. The view is valid for exactly
    // as long as `ref` is, and the slot it vouched for only that long
    // (btree.hpp `Location`).
    storage::PageRef ref;
    std::optional<heap::PageView> page;

    bool ok() const noexcept { return outcome == VerifyOutcome::kOk; }
};

// Fetches `page_id` for read, checks it is a row page of `expected_owner`,
// compares its page epoch against `recorded_epoch`, then reads `slot`
// and compares the tuple's Keystone id against `expected_tuple_key`.
//
// Never returns a Status: there is no failure here that is not a miss, and
// giving one a Status would put a "the trail was corrupt" error in front of
// a user whose query is perfectly answerable.
VerifiedTuple VerifyTupleAt(storage::PageStore& store, PageId page_id, std::uint16_t slot,
                            std::uint64_t expected_tuple_key, std::uint32_t recorded_epoch,
                            std::uint64_t expected_owner);

// The epoch to stamp on a location being *written*: `page_id`'s current
// page epoch, truncated to the entry formats' u32, and 0 for a page
// that cannot be read.
//
// The one producer, beside `VerifyTupleAt`'s one consumer, and here for the
// same reason that one is: a writer that stamps 0 against a bumped page
// records a hint that misses on every later resolve and is re-healed
// forever. Every site that mints or repairs a hint calls it rather than
// spelling the rule again.
//
// 0 on an unreadable page is deliberately the same value "never relayouted"
// carries: the entry is about to be verified against the page anyway, so
// the harmless direction is the one that re-checks rather than the one that
// rejects.
std::uint32_t CurrentPageEpoch(storage::PageStore& store, PageId page_id);

// The same rule on a page the caller already **holds** - which is the one
// to use when the location being stamped came from that hold (a descent's
// leaf): a re-fetch after the hold is gone can read a divide's epoch beside
// a pre-divide slot.
std::uint32_t CurrentPageEpoch(const heap::PageView& page);

}  // namespace kds::exec
