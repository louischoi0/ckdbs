#pragma once

#include <cstdint>
#include <deque>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "kds/exec/functions.hpp"
#include "kds/ext/extension.hpp"

// The registry of linked extension modules (FP-S2, `docs/spec/extension.md`).
//
// **Built once, from the list the build generated** (`KDS_EXTENSIONS`,
// `cmake/ext_modules.cpp.in`): there is no static-initializer registration,
// because an object of a static library nothing references is dropped by the
// linker. Each module's `Extension` is checked against the contract; one that
// violates it is **kept out and reported** (`problem`), never aborted on, so
// `sys.extensions` can show it and the server still starts.
//
// Every function of an accepted module is an owned `exec::FunctionEntry`
// named `<extension>.<function>`, with a row form only (`value_form` none),
// whose address is stable for the process.

namespace kds::ext {

struct LinkedExtension {
    std::string name;
    std::string version;
    std::string supplier;
    std::uint32_t interface_version = 0;
    std::string install_sql;
    // Empty: the module meets the contract. Else why it is kept out; its
    // `functions` is then empty.
    std::string problem;
    // Owned names, stable once the extension is in the registry: the
    // entries' `name` views point into `names`.
    std::deque<std::string> names;
    std::deque<exec::FunctionEntry> functions;

    bool valid() const noexcept { return problem.empty(); }
};

// ASCII case-insensitive equality: how every extension and function name is compared.
bool IEquals(std::string_view a, std::string_view b) noexcept;

// The contract check and conversion of one module: the registry's step, and
// the seam a test hands a deliberately bad module to.
LinkedExtension LinkExtension(const Extension& module);

// Every linked module, in the build's order, the invalid ones included.
std::span<const LinkedExtension> LinkedExtensions();

// The linked module named `name`, case-insensitively, or nullptr.
const LinkedExtension* FindLinkedExtension(std::string_view name);

// `ext`'s function `fn` (unqualified), case-insensitively, or nullptr.
const exec::FunctionEntry* FindLinkedFunction(const LinkedExtension& ext, std::string_view fn);

// A function name written `ext.fn`, split at its dot; false for none.
bool SplitQualified(std::string_view name, std::string_view& ext, std::string_view& fn);

// The interface version `module` declares: the module's own, or the one a
// `ScopedLinkedOverrideForTest` reports for it. What a `sys.extensions` row's
// recorded version is compared with (FP-S3).
std::uint32_t DeclaredInterfaceVersion(const LinkedExtension& module);

// **Tests only** (FP-S3): for its lifetime the registry reports the module
// named `name`, or the one function `ext.fn`, absent (`Hide`), or the module
// declaring interface version `version`
// (`Declare`), as a build that did not link it or linked another would.
// Mirrors `exec::ScopedTestFunction`: nests, restores in its destructor, and
// nothing else may hold one across a statement another thread runs. The
// registry's own storage is untouched, so a pointer already taken stays valid.
class ScopedLinkedOverrideForTest {
public:
    static ScopedLinkedOverrideForTest Hide(std::string_view name);
    static ScopedLinkedOverrideForTest Declare(std::string_view name, std::uint32_t version);
    ~ScopedLinkedOverrideForTest();
    ScopedLinkedOverrideForTest(ScopedLinkedOverrideForTest&& other) noexcept;
    ScopedLinkedOverrideForTest(const ScopedLinkedOverrideForTest&) = delete;
    ScopedLinkedOverrideForTest& operator=(const ScopedLinkedOverrideForTest&) = delete;
    ScopedLinkedOverrideForTest& operator=(ScopedLinkedOverrideForTest&&) = delete;

private:
    ScopedLinkedOverrideForTest(std::string_view name, bool hide, std::uint32_t version);
    bool armed_ = true;
};

// The generated list: each module's registration, in the build's order.
using ModuleFn = Extension (*)();
std::span<const ModuleFn> LinkedModules();

}  // namespace kds::ext
