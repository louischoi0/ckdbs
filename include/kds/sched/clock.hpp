#pragma once

#include <cstdint>

// Injectable time source (rules.md #4: no std::chrono reads inside engine
// logic - the clock is a scheduler-provided interface). SystemClock is the
// one platform-layer implementation allowed to read a real clock; every
// other engine subsystem takes a `const Clock&` and calls Now() instead of
// touching std::chrono directly. ManualClock is the deterministic
// counterpart used by tests (and, later, the simulation harness in
// docs/spec/sched.md section 8).

namespace kds::sched {

using MonoTimeNs = std::uint64_t;

class Clock {
public:
    virtual ~Clock() = default;
    virtual MonoTimeNs Now() const = 0;
};

// Platform-layer implementation backed by std::chrono::steady_clock.
class SystemClock final : public Clock {
public:
    MonoTimeNs Now() const override;
};

// Deterministic clock for tests/simulation: time only moves when told to -
// by `Advance`, or, once `StepEveryRead` has set a step, by that much after
// every read, which is how a single-threaded cell makes time pass inside a
// call it cannot interrupt. With no step a read writes nothing.
class ManualClock final : public Clock {
public:
    explicit ManualClock(MonoTimeNs start = 0) noexcept : now_(start) {}

    MonoTimeNs Now() const override {
        const MonoTimeNs read = now_;
        if (step_ != 0) now_ += step_;
        return read;
    }
    void Advance(MonoTimeNs delta_ns) noexcept { now_ += delta_ns; }
    void SetNow(MonoTimeNs t) noexcept { now_ = t; }
    void StepEveryRead(MonoTimeNs step_ns) noexcept { step_ = step_ns; }

private:
    mutable MonoTimeNs now_;
    MonoTimeNs step_ = 0;
};

}  // namespace kds::sched
