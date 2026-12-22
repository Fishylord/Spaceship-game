#include "engine/shaders.h"
#include "base/files.h"

#include <slang.h>
#include <slang-com-ptr.h>
#include <regex>

namespace ssg {

struct Shaders::Impl {
    Slang::ComPtr<slang::IGlobalSession> global;
    std::mutex compiling;  // Slang's shared part may only be used by one thread at a time
};

Shaders::Shaders(Gpu& gpu, Access& access) : gpu_(gpu), access_(access), impl_(std::make_unique<Impl>()) {
    if (SLANG_FAILED(slang::createGlobalSession(impl_->global.writeRef()))) throw std::runtime_error("the Slang shader compiler did not start");
}
Shaders::~Shaders() { access_.jobs.wait_low(); }

Shaders::Compiled Shaders::compile(const std::string& file) {
    std::scoped_lock lock(impl_->compiling);
    const double start = seconds_since_start();
    Compiled out;
    const fs::path folder = project_root() / "shaders", path = folder / file;
    auto complain = [&](slang::IBlob* diagnostics, const char* otherwise) {
        const std::string text = diagnostics ? std::string(static_cast<const char*>(diagnostics->getBufferPointer()), diagnostics->getBufferSize()) : otherwise;
        ShaderError e{"shaders/" + file, text, 0};
        std::smatch m;
        if (std::regex_search(text, m, std::regex(R"(([\w\-]+\.slang)[\(:](\d+))"))) { e.file = "shaders/" + m[1].str(); e.line = std::stoi(m[2]); }
        else if (std::regex_search(text, m, std::regex(R"(:(\d+):\d+)"))) e.line = std::stoi(m[1]);
        out.errors.push_back(std::move(e));
        return std::move(out);
    };
    const auto text = read_text(path);
    if (!text) return complain(nullptr, "the file cannot be read");

    slang::TargetDesc target;
    target.format = SLANG_DXIL;
    target.profile = impl_->global->findProfile("sm_6_6");
    const std::string search = folder.string();
    const char* searches[] = {search.c_str()};
    slang::SessionDesc desc;
    desc.targets = &target;
    desc.targetCount = 1;
    desc.searchPaths = searches;
    desc.searchPathCount = 1;
    desc.defaultMatrixLayoutMode = SLANG_MATRIX_LAYOUT_ROW_MAJOR;
    Slang::ComPtr<slang::ISession> session;  // a new one each time, so it reads imported files again
    if (SLANG_FAILED(impl_->global->createSession(desc, session.writeRef()))) return complain(nullptr, "no Slang session");

    Slang::ComPtr<slang::IBlob> notes;
    slang::IModule* module = session->loadModuleFromSourceString(path.stem().string().c_str(), path.string().c_str(), text->c_str(), notes.writeRef());
    if (!module) return complain(notes, "unknown error");
    for (const bool vertex : {true, false}) {
        Slang::ComPtr<slang::IEntryPoint> entry;
        Slang::ComPtr<slang::IBlob> n;
        if (SLANG_FAILED(module->findAndCheckEntryPoint(vertex ? "vs_main" : "ps_main", vertex ? SLANG_STAGE_VERTEX : SLANG_STAGE_FRAGMENT, entry.writeRef(), n.writeRef())))
            return complain(n, vertex ? "there is no function vs_main" : "there is no function ps_main");
        slang::IComponentType* parts[] = {module, entry};
        Slang::ComPtr<slang::IComponentType> whole, linked;
        if (SLANG_FAILED(session->createCompositeComponentType(parts, 2, whole.writeRef(), n.writeRef()))) return complain(n, "cannot be put together");
        if (SLANG_FAILED(whole->link(linked.writeRef(), n.writeRef()))) return complain(n, "cannot be linked");
        Slang::ComPtr<slang::IBlob> code;
        if (SLANG_FAILED(linked->getEntryPointCode(0, 0, code.writeRef(), n.writeRef()))) return complain(n, "no code came out");
        const auto* bytes = static_cast<const u8*>(code->getBufferPointer());
        (vertex ? out.vs : out.ps).assign(bytes, bytes + code->getBufferSize());
    }
    out.ms = (seconds_since_start() - start) * 1000;
    return out;
}

void Shaders::add(Program p) {
    Compiled c = compile(p.file);
    if (!c.errors.empty()) throw std::runtime_error(std::format("{}:{}: {}", c.errors[0].file, c.errors[0].line, c.errors[0].message));
    Entry& e = programs_[p.name];
    e.program = std::move(p);
    if (std::ranges::find(files_, e.program.file) == files_.end()) files_.push_back(e.program.file);
    std::map<std::string, Compiled> one;
    one.emplace(e.program.file, std::move(c));
    take(std::move(one));
}

void Shaders::take(std::map<std::string, Compiled> fresh) {
    for (auto& [name, e] : programs_) {
        const auto it = fresh.find(e.program.file);
        if (it == fresh.end() || !it->second.errors.empty() || (it->second.vs == e.code.vs && it->second.ps == e.code.ps)) continue;
        e.code = it->second;
        nvrhi::ShaderDesc v, p;
        v.shaderType = nvrhi::ShaderType::Vertex;
        v.entryName = "vs_main";
        v.debugName = name + "_vs";
        p.shaderType = nvrhi::ShaderType::Pixel;
        p.entryName = "ps_main";
        p.debugName = name + "_ps";
        e.vs = gpu_.device()->createShader(v, e.code.vs.data(), e.code.vs.size());
        e.ps = gpu_.device()->createShader(p, e.code.ps.data(), e.code.ps.size());
        e.pipeline = nullptr;  // made again when next used; the card keeps the old one until it is done with it
    }
}

nvrhi::IGraphicsPipeline* Shaders::pipeline(const std::string& name, nvrhi::IFramebuffer* target) {
    Entry& e = programs_.at(name);
    if (!e.pipeline || e.pipeline->getFramebufferInfo() != target->getFramebufferInfo()) {
        nvrhi::GraphicsPipelineDesc d;
        d.VS = e.vs;
        d.PS = e.ps;
        d.renderState.rasterState.cullMode = nvrhi::RasterCullMode::None;
        d.renderState.depthStencilState.depthTestEnable = false;
        d.renderState.depthStencilState.depthWriteEnable = false;
        e.program.setup(d, gpu_.device(), e.vs);
        e.pipeline = gpu_.device()->createGraphicsPipeline(d, target->getFramebufferInfo());
    }
    return e.pipeline;
}

void Shaders::files_changed() {
    {
        std::scoped_lock lock(mutex_);
        if (running_) { again_ = true; return; }
        running_ = true;
    }
    access_.jobs.run_low([this] {
        for (;;) {
            std::map<std::string, Compiled> fresh;
            for (const auto& f : files_) fresh.emplace(f, compile(f));
            std::scoped_lock lock(mutex_);
            ready_ = std::move(fresh);
            if (!again_) { running_ = false; return; }
            again_ = false;
        }
    });
}

void Shaders::swap_if_ready() {
    std::optional<std::map<std::string, Compiled>> fresh;
    {
        std::scoped_lock lock(mutex_);
        fresh.swap(ready_);
    }
    if (!fresh) return;
    problems_.clear();
    double ms = 0;
    for (const auto& [file, c] : *fresh) {
        ms += c.ms;
        for (const auto& e : c.errors) {
            problems_.push_back(e);
            log_error("shader {}:{}: {}", e.file, e.line, e.message);
            access_.emit_from_outside("render.shader_failed", "", {{"file", e.file}, {"line", e.line}, {"message", e.message}});
        }
    }
    if (problems_.empty()) access_.emit_from_outside("asset.reloaded", "", {{"path", "shaders"}, {"ms", std::round(ms)}});
    take(std::move(*fresh));
}

std::vector<ShaderError> Shaders::reload_now() {
    std::map<std::string, Compiled> fresh;
    for (const auto& f : files_) fresh.emplace(f, compile(f));
    {
        std::scoped_lock lock(mutex_);
        ready_ = std::move(fresh);
    }
    swap_if_ready();
    return problems_;
}

Json Shaders::list() const {
    Json out = Json::array();
    for (const auto& [name, e] : programs_) out.push_back({{"name", name}, {"file", "shaders/" + e.program.file}, {"bytes", e.code.vs.size() + e.code.ps.size()}, {"hash", hex(hash_bytes(e.code.ps.data(), e.code.ps.size()))}});
    return out;
}

}  // namespace ssg
