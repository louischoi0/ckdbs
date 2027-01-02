#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "kds/base/status.hpp"
#include "kds/catalog/catalog.hpp"
#include "kds/ext/registry.hpp"
#include "kds/storage/page_store.hpp"

namespace kds::wal {
class WalManager;
}

// `sys.extensions` (FP-S2, `docs/spec/extension.md`): the extensions an
// administrator created, one declaration-relation row each
// (`declaration_relation.hpp`; oid 169, root page 20). A row's `name` is the
// extension's, its `aux` the interface version the module declared, and its
// `source_text` `version=<v>;supplier=<s>`.
//
// A write commits at its statement (`kBootstrapXid`), as every declaration
// does, so `CREATE EXTENSION` and `DROP EXTENSION` are autocommit only.
//
// **A statement with no qualified call never reads this relation** (FP-R1):
// `ExtensionCreated` is asked only when a function conjunct names `ext.fn`.

namespace kds::exec {

struct ExtensionRow {
    std::uint64_t id = 0;
    std::string name;
    std::string version;
    std::string supplier;
    std::int64_t interface_version = 0;
};

// What a row's extension is now (FP-S3, `docs/spec/extension.md` §4a): computed
// from the row and the linked registry, never stored. A row is **available**
// where a valid linked module has its name and declares the interface version
// the row recorded; **unavailable** otherwise, with `reason` saying which.
struct ExtensionAvailability {
    bool available = false;
    std::string reason;  // empty when available
};
ExtensionAvailability AvailabilityOf(const ExtensionRow& row);

StatusOr<std::vector<ExtensionRow>> ListExtensions(catalog::Catalog& catalog,
                                                   storage::PageStore& store);

// The row named `name` (case-insensitively), or nullopt.
StatusOr<std::optional<ExtensionRow>> FindExtensionRow(catalog::Catalog& catalog,
                                                       storage::PageStore& store,
                                                       std::string_view name);

// The linked entry a qualified call `ext.fn` names, once the extension is
// created in this instance and available (`docs/spec/extension.md` §4): the
// one resolution a WHERE conjunct and a Cabin's key (FP-S4) share. `at` is
// appended to every refusal (" (byte N)"). Refusals: no linked module or no
// such function `InvalidArgument`; a module kept out, linked and not
// created, or recorded and unavailable (FP-R7) `Unsupported`. A null
// `catalog` has no rows, so nothing is created.
StatusOr<const FunctionEntry*> ResolveExtensionCall(catalog::Catalog* catalog,
                                                    std::string_view qualified,
                                                    std::string_view at);

// Whether `text` holds a call of an extension that has a row and is
// unavailable; that extension's name and reason, or nullopt. A plan whose
// statement does is `invalid` (FP-R7). Reads `sys.extensions` only where the
// text holds a qualified call, so a statement without one never does (FP-R1).
StatusOr<std::optional<std::pair<std::string, std::string>>> UnavailableExtensionNamedBy(
    catalog::Catalog& catalog, storage::PageStore& store, std::string_view text);

// Whether a row named `name` (case-insensitively) is recorded.
StatusOr<bool> ExtensionCreated(catalog::Catalog& catalog, storage::PageStore& store,
                                std::string_view name);

// Records `module` as created. `AlreadyExists` where the name is taken.
Status CreateExtensionRow(catalog::Catalog& catalog, storage::PageStore& store,
                          wal::WalManager* wal, const ext::LinkedExtension& module);

// Removes the row named `name`; `NotFound` if there is none.
Status DropExtensionRow(catalog::Catalog& catalog, storage::PageStore& store,
                        wal::WalManager* wal, std::string_view name);

// Whether `text` names a function of extension `ext_name`: a token equal to
// it (case-insensitively; any token if `ext_name` is empty), then `.`, an
// identifier and `(`.
bool TextNamesExtension(std::string_view text, std::string_view ext_name);

// What stored text names extension `ext_name`, or nullopt: a view's body, a
// plan's statement, a Cabin's key text, an assertion's or a Transition's
// declaration, a template's body. `DROP EXTENSION` is RESTRICTed by it. The answer reads like
// "view 'v'".
StatusOr<std::optional<std::string>> ExtensionDependant(catalog::Catalog& catalog,
                                                        storage::PageStore& store,
                                                        std::string_view ext_name);

}  // namespace kds::exec
