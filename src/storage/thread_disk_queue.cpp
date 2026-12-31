#include "kds/storage/thread_disk_queue.hpp"

#include <utility>

#include "kds/wal/stamp_audit.hpp"

namespace kds::storage {

void ThreadDiskQueue::Start(unsigned threads, const sched::WakeRegistry* wake) {
    std::lock_guard lock(mu_);
    if (!threads_.empty()) return;
    stopping_ = false;
    wake_ = wake;
    hint_threads_ = threads == 0 ? 0 : threads - 1;
    threads_.reserve(threads);
    for (unsigned i = 0; i < threads; ++i) threads_.emplace_back([this] { Run(); });
    threaded_.store(!threads_.empty(), std::memory_order_relaxed);
}

void ThreadDiskQueue::Stop() noexcept {
    std::vector<std::thread> joining;
    {
        std::lock_guard lock(mu_);
        if (threads_.empty()) return;
        stopping_ = true;
        threaded_.store(false, std::memory_order_relaxed);
        joining.swap(threads_);
    }
    cv_.notify_all();
    for (std::thread& t : joining) t.join();
    // Nothing reads these now. Done, so no asker waits for a read that will
    // not be made; no wake, because the reactors are on their way out and a
    // parked statement is re-polled when its reactor next turns.
    std::lock_guard lock(mu_);
    for (const auto& request : queue_) Finish(*request);
    for (const auto& request : hints_) Finish(*request);
    queue_.clear();
    hints_.clear();
    wake_ = nullptr;
}

sched::DiskQueue::Ticket ThreadDiskQueue::SubmitWarm(PageId page_id, std::uint32_t core) {
    std::shared_ptr<Request> request;
    {
        std::lock_guard lock(mu_);
        if (!threads_.empty() && !stopping_) {
            request = std::make_shared<Request>();
            request->page_id = page_id;
            request->core = core;
            queue_.push_back(request);
        }
    }
    if (request == nullptr) {
        // No thread: the read is made where it was asked for.
        device_.WarmPage(page_id);
        return Ticket();
    }
    submitted_.fetch_add(1, std::memory_order_relaxed);
    cv_.notify_one();
    return Ticket(std::move(request));
}

std::shared_ptr<sched::DiskQueue::Request> ThreadDiskQueue::EnqueueHint(PageId page_id,
                                                                         std::uint32_t core) {
    auto request = std::make_shared<Request>();
    request->page_id = page_id;
    request->core = core;
    request->hint = true;
    {
        std::lock_guard lock(mu_);
        if (threads_.empty() || stopping_ || hint_threads_ == 0) return nullptr;
        hints_.push_back(request);
    }
    submitted_.fetch_add(1, std::memory_order_relaxed);
    cv_.notify_one();
    return request;
}

void ThreadDiskQueue::Run() {
    wal::DeclareOffReactorThread();  // KG-534: this thread appends no record naming a page
    for (;;) {
        std::shared_ptr<Request> request;
        {
            std::unique_lock lock(mu_);
            // A hint that may not start wakes nobody later: the thread that
            // ends one looks here again itself.
            cv_.wait(lock, [this] { return stopping_ || !queue_.empty() || HintMayStart(); });
            if (stopping_) return;
            std::deque<std::shared_ptr<Request>>& from = queue_.empty() ? hints_ : queue_;
            request = std::move(from.front());
            from.pop_front();
            if (request->hint) ++hints_running_;
        }
        device_.WarmPage(request->page_id);
        completed_.fetch_add(1, std::memory_order_relaxed);
        // Published, then woken (AR0-6-R1): the asker's reactor reads `done`.
        Finish(*request);
        if (wake_ != nullptr) wake_->Wake(request->core);
        if (request->hint) {
            std::lock_guard lock(mu_);
            --hints_running_;
        }
    }
}

}  // namespace kds::storage
