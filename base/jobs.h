// One worker pool for everything. High: simulation. Normal: rendering. Low: loading and compiling.
#pragma once
#include "base/base.h"

namespace ssg {

enum class Priority : u8 { High, Normal, Low };

class Jobs {
public:
    explicit Jobs(u32 workers = 12);
    ~Jobs();
    Jobs(const Jobs&) = delete;

    u32 workers() const { return workers_; }
    // Call once on any thread of our own (sim, render) before it starts or waits for jobs.
    void register_thread();
    void unregister_thread();

    // Splits [0, count) into fixed chunks, so the split never depends on the number of workers.
    void for_chunks(u32 count, u32 chunk, Priority priority, const std::function<void(u32 index, u32 begin, u32 end)>& fn);

    // Each chunk fills its own list; the lists are joined in chunk order, so the result is always the same.
    template <class T, class Fn>
    std::vector<T> collect(u32 count, u32 chunk, Priority priority, Fn&& fn) {
        std::vector<std::vector<T>> parts((count + chunk - 1) / chunk);
        for_chunks(count, chunk, priority, [&](u32 i, u32 begin, u32 end) { fn(begin, end, parts[i]); });
        std::vector<T> all;
        for (auto& p : parts) all.insert(all.end(), std::make_move_iterator(p.begin()), std::make_move_iterator(p.end()));
        return all;
    }

    void run_low(std::function<void()> fn);  // starts it and returns at once
    void wait_low();                         // waits until every such job is done

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
    u32 workers_;
};

}  // namespace ssg
