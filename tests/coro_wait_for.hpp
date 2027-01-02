#pragma once

#include <functional>

#include "kds/sched/coro.hpp"

// `co_await WaitFor{&flag}` - parks until `flag` is true, for a test that
// ends a wait by setting a bool on its own thread. The production protocol,
// `WaitUntil`, over a predicate that reads the flag; the awaitable, and so
// the predicate, lives in the coroutine's frame while it is parked.

namespace kds::sched {

struct WaitFor {
    std::function<bool()> pred;

    explicit WaitFor(const bool* flag) : pred([flag] { return *flag; }) {}

    bool await_ready() const { return pred(); }

    template <typename P>
    void await_suspend(std::coroutine_handle<P> h) const noexcept {
        h.promise().wait_pred = &pred;
    }

    void await_resume() const noexcept {}
};

}  // namespace kds::sched
