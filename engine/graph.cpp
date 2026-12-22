#include "engine/graph.h"

namespace ssg {

Graph::Graph(Gpu& gpu) : gpu_(gpu) {}

void Graph::begin() {
    items_.clear();
    passes_.clear();
    framebuffers_.clear();
    groups_.clear();
    std::erase_if(pool_, [](const Pooled& p) { return p.idle > 120; });  // two seconds without use
    for (auto& p : pool_) { p.idle = p.used ? 0 : p.idle + 1; p.used = false; }
}

Tex Graph::import(std::string name, nvrhi::ITexture* texture) {
    items_.push_back({std::move(name), texture, true, texture->getDesc()});
    return Tex(items_.size() - 1);
}

Tex Graph::create(std::string name, u32 width, u32 height, nvrhi::Format format, u32 samples) {
    nvrhi::TextureDesc d;
    d.width = width;
    d.height = height;
    d.format = format;
    d.debugName = name;
    d.isRenderTarget = true;
    d.sampleCount = samples;
    if (samples > 1) d.dimension = nvrhi::TextureDimension::Texture2DMS;
    const bool depth = format == nvrhi::Format::D32;
    if (depth) d.setClearValue(nvrhi::Color(0));
    d.isTypeless = depth;  // so that shaders can read it
    d.initialState = depth ? nvrhi::ResourceStates::DepthWrite : nvrhi::ResourceStates::RenderTarget;
    d.keepInitialState = true;
    items_.push_back({std::move(name), nullptr, false, d});
    return Tex(items_.size() - 1);
}

void Graph::add(Pass pass) { passes_.push_back(std::move(pass)); }

nvrhi::IFramebuffer* Graph::framebuffer(Tex colour, std::optional<Tex> depth) {
    nvrhi::ITexture* z = depth ? items_[*depth].texture.Get() : nullptr;
    auto& f = framebuffers_[{items_[colour].texture.Get(), z}];
    if (!f) {
        nvrhi::FramebufferDesc d;
        d.addColorAttachment(items_[colour].texture);
        if (z) d.setDepthAttachment(z);
        f = gpu_.device()->createFramebuffer(d);
    }
    return f;
}

nvrhi::IFramebuffer* Graph::framebuffer(std::span<const Tex> colours) {
    std::vector<nvrhi::ITexture*> key;
    for (const Tex t : colours) key.push_back(items_[t].texture.Get());
    auto& f = groups_[key];
    if (!f) {
        nvrhi::FramebufferDesc d;
        for (nvrhi::ITexture* t : key) d.addColorAttachment(t);
        f = gpu_.device()->createFramebuffer(d);
    }
    return f;
}

std::vector<bool> Graph::needed(const std::vector<Pass>& passes, const std::vector<bool>& outside) {
    std::vector<bool> wanted = outside, runs(passes.size());
    for (size_t i = passes.size(); i-- > 0;) {
        runs[i] = passes[i].keep || std::ranges::any_of(passes[i].writes, [&](Tex t) { return wanted[t]; });
        if (runs[i]) for (const Tex t : passes[i].reads) wanted[t] = true;
    }
    return runs;
}

void Graph::run(nvrhi::ICommandList* cmd, bool timed) {
    std::vector<bool> outside;
    for (const auto& item : items_) outside.push_back(item.outside);
    const auto runs = needed(passes_, outside);
    last_run_ = Json::array();
    for (size_t i = 0; i < passes_.size(); ++i) {
        Pass& p = passes_[i];
        auto names = [&](const std::vector<Tex>& list) { Json j = Json::array(); for (const Tex t : list) j.push_back(items_[t].name); return j; };
        last_run_.push_back({{"pass", p.name}, {"reads", names(p.reads)}, {"writes", names(p.writes)}, {"skipped", !runs[i]}});
        if (!runs[i]) continue;
        for (const Tex t : p.writes) {
            Item& item = items_[t];
            if (item.texture) continue;
            for (auto& q : pool_) {
                const auto& d = q.texture->getDesc();
                if (!q.used && d.width == item.desc.width && d.height == item.desc.height && d.format == item.desc.format && d.sampleCount == item.desc.sampleCount) { q.used = true; item.texture = q.texture; break; }
            }
            if (item.texture) continue;
            item.texture = gpu_.device()->createTexture(item.desc);
            pool_.push_back({item.texture, gpu_.device()->getTextureMemoryRequirements(item.texture).size, true, 0});
        }
        Timer* timer = nullptr;
        if (timed) {
            for (auto& t : timers_) if (!t.waiting) { timer = &t; break; }
            if (!timer && timers_.size() < 256) { timers_.push_back({gpu_.device()->createTimerQuery(), {}, false}); timer = &timers_.back(); }
        }
        cmd->beginMarker(p.name.c_str());
        if (timer) { timer->pass = p.name; timer->waiting = true; cmd->beginTimerQuery(timer->query); }
        p.draw(cmd);
        if (timer) cmd->endTimerQuery(timer->query);
        cmd->endMarker();
    }
}

void Graph::collect_times() {
    for (auto& t : timers_) {
        if (!t.waiting || !gpu_.device()->pollTimerQuery(t.query)) continue;
        auto& h = history_[t.pass];
        h.push_back(gpu_.device()->getTimerQueryTime(t.query) * 1000);
        if (h.size() > 600) h.pop_front();
        gpu_.device()->resetTimerQuery(t.query);
        t.waiting = false;
    }
}

Json Graph::times() const {
    Json out = Json::object();
    double total = 0;
    auto round = [](double v) { return std::round(v * 1000) / 1000; };
    for (const auto& [name, h] : history_) {
        if (h.empty()) continue;
        std::vector<float> s(h.begin(), h.end());
        std::ranges::sort(s);
        out[name] = {{"last_ms", round(h.back())}, {"median_ms", round(s[s.size() / 2])}, {"p95_ms", round(s[s.size() * 95 / 100])}};
        total += s[s.size() / 2];
    }
    out["total"] = {{"median_ms", round(total)}};
    return out;
}

Json Graph::pools() const {
    u64 bytes = 0;
    for (const auto& p : pool_) bytes += p.bytes;
    return {{"render_targets_mb", std::round(double(bytes) / double(1 << 20) * 10) / 10}, {"render_targets", pool_.size()}};
}

}  // namespace ssg
