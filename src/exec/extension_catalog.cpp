#include "kds/exec/extension_catalog.hpp"

#include "kds/exec/declaration_relation.hpp"
#include "kds/exec/plan_catalog.hpp"
#include "kds/exec/template_catalog.hpp"
#include "kds/parser/lexer.hpp"

namespace kds::exec {

namespace {

constexpr std::string_view kKind = "extension";
constexpr std::string_view kVersionKey = "version=";
constexpr std::string_view kSupplierKey = ";supplier=";

ExtensionRow ToRow(DeclarationRow&& row) {
    ExtensionRow out;
    out.id = row.id;
    out.name = std::move(row.name);
    out.interface_version = row.aux;
    std::string_view text = row.source_text;
    if (text.starts_with(kVersionKey)) {
        text.remove_prefix(kVersionKey.size());
        const std::size_t at = text.find(kSupplierKey);
        if (at != std::string_view::npos) {
            out.version = std::string(text.substr(0, at));
            out.supplier = std::string(text.substr(at + kSupplierKey.size()));
        }
    }
    return out;
}

}  // namespace

ExtensionAvailability AvailabilityOf(const ExtensionRow& row) {
    const ext::LinkedExtension* module = ext::FindLinkedExtension(row.name);
    if (module == nullptr) return {false, "no linked module has that name"};
    // The version first: a module declaring another one is also kept out by
    // the registry, and the row's own comparison says it better.
    const std::uint32_t declared = ext::DeclaredInterfaceVersion(*module);
    if (static_cast<std::int64_t>(declared) != row.interface_version) {
        return {false, "the row recorded interface version " +
                           std::to_string(row.interface_version) +
                           "; the linked module declares " + std::to_string(declared)};
    }
    if (!module->valid()) {
        return {false, "the linked module does not meet the interface contract: " +
                           module->problem};
    }
    return {true, {}};
}

StatusOr<std::optional<ExtensionRow>> FindExtensionRow(catalog::Catalog& catalog,
                                                       storage::PageStore& store,
                                                       std::string_view name) {
    auto found = FindDeclarationByName(catalog, store, catalog::kSysExtensionsTable, name);
    if (!found.ok()) return found.status();
    if (!found.value().has_value()) return std::optional<ExtensionRow>{};
    return std::optional<ExtensionRow>(ToRow(std::move(*found.value())));
}

StatusOr<std::optional<std::pair<std::string, std::string>>> UnavailableExtensionNamedBy(
    catalog::Catalog& catalog, storage::PageStore& store, std::string_view text) {
    // FP-R1: the rows are read only for a text holding a qualified call
    // (`x.f(`), found lexically; a plan match on a text without one reads none.
    if (!TextNamesExtension(text, {})) {
        return std::optional<std::pair<std::string, std::string>>{};
    }
    auto rows = ListExtensions(catalog, store);
    if (!rows.ok()) return rows.status();
    for (const ExtensionRow& row : rows.value()) {
        const ExtensionAvailability state = AvailabilityOf(row);
        if (!state.available && TextNamesExtension(text, row.name)) {
            return std::optional<std::pair<std::string, std::string>>({row.name, state.reason});
        }
    }
    return std::optional<std::pair<std::string, std::string>>{};
}

StatusOr<const FunctionEntry*> ResolveExtensionCall(catalog::Catalog* catalog,
                                                    std::string_view qualified,
                                                    std::string_view at) {
    std::string_view ext_name;
    std::string_view fn_name;
    if (!ext::SplitQualified(qualified, ext_name, fn_name)) {
        return Status::Corruption("a qualified call with no qualifier" + std::string(at));
    }
    // The row first (FP-S3, FP-R7): an extension that was created and whose
    // module is not there, or not as recorded, is refused by name - never
    // answered by another function of the same name.
    std::optional<ExtensionRow> row;
    if (catalog != nullptr) {
        auto found = FindExtensionRow(*catalog, catalog->store(), ext_name);
        if (!found.ok()) return found.status();
        row = std::move(found.value());
    }
    if (row.has_value()) {
        const ExtensionAvailability state = AvailabilityOf(*row);
        if (!state.available) {
            return Status::Unsupported("extension '" + row->name + "' is unavailable: " +
                                       state.reason + std::string(at));
        }
    }
    const ext::LinkedExtension* module = ext::FindLinkedExtension(ext_name);
    if (module == nullptr) {
        return Status::InvalidArgument("unknown extension '" + std::string(ext_name) + "'" +
                                       std::string(at));
    }
    if (!module->valid()) {
        return Status::Unsupported("extension '" + module->name +
                                   "' is linked but does not meet the interface contract: " +
                                   module->problem + std::string(at));
    }
    const FunctionEntry* fn = ext::FindLinkedFunction(*module, fn_name);
    if (fn == nullptr) {
        return Status::InvalidArgument("unknown function '" + std::string(qualified) + "'" +
                                       std::string(at));
    }
    if (!row.has_value()) {
        return Status::Unsupported("extension '" + module->name + "' is not created; CREATE EXTENSION " +
                                   module->name + std::string(at));
    }
    return fn;
}

StatusOr<std::vector<ExtensionRow>> ListExtensions(catalog::Catalog& catalog,
                                                   storage::PageStore& store) {
    auto rows = ScanDeclarations(catalog, store, catalog::kSysExtensionsTable);
    if (!rows.ok()) return rows.status();
    std::vector<ExtensionRow> out;
    out.reserve(rows.value().size());
    for (DeclarationRow& row : rows.value()) out.push_back(ToRow(std::move(row)));
    return out;
}

StatusOr<bool> ExtensionCreated(catalog::Catalog& catalog, storage::PageStore& store,
                                std::string_view name) {
    auto found = FindDeclarationByName(catalog, store, catalog::kSysExtensionsTable, name);
    if (!found.ok()) return found.status();
    return found.value().has_value();
}

Status CreateExtensionRow(catalog::Catalog& catalog, storage::PageStore& store,
                          wal::WalManager* wal, const ext::LinkedExtension& module) {
    auto id = catalog.AllocateRowId(catalog::kSysExtensionsTable);
    if (!id.ok()) return id.status();
    DeclarationRow row;
    row.id = id.value();
    row.aux = static_cast<std::int64_t>(module.interface_version);
    row.name = module.name;
    row.source_text = std::string(kVersionKey) + module.version + std::string(kSupplierKey) +
                      module.supplier;
    return InsertDeclaration(catalog, store, wal, catalog::kSysExtensionsTable, kKind, row);
}

Status DropExtensionRow(catalog::Catalog& catalog, storage::PageStore& store,
                        wal::WalManager* wal, std::string_view name) {
    auto gone = DeleteDeclaration(catalog, store, wal, catalog::kSysExtensionsTable, kKind, name);
    return gone.ok() ? Status::OK() : gone.status();
}

bool TextNamesExtension(std::string_view text, std::string_view ext_name) {
    parser::Lexer lexer(text);
    // A window of the last four tokens: name, dot, identifier, paren.
    parser::Token window[4];
    std::size_t seen = 0;
    for (parser::Token tok = lexer.Next(); tok.type != parser::TokenType::kEof;
         tok = lexer.Next()) {
        window[seen % 4] = tok;
        ++seen;
        if (seen < 4) continue;
        const parser::Token& head = window[(seen - 4) % 4];
        const parser::Token& dot = window[(seen - 3) % 4];
        const parser::Token& fn = window[(seen - 2) % 4];
        const parser::Token& paren = window[(seen - 1) % 4];
        if ((head.type == parser::TokenType::kIdent || head.type == parser::TokenType::kKeyword) &&
            (ext_name.empty() || ext::IEquals(head.text, ext_name)) && dot.type == parser::TokenType::kDot &&
            (fn.type == parser::TokenType::kIdent || fn.type == parser::TokenType::kKeyword) &&
            paren.type == parser::TokenType::kLParen) {
            return true;
        }
    }
    return false;
}

StatusOr<std::optional<std::string>> ExtensionDependant(catalog::Catalog& catalog,
                                                        storage::PageStore& store,
                                                        std::string_view ext_name) {
    auto views = catalog.ListViews();
    if (!views.ok()) return views.status();
    for (const catalog::ViewDef& view : views.value()) {
        if (TextNamesExtension(view.text, ext_name)) return std::optional<std::string>("view '" + view.name + "'");
    }
    // Each name's standing row, not one an `ALTER TEMPLATE` superseded.
    auto templates = ListTemplates(catalog, store);
    if (!templates.ok()) return templates.status();
    for (const TemplateRow& row : templates.value()) {
        if (TextNamesExtension(row.source, ext_name)) {
            return std::optional<std::string>("template '" + row.name + "'");
        }
    }
    struct Source {
        catalog::Oid rel;
        std::string_view what;
    };
    static constexpr Source kSources[] = {
        {catalog::kSysPlansTable, "plan"},
        {catalog::kSysCabinExprsTable, "cabin key"},
        {catalog::kSysAssertionsTable, "assertion"},
        {catalog::kSysTransitionsTable, "transition"},
    };
    for (const Source& source : kSources) {
        auto rows = ScanDeclarations(catalog, store, source.rel);
        if (!rows.ok()) return rows.status();
        for (const DeclarationRow& row : rows.value()) {
            // A holder's plan RESTRICTs nothing (FR-R5,
            // `admin_plans.hpp` `PlanOrigin`): the drop goes through, and
            // the plan's row serves nothing while no statement naming the
            // extension compiles.
            if (source.rel == catalog::kSysPlansTable && (row.flags & kPlanFlagHolder) != 0) {
                continue;
            }
            if (TextNamesExtension(row.source_text, ext_name)) {
                return std::optional<std::string>(std::string(source.what) + " '" + row.name + "'");
            }
        }
    }
    return std::optional<std::string>{};
}

}  // namespace kds::exec
