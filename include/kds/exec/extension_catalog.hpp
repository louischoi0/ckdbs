#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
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

StatusOr<std::vector<ExtensionRow>> ListExtensions(catalog::Catalog& catalog,
                                                   storage::PageStore& store);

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
// it (case-insensitively), then `.`, an identifier and `(`.
bool TextNamesExtension(std::string_view text, std::string_view ext_name);

// What stored text names extension `ext_name`, or nullopt: a view's body, a
// plan's statement, a Cabin's key text, an assertion's or a Transition's
// declaration. `DROP EXTENSION` is RESTRICTed by it. The answer reads like
// "view 'v'".
StatusOr<std::optional<std::string>> ExtensionDependant(catalog::Catalog& catalog,
                                                        storage::PageStore& store,
                                                        std::string_view ext_name);

}  // namespace kds::exec
