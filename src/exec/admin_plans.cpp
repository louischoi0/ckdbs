#include "kds/exec/admin_plans.hpp"

#include <utility>

#include "kds/parser/lexer.hpp"

namespace kds::exec {

// The words are the plan grammar's (`parser/plan_clause.hpp`, FO-R4): one
// table, read by the clause, the variant, a `sys.plans` row and `ANALYZE`.
std::string_view ArmName(ArmPin::Arm arm) noexcept {
    return parser::PlanArmName(static_cast<parser::PlanArm>(arm));
}

std::optional<ArmPin::Arm> ArmFromName(std::string_view word) noexcept {
    const auto arm = parser::PlanArmFromName(word);
    if (!arm.has_value()) return std::nullopt;
    return static_cast<ArmPin::Arm>(*arm);
}

std::string_view BuildName(ArmPin::Build build) noexcept {
    switch (build) {
        case ArmPin::Build::kOn: return "ON";
        case ArmPin::Build::kOff: return "OFF";
        case ArmPin::Build::kLadder: return {};
    }
    return {};
}

const PlanVariant& AdminPlan::Choose(std::string_view statement) const {
    if (variants.size() == 1) return variants.front();
    return Choose(std::span<const parser::StatementArgument>(parser::ArgumentsOf(statement)));
}

const PlanVariant& AdminPlan::Choose(std::span<const parser::StatementArgument> args) const {
    if (variants.size() == 1) return variants.front();
    for (const PlanVariant& variant : variants) {
        if (PlanRuleHolds(variant.rule, args)) return variant;
    }
    // Unreachable for a plan the DDL made, whose last variant is `ELSE`.
    return variants.back();
}

AdminPlans::Partition& AdminPlans::PartitionOf(const CapturedKey& key) noexcept {
    return partitions_[(CapturedKeyHash{}(key) >> 32) % kPartitions];
}

std::shared_ptr<const AdminPlan> AdminPlans::Find(const CapturedKey& key) {
    Partition& partition = PartitionOf(key);
    const LatchGuard hold(&partition.latch);
    const auto it = partition.plans.find(key);
    if (it == partition.plans.end()) return nullptr;
    // The administrator's word stands over a holder's (FR-R4): its plan
    // where the shape has one - served or, disabled, nothing.
    const Entry& admin = Slot(it->second, PlanOrigin::kAdmin);
    if (admin.plan != nullptr) return admin.enabled ? admin.plan : nullptr;
    const Entry& holder = Slot(it->second, PlanOrigin::kHolder);
    return holder.enabled ? holder.plan : nullptr;
}

std::optional<std::string> AdminPlans::Holder(const CapturedKey& key, PlanOrigin origin) {
    Partition& partition = PartitionOf(key);
    const LatchGuard hold(&partition.latch);
    const auto it = partition.plans.find(key);
    if (it == partition.plans.end()) return std::nullopt;
    const Entry& entry = Slot(it->second, origin);
    if (entry.plan == nullptr) return std::nullopt;
    return entry.plan->name;
}

void AdminPlans::Install(std::shared_ptr<const AdminPlan> plan, bool enabled) {
    Partition& partition = PartitionOf(plan->key);
    const LatchGuard hold(&partition.latch);
    const CapturedKey key = plan->key;
    const PlanOrigin origin = plan->origin;
    Entry& entry = Slot(partition.plans[key], origin);
    if (entry.plan == nullptr) CountPlan(origin, true);
    if (entry.enabled != enabled) CountEnabled(key, enabled);
    entry = Entry{std::move(plan), enabled};
}

void AdminPlans::CountEnabled(const CapturedKey& key, bool enabled) noexcept {
    const std::uint64_t one = enabled ? 1 : ~std::uint64_t{0};  // +1 or -1
    enabled_.fetch_add(one, std::memory_order_relaxed);
    if (key.n == 1) enabled_single_.fetch_add(one, std::memory_order_relaxed);
}

void AdminPlans::CountPlan(PlanOrigin origin, bool more) noexcept {
    const std::uint64_t one = more ? 1 : ~std::uint64_t{0};  // +1 or -1
    plans_.fetch_add(one, std::memory_order_relaxed);
    if (origin == PlanOrigin::kHolder) holder_plans_.fetch_add(one, std::memory_order_relaxed);
}

bool AdminPlans::Erase(const CapturedKey& key, PlanOrigin origin) {
    Partition& partition = PartitionOf(key);
    const LatchGuard hold(&partition.latch);
    const auto it = partition.plans.find(key);
    if (it == partition.plans.end()) return false;
    Entry& entry = Slot(it->second, origin);
    if (entry.plan == nullptr) return false;
    if (entry.enabled) CountEnabled(key, false);
    CountPlan(origin, false);
    entry = Entry{};
    if (Slot(it->second, PlanOrigin::kAdmin).plan == nullptr &&
        Slot(it->second, PlanOrigin::kHolder).plan == nullptr) {
        partition.plans.erase(it);
    }
    return true;
}

std::optional<std::string> AdminPlans::EnabledNaming(catalog::Oid oid) {
    return EnabledWhere([&](const CapturedKey& key, const AdminPlan&) { return key.Names(oid); });
}

std::optional<std::string> AdminPlans::EnabledPinning(catalog::Oid oid, ArmPin::Arm arm,
                                                      std::string_view name) {
    return EnabledWhere([&](const CapturedKey& key, const AdminPlan& plan) {
        for (const PlanVariant& variant : plan.variants) {
            for (std::size_t w = 0; w < variant.access.size() && w < key.n; ++w) {
                const ArmPin& pin = variant.access[w];
                if (key.oids[w] == oid && pin.arm == arm && !pin.forbid &&
                    SameName(pin.name, name)) {
                    return true;
                }
            }
        }
        return false;
    });
}

std::optional<std::string> AdminPlans::EnabledPinningIndex(catalog::Oid oid,
                                                           std::string_view index) {
    return EnabledPinning(oid, ArmPin::Arm::kIndex, index);
}

std::optional<std::string> AdminPlans::EnabledPinningCabin(catalog::Oid oid,
                                                           std::string_view column) {
    return EnabledPinning(oid, ArmPin::Arm::kCabin, column);
}

void AdminPlans::RecordLever(LeverRecord record) {
    const LatchGuard hold(&lever_latch_);
    record.seq = ++lever_seq_;
    lever_log_.push_back(std::move(record));
    if (lever_log_.size() > kLeverLogCapacity) lever_log_.pop_front();
}

std::vector<LeverRecord> AdminPlans::LeverLog() {
    const LatchGuard hold(&lever_latch_);
    return {lever_log_.begin(), lever_log_.end()};
}

bool AdminPlans::ChargeHolderDdl(std::string_view user, std::int64_t now_us) {
    constexpr std::int64_t kWindowUs = 60'000'000;
    const LatchGuard hold(&holder_ddl_latch_);
    DdlWindow& window = holder_ddl_[std::string(user)];
    if (window.charged == 0 || now_us < window.began_us || now_us - window.began_us >= kWindowUs) {
        window = DdlWindow{now_us, 0};
    }
    if (window.charged >= holder_ddl_per_minute_) return false;
    ++window.charged;
    return true;
}

void AdminPlans::ForgetRelation(catalog::Oid oid) {
    if (plans() == 0) return;
    for (Partition& partition : partitions_) {
        const LatchGuard hold(&partition.latch);
        for (auto it = partition.plans.begin(); it != partition.plans.end();) {
            if (!it->first.Names(oid)) {
                ++it;
                continue;
            }
            for (std::size_t o = 0; o < it->second.size(); ++o) {
                const Entry& entry = it->second[o];
                if (entry.plan == nullptr) continue;
                if (entry.enabled) CountEnabled(it->first, false);
                CountPlan(static_cast<PlanOrigin>(o), false);
            }
            it = partition.plans.erase(it);
        }
    }
}

}  // namespace kds::exec
