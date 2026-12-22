#include "base/jobs.h"

#include <TaskScheduler.h>
#include <xmmintrin.h>
#include <pmmintrin.h>

namespace ssg {
namespace {

enki::TaskPriority enki_priority(Priority p) {
    return p == Priority::High ? enki::TASK_PRIORITY_HIGH : p == Priority::Normal ? enki::TASK_PRIORITY_MED : enki::TASK_PRIORITY_LOW;
}

struct LowTask : enki::ITaskSet {
    std::function<void()> fn;
    LowTask() { m_Priority = enki::TASK_PRIORITY_LOW; }
    void ExecuteRange(enki::TaskSetPartition, uint32_t) override { fn(); }
};

}  // namespace

struct Jobs::Impl {
    enki::TaskScheduler scheduler;
    std::mutex mutex;
    std::vector<std::unique_ptr<LowTask>> low;
};

// Every thread that runs simulation work must round and treat tiny numbers the same way.
static void set_float_mode() {
    _MM_SET_FLUSH_ZERO_MODE(_MM_FLUSH_ZERO_OFF);
    _MM_SET_DENORMALS_ZERO_MODE(_MM_DENORMALS_ZERO_OFF);
    _MM_SET_ROUNDING_MODE(_MM_ROUND_NEAREST);
}

Jobs::Jobs(u32 workers) : impl_(std::make_unique<Impl>()), workers_(workers) {
    enki::TaskSchedulerConfig config;
    config.numTaskThreadsToCreate = workers;
    config.numExternalTaskThreads = 4;  // sim, render, and two spare
    config.profilerCallbacks.threadStart = [](uint32_t) { set_float_mode(); };
    impl_->scheduler.Initialize(config);
    set_float_mode();
}
Jobs::~Jobs() { wait_low(); impl_->scheduler.WaitforAllAndShutdown(); }

void Jobs::register_thread() {
    if (!impl_->scheduler.RegisterExternalTaskThread()) throw std::runtime_error("too many threads registered with the job pool");
    set_float_mode();
}
void Jobs::unregister_thread() { impl_->scheduler.DeRegisterExternalTaskThread(); }

void Jobs::for_chunks(u32 count, u32 chunk, Priority priority, const std::function<void(u32, u32, u32)>& fn) {
    const u32 chunks = (count + chunk - 1) / chunk;
    if (chunks <= 1) {
        if (count) fn(0, 0, count);
        return;
    }
    enki::TaskSet task(chunks, [&](enki::TaskSetPartition range, uint32_t) {
        for (u32 i = range.start; i < range.end; ++i) fn(i, i * chunk, std::min(count, (i + 1) * chunk));
    });
    task.m_Priority = enki_priority(priority);
    impl_->scheduler.AddTaskSetToPipe(&task);
    impl_->scheduler.WaitforTask(&task, enki_priority(priority));  // helps with work of this priority or higher only
}

void Jobs::run_low(std::function<void()> fn) {
    std::scoped_lock lock(impl_->mutex);
    const bool outsider = impl_->scheduler.GetThreadNum() == enki::NO_THREAD_NUM;  // such as the file watcher's thread
    if (outsider) register_thread();
    std::erase_if(impl_->low, [](const auto& t) { return t->GetIsComplete(); });
    auto task = std::make_unique<LowTask>();
    task->fn = std::move(fn);
    impl_->scheduler.AddTaskSetToPipe(task.get());
    impl_->low.push_back(std::move(task));
    if (outsider) unregister_thread();
}

void Jobs::wait_low() {
    std::scoped_lock lock(impl_->mutex);
    for (auto& t : impl_->low) impl_->scheduler.WaitforTask(t.get());
    impl_->low.clear();
}

}  // namespace ssg
