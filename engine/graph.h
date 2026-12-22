// One frame's drawing as a list of passes. Each says what it reads and writes; passes nobody needs are skipped.
// Every pass gets a named marker (for crash reports and PIX) and a timer.
#pragma once
#include "engine/gpu.h"

namespace ssg {

using Tex = u32;

class Graph {
public:
    explicit Graph(Gpu& gpu);

    struct Pass {
        std::string name;
        std::vector<Tex> reads, writes;
        std::function<void(nvrhi::ICommandList*)> draw;
        bool keep{};  // has an effect the graph cannot see
    };

    void begin();
    Tex import(std::string name, nvrhi::ITexture* texture);            // from outside; what is written to it is always needed
    Tex create(std::string name, u32 width, u32 height, nvrhi::Format format, u32 samples = 1);
    void add(Pass pass);
    void run(nvrhi::ICommandList* cmd, bool timed);

    nvrhi::ITexture* texture(Tex t) const { return items_[t].texture; }
    const nvrhi::TextureDesc& desc(Tex t) const { return items_[t].desc; }
    nvrhi::IFramebuffer* framebuffer(Tex colour, std::optional<Tex> depth = {});
    nvrhi::IFramebuffer* framebuffer(std::span<const Tex> colours);

    void collect_times();                                              // reads timers the card has finished
    Json times() const;                                                // per pass: last, median and 95th percentile
    Json list() const { return last_run_; }                            // passes, reads, writes, skipped
    Json pools() const;                                                // memory of textures the graph owns

    // Which passes must run: those that keep, write to something outside, or feed a pass that runs.
    static std::vector<bool> needed(const std::vector<Pass>& passes, const std::vector<bool>& outside);

private:
    struct Item { std::string name; nvrhi::TextureHandle texture; bool outside{}; nvrhi::TextureDesc desc; };
    struct Pooled { nvrhi::TextureHandle texture; u64 bytes{}; bool used{}; u32 idle{}; };
    struct Timer { nvrhi::TimerQueryHandle query; std::string pass; bool waiting{}; };

    Gpu& gpu_;
    std::vector<Item> items_;
    std::vector<Pass> passes_;
    std::vector<Pooled> pool_;
    std::map<std::pair<nvrhi::ITexture*, nvrhi::ITexture*>, nvrhi::FramebufferHandle> framebuffers_;
    std::map<std::vector<nvrhi::ITexture*>, nvrhi::FramebufferHandle> groups_;
    std::vector<Timer> timers_;
    std::map<std::string, std::deque<float>> history_;
    Json last_run_;
};

}  // namespace ssg
