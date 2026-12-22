// Compiles Slang files and keeps pipelines up to date while the game runs. A file with a mistake leaves the old picture in place.
#pragma once
#include "engine/gpu.h"

namespace ssg {

struct ShaderError {
    std::string file, message;
    int line{};
};

class Shaders {
public:
    Shaders(Gpu& gpu, Access& access);
    ~Shaders();
    Shaders(const Shaders&) = delete;

    struct Program {
        std::string name, file;                                       // file in shaders/, with functions vs_main and ps_main
        std::function<void(nvrhi::GraphicsPipelineDesc&, nvrhi::IDevice*, nvrhi::IShader* vs)> setup;
    };
    void add(Program p);                                              // compiles at once; throws if it cannot
    nvrhi::IGraphicsPipeline* pipeline(const std::string& name, nvrhi::IFramebuffer* target);

    void files_changed();                                             // any thread: compiles again in the background
    void swap_if_ready();                                             // window thread, between frames
    std::vector<ShaderError> reload_now();                            // window thread
    Json list() const;
    const std::vector<ShaderError>& problems() const { return problems_; }

private:
    struct Compiled { std::vector<u8> vs, ps; std::vector<ShaderError> errors; double ms{}; };
    struct Entry { Program program; Compiled code; nvrhi::ShaderHandle vs, ps; nvrhi::GraphicsPipelineHandle pipeline; };
    Compiled compile(const std::string& file);
    void take(std::map<std::string, Compiled> fresh);

    Gpu& gpu_;
    Access& access_;
    struct Impl;
    std::unique_ptr<Impl> impl_;
    std::map<std::string, Entry> programs_;
    std::vector<ShaderError> problems_;
    std::mutex mutex_;                                                // guards ready_ and running_
    std::optional<std::map<std::string, Compiled>> ready_;
    bool running_ = false, again_ = false;
    std::vector<std::string> files_;                                  // fixed after start
};

}  // namespace ssg
