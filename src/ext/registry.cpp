#include "kds/ext/registry.hpp"

#include <cctype>
#include <memory>

#include "kds/catalog/well_known.hpp"

namespace kds::ext {

namespace {

// An identifier the grammar reads as one name: a letter or underscore, then
// letters, digits and underscores. No dot - the dot is the qualifier's.
bool IsIdentifier(std::string_view s) noexcept {
    if (s.empty()) return false;
    for (std::size_t i = 0; i < s.size(); ++i) {
        const unsigned char c = static_cast<unsigned char>(s[i]);
        const bool ok = std::isalpha(c) || c == '_' || (i > 0 && std::isdigit(c));
        if (!ok) return false;
    }
    return true;
}

// The catalog's column types, which are dense (`well_known.hpp`).
bool IsColumnType(std::uint32_t type_val) noexcept {
    return type_val >= catalog::kTypeValInt8 && type_val <= catalog::kTypeValVector;
}

// Why `module` is kept out, or empty. The first violation only.
std::string CheckContract(const Extension& module) {
    if (module.interface_version != kInterfaceVersion) {
        return "interface version " + std::to_string(module.interface_version) +
               " is not this build's " + std::to_string(kInterfaceVersion);
    }
    if (!IsIdentifier(module.name)) {
        return "the extension's name '" + std::string(module.name) +
               "' is not an identifier (empty, or it holds a dot or a non-name character)";
    }
    for (std::size_t i = 0; i < module.functions.size(); ++i) {
        const Function& fn = module.functions[i];
        if (!IsIdentifier(fn.name)) {
            return "function " + std::to_string(i) + "'s name '" + std::string(fn.name) +
                   "' is not an identifier";
        }
        if (fn.evaluate == nullptr) {
            return "function '" + std::string(fn.name) + "' declares no evaluate";
        }
        if (fn.arity > exec::kMaxFunctionArgs) {
            return "function '" + std::string(fn.name) + "' takes " + std::to_string(fn.arity) +
                   " arguments, more than " + std::to_string(exec::kMaxFunctionArgs);
        }
        if (fn.arity > 0 && !IsColumnType(fn.arg_type_val)) {
            return "function '" + std::string(fn.name) + "' declares an unknown argument type " +
                   std::to_string(fn.arg_type_val);
        }
        if (!IsColumnType(fn.result_type_val)) {
            return "function '" + std::string(fn.name) + "' declares an unknown result type " +
                   std::to_string(fn.result_type_val);
        }
        // A range is covered through one argument (`FunctionEntry::cover`).
        if (fn.cover != nullptr && fn.arity != 1) {
            return "function '" + std::string(fn.name) + "' declares a cover and takes " +
                   std::to_string(fn.arity) + " arguments, not one";
        }
        for (std::size_t j = 0; j < i; ++j) {
            if (IEquals(module.functions[j].name, fn.name)) {
                return "function '" + std::string(fn.name) + "' is declared twice";
            }
        }
    }
    return {};
}

// The test seam's stack (`ScopedLinkedOverrideForTest`), newest last.
struct Override {
    std::string name;
    bool hide = false;
    std::uint32_t version = 0;
};
std::vector<Override>& Overrides() {
    static std::vector<Override> stack;
    return stack;
}

const Override* OverrideFor(std::string_view name, bool want_hide) {
    const std::vector<Override>& stack = Overrides();
    for (auto it = stack.rbegin(); it != stack.rend(); ++it) {
        if (it->hide == want_hide && IEquals(it->name, name)) return &*it;
    }
    return nullptr;
}

std::vector<LinkedExtension> Build() {
    std::vector<LinkedExtension> out;
    const std::span<const ModuleFn> modules = LinkedModules();
    out.reserve(modules.size());
    for (const ModuleFn make : modules) {
        LinkedExtension linked = LinkExtension(make());
        // A second module of one name is kept out: names are the SQL
        // surface, and the first in the build's order keeps it.
        for (const LinkedExtension& earlier : out) {
            if (linked.valid() && earlier.valid() && IEquals(earlier.name, linked.name)) {
                linked.problem = "another linked module is named '" + linked.name + "'";
                linked.functions.clear();
                linked.names.clear();
            }
        }
        out.push_back(std::move(linked));
    }
    return out;
}

}  // namespace

bool IEquals(std::string_view a, std::string_view b) noexcept {
    if (a.size() != b.size()) return false;
    for (std::size_t i = 0; i < a.size(); ++i) {
        if (std::tolower(static_cast<unsigned char>(a[i])) !=
            std::tolower(static_cast<unsigned char>(b[i]))) {
            return false;
        }
    }
    return true;
}

LinkedExtension LinkExtension(const Extension& module) {
    LinkedExtension out;
    out.name = std::string(module.name);
    out.version = std::string(module.version);
    out.supplier = std::string(module.supplier);
    out.interface_version = module.interface_version;
    out.install_sql = std::string(module.install_sql);
    out.problem = CheckContract(module);
    if (!out.valid()) return out;
    for (const Function& fn : module.functions) {
        // A deque never moves an element, so the entry's `name` view into
        // its owned string stays valid for the extension's life.
        const std::string& qualified = out.names.emplace_back(out.name + "." + std::string(fn.name));
        exec::FunctionEntry entry;
        entry.name = qualified;
        entry.arity = fn.arity;
        entry.purity = fn.purity;
        entry.arg_type_val = fn.arg_type_val;
        entry.result_type_val = fn.result_type_val;
        entry.evaluate = fn.evaluate;
        entry.cover = fn.cover;
        out.functions.push_back(entry);
    }
    return out;
}

std::span<const LinkedExtension> LinkedExtensions() {
    // Built on first use and never changed. The deque inside each element
    // is moved with its owner and keeps its elements in place.
    static const std::vector<LinkedExtension> kLinked = Build();
    return kLinked;
}

const LinkedExtension* FindLinkedExtension(std::string_view name) {
    if (OverrideFor(name, /*want_hide=*/true) != nullptr) return nullptr;
    for (const LinkedExtension& ext : LinkedExtensions()) {
        if (IEquals(ext.name, name)) return &ext;
    }
    return nullptr;
}

std::uint32_t DeclaredInterfaceVersion(const LinkedExtension& module) {
    const Override* declared = OverrideFor(module.name, /*want_hide=*/false);
    return declared != nullptr ? declared->version : module.interface_version;
}

ScopedLinkedOverrideForTest::ScopedLinkedOverrideForTest(std::string_view name, bool hide,
                                                         std::uint32_t version) {
    Overrides().push_back(Override{std::string(name), hide, version});
}

ScopedLinkedOverrideForTest ScopedLinkedOverrideForTest::Hide(std::string_view name) {
    return ScopedLinkedOverrideForTest(name, true, 0);
}

ScopedLinkedOverrideForTest ScopedLinkedOverrideForTest::Declare(std::string_view name,
                                                                 std::uint32_t version) {
    return ScopedLinkedOverrideForTest(name, false, version);
}

ScopedLinkedOverrideForTest::ScopedLinkedOverrideForTest(
    ScopedLinkedOverrideForTest&& other) noexcept
    : armed_(other.armed_) {
    other.armed_ = false;
}

ScopedLinkedOverrideForTest::~ScopedLinkedOverrideForTest() {
    if (armed_) Overrides().pop_back();
}

const exec::FunctionEntry* FindLinkedFunction(const LinkedExtension& ext, std::string_view fn) {
    for (const exec::FunctionEntry& entry : ext.functions) {
        if (OverrideFor(entry.name, /*want_hide=*/true) != nullptr) continue;
        // The entry's name is `<ext>.<fn>`.
        std::string_view bare = entry.name;
        bare.remove_prefix(ext.name.size() + 1);
        if (IEquals(bare, fn)) return &entry;
    }
    return nullptr;
}

bool SplitQualified(std::string_view name, std::string_view& ext, std::string_view& fn) {
    const std::size_t dot = name.find('.');
    if (dot == std::string_view::npos) return false;
    ext = name.substr(0, dot);
    fn = name.substr(dot + 1);
    return true;
}

}  // namespace kds::ext
