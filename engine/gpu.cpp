#include "engine/gpu.h"
#include "base/files.h"

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <directx/d3d12.h>
#include <directx/d3d12sdklayers.h>
#include <dxgi1_6.h>
#include <nvrhi/d3d12.h>
#include <nvrhi/validation.h>

namespace ssg {
namespace {

constexpr u32 kBuffers = 3, kFramesInFlight = 2;
constexpr nvrhi::Format kFormat = nvrhi::Format::RGBA8_UNORM;

void must(HRESULT hr, const char* what) {
    if (FAILED(hr)) throw std::runtime_error(std::format("{} failed (0x{:08X})", what, u32(hr)));
}
std::string narrow(const wchar_t* w) {
    if (!w) return "";
    std::string s(size_t(WideCharToMultiByte(CP_UTF8, 0, w, -1, nullptr, 0, nullptr, nullptr)), 0);
    WideCharToMultiByte(CP_UTF8, 0, w, -1, s.data(), int(s.size()), nullptr, nullptr);
    s.resize(s.size() - 1);
    return s;
}

struct Messages final : nvrhi::IMessageCallback {
    std::shared_ptr<std::atomic<u32>> errors;
    void message(nvrhi::MessageSeverity severity, const char* text) override {
        if (severity >= nvrhi::MessageSeverity::Error) { ++*errors; log_error("NVRHI: {}", text); }
        else if (severity == nvrhi::MessageSeverity::Warning) log_warn("NVRHI: {}", text);
    }
};

void CALLBACK on_d3d_message(D3D12_MESSAGE_CATEGORY, D3D12_MESSAGE_SEVERITY severity, D3D12_MESSAGE_ID id, LPCSTR text, void* context) {
    if (severity > D3D12_MESSAGE_SEVERITY_WARNING) return;
    const bool bad = severity <= D3D12_MESSAGE_SEVERITY_ERROR;
    if (bad) ++*static_cast<std::atomic<u32>*>(context);
    log_line(bad ? LogLevel::Error : LogLevel::Warn, std::format("D3D12 {}: {}", int(id), text));
}

const char* op_name(D3D12_AUTO_BREADCRUMB_OP op) {
    switch (op) {
        case D3D12_AUTO_BREADCRUMB_OP_SETMARKER: return "marker";
        case D3D12_AUTO_BREADCRUMB_OP_BEGINEVENT: return "begin";
        case D3D12_AUTO_BREADCRUMB_OP_ENDEVENT: return "end";
        case D3D12_AUTO_BREADCRUMB_OP_DRAWINSTANCED: return "draw";
        case D3D12_AUTO_BREADCRUMB_OP_DRAWINDEXEDINSTANCED: return "draw_indexed";
        case D3D12_AUTO_BREADCRUMB_OP_DISPATCH: return "dispatch";
        case D3D12_AUTO_BREADCRUMB_OP_DISPATCHRAYS: return "rays";
        case D3D12_AUTO_BREADCRUMB_OP_DISPATCHMESH: return "mesh";
        case D3D12_AUTO_BREADCRUMB_OP_COPYTEXTUREREGION: return "copy_texture";
        case D3D12_AUTO_BREADCRUMB_OP_COPYBUFFERREGION: return "copy_buffer";
        case D3D12_AUTO_BREADCRUMB_OP_RESOURCEBARRIER: return "barrier";
        case D3D12_AUTO_BREADCRUMB_OP_PRESENT: return "present";
        case D3D12_AUTO_BREADCRUMB_OP_CLEARRENDERTARGETVIEW: return "clear";
        default: return "other";
    }
}

}  // namespace

struct Gpu::Impl {
    nvrhi::RefCountPtr<IDXGIFactory6> factory;
    nvrhi::RefCountPtr<IDXGIAdapter3> adapter;
    nvrhi::RefCountPtr<ID3D12Device> device;
    nvrhi::RefCountPtr<ID3D12CommandQueue> queue;
    nvrhi::RefCountPtr<IDXGISwapChain3> swapchain;
    HANDLE ready{};
    std::vector<nvrhi::TextureHandle> backbuffers;
    std::array<nvrhi::EventQueryHandle, kFramesInFlight> in_flight;
    std::array<bool, kFramesInFlight> started{};
    u64 frame = 0;
    Messages messages;
    bool tearing = false;
};

Gpu::Gpu(Access& access, GpuOptions options) : access_(access), options_(options), impl_(std::make_unique<Impl>()) {
    auto& g = *impl_;
    g.messages.errors = errors;
    bool layer = false;
    if (options_.checks) {
        nvrhi::RefCountPtr<ID3D12Debug> debug;
        layer = SUCCEEDED(D3D12GetDebugInterface(IID_PPV_ARGS(&debug)));
        if (layer) debug->EnableDebugLayer();
        // Windows insists on its own optional feature, even though the layer's file sits beside this program.
        else log_warn("Direct3D's own checks are off: add the Windows optional feature 'Graphics Tools' to use them. NVRHI's checks are on.");
    }
    // Notes left by the card's work, so a failure can be traced to a pass.
    nvrhi::RefCountPtr<ID3D12DeviceRemovedExtendedDataSettings1> dred;
    if (SUCCEEDED(D3D12GetDebugInterface(IID_PPV_ARGS(&dred)))) {
        dred->SetAutoBreadcrumbsEnablement(D3D12_DRED_ENABLEMENT_FORCED_ON);
        dred->SetBreadcrumbContextEnablement(D3D12_DRED_ENABLEMENT_FORCED_ON);
        dred->SetPageFaultEnablement(D3D12_DRED_ENABLEMENT_FORCED_ON);
    }

    must(CreateDXGIFactory2(0, IID_PPV_ARGS(&g.factory)), "CreateDXGIFactory2");
    // The PC may also have a small graphics chip inside the processor: take the fastest card.
    for (UINT i = 0;; ++i) {
        nvrhi::RefCountPtr<IDXGIAdapter3> a;
        if (FAILED(g.factory->EnumAdapterByGpuPreference(i, DXGI_GPU_PREFERENCE_HIGH_PERFORMANCE, IID_PPV_ARGS(&a)))) throw std::runtime_error("no graphics card supports Direct3D 12.2");
        if (SUCCEEDED(D3D12CreateDevice(a, D3D_FEATURE_LEVEL_12_2, IID_PPV_ARGS(&g.device)))) { g.adapter = a; break; }
    }
    DXGI_ADAPTER_DESC2 desc{};
    g.adapter->GetDesc2(&desc);
    LARGE_INTEGER driver{};
    g.adapter->CheckInterfaceSupport(__uuidof(IDXGIDevice), &driver);
    D3D12_FEATURE_DATA_D3D12_OPTIONS5 rays{};
    D3D12_FEATURE_DATA_D3D12_OPTIONS7 mesh{};
    D3D12_FEATURE_DATA_SHADER_MODEL model{D3D_SHADER_MODEL_6_8};
    g.device->CheckFeatureSupport(D3D12_FEATURE_D3D12_OPTIONS5, &rays, sizeof rays);
    g.device->CheckFeatureSupport(D3D12_FEATURE_D3D12_OPTIONS7, &mesh, sizeof mesh);
    g.device->CheckFeatureSupport(D3D12_FEATURE_SHADER_MODEL, &model, sizeof model);
    D3D12_FEATURE_DATA_DUMP_FILE dumps{};
    g.device->CheckFeatureSupport(D3D12_FEATURE_DUMP_FILE, &dumps, sizeof dumps);
    adapter_ = {{"name", narrow(desc.Description)}, {"api", "Direct3D 12"}, {"memory_gb", std::round(double(desc.DedicatedVideoMemory) / double(1 << 30) * 10) / 10},
                {"driver", std::format("{}.{}.{}.{}", HIWORD(driver.HighPart), LOWORD(driver.HighPart), HIWORD(driver.LowPart), LOWORD(driver.LowPart))},
                {"shader_model", std::format("{}.{}", int(model.HighestShaderModel) >> 4, int(model.HighestShaderModel) & 15)},
                {"ray_tracing_tier", int(rays.RaytracingTier) / 10.0}, {"mesh_shaders", mesh.MeshShaderTier != D3D12_MESH_SHADER_TIER_NOT_SUPPORTED}, {"dump_files", {{"windows", bool(dumps.SupportedByOS)}, {"driver_tier", int(dumps.DumpFileDriverTier)}}}, {"checks", {{"nvrhi", options_.checks}, {"direct3d", layer}}}};

    if (options_.checks) {
        nvrhi::RefCountPtr<ID3D12InfoQueue1> info;
        if (SUCCEEDED(g.device->QueryInterface(IID_PPV_ARGS(&info)))) {
            DWORD cookie = 0;
            info->RegisterMessageCallback(on_d3d_message, D3D12_MESSAGE_CALLBACK_FLAG_NONE, errors.get(), &cookie);
        }
    }
    D3D12_COMMAND_QUEUE_DESC q{};
    q.Type = D3D12_COMMAND_LIST_TYPE_DIRECT;
    must(g.device->CreateCommandQueue(&q, IID_PPV_ARGS(&g.queue)), "CreateCommandQueue");
    g.queue->SetName(L"graphics");

    nvrhi::d3d12::DeviceDesc d;
    d.errorCB = &g.messages;
    d.pDevice = g.device;
    d.pGraphicsCommandQueue = g.queue;
    d.maxTimerQueries = 1024;
    device_ = nvrhi::d3d12::createDevice(d);
    if (options_.checks) device_ = nvrhi::validation::createValidationLayer(device_);
    for (auto& e : g.in_flight) e = device_->createEventQuery();

    if (options_.window) {
        BOOL tearing = FALSE;
        g.tearing = SUCCEEDED(g.factory->CheckFeatureSupport(DXGI_FEATURE_PRESENT_ALLOW_TEARING, &tearing, sizeof tearing)) && tearing;
        DXGI_SWAP_CHAIN_DESC1 s{};
        s.Width = options_.width;
        s.Height = options_.height;
        s.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
        s.SampleDesc.Count = 1;
        s.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
        s.BufferCount = kBuffers;
        s.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
        s.Flags = DXGI_SWAP_CHAIN_FLAG_FRAME_LATENCY_WAITABLE_OBJECT | (g.tearing ? DXGI_SWAP_CHAIN_FLAG_ALLOW_TEARING : 0);
        nvrhi::RefCountPtr<IDXGISwapChain1> first;
        must(g.factory->CreateSwapChainForHwnd(g.queue, options_.window, &s, nullptr, nullptr, &first), "CreateSwapChainForHwnd");
        must(first->QueryInterface(IID_PPV_ARGS(&g.swapchain)), "IDXGISwapChain3");
        g.factory->MakeWindowAssociation(options_.window, DXGI_MWA_NO_ALT_ENTER);
        g.swapchain->SetMaximumFrameLatency(kFramesInFlight);
        g.ready = g.swapchain->GetFrameLatencyWaitableObject();
        make_backbuffers();
    }
    log_info("graphics: {}", adapter_.dump());
}

Gpu::~Gpu() {
    if (!lost_) device_->waitForIdle();
    impl_->backbuffers.clear();
    device_->runGarbageCollection();
    if (impl_->ready) CloseHandle(impl_->ready);
}

void Gpu::make_backbuffers() {
    auto& g = *impl_;
    for (u32 i = 0; i < kBuffers; ++i) {
        nvrhi::RefCountPtr<ID3D12Resource> r;
        must(g.swapchain->GetBuffer(i, IID_PPV_ARGS(&r)), "GetBuffer");
        nvrhi::TextureDesc t;
        t.width = options_.width;
        t.height = options_.height;
        t.format = kFormat;
        t.debugName = std::format("backbuffer_{}", i);
        t.isRenderTarget = true;
        t.initialState = nvrhi::ResourceStates::Present;
        t.keepInitialState = true;
        g.backbuffers.push_back(device_->createHandleForNativeTexture(nvrhi::ObjectTypes::D3D12_Resource, nvrhi::Object(r.Get()), t));
    }
}

void Gpu::resize(u32 width, u32 height) {
    if (!width || !height || (width == options_.width && height == options_.height) || lost_) return;
    options_.width = width;
    options_.height = height;
    if (!impl_->swapchain) return;
    device_->waitForIdle();
    let_go_of_screen();
    impl_->backbuffers.clear();
    device_->runGarbageCollection();
    DXGI_SWAP_CHAIN_DESC1 s{};
    impl_->swapchain->GetDesc1(&s);
    const HRESULT hr = impl_->swapchain->ResizeBuffers(kBuffers, width, height, s.Format, s.Flags);
    if (FAILED(hr)) { check_alive("resize"); must(hr, "ResizeBuffers"); }
    make_backbuffers();
}

nvrhi::ITexture* Gpu::begin_frame() {
    auto& g = *impl_;
    const u32 slot = u32(g.frame % kFramesInFlight);
    if (g.started[slot]) {
        device_->waitEventQuery(g.in_flight[slot]);
        device_->resetEventQuery(g.in_flight[slot]);
        g.started[slot] = false;
    }
    if (!g.swapchain) return nullptr;
    WaitForSingleObject(g.ready, 1000);
    return g.backbuffers[g.swapchain->GetCurrentBackBufferIndex()];
}

void Gpu::end_frame() {
    auto& g = *impl_;
    if (lost_) return;
    const u32 slot = u32(g.frame % kFramesInFlight);
    device_->setEventQuery(g.in_flight[slot], nvrhi::CommandQueue::Graphics);
    g.started[slot] = true;
    ++g.frame;
    if (g.swapchain) {
        const HRESULT hr = g.swapchain->Present(options_.vsync ? 1 : 0, !options_.vsync && g.tearing ? DXGI_PRESENT_ALLOW_TEARING : 0);
        if (FAILED(hr)) check_alive("present");
        else if (hr == DXGI_STATUS_OCCLUDED) Sleep(10);
    } else if (g.frame % 30 == 0) check_alive("frame");
    if (!lost_) device_->runGarbageCollection();
}

static bool run_or_fault(ID3D12Device* device, void (*fn)(void*), void* context) {  // no C++ objects allowed in here
    __try {
        fn(context);
        return true;
    } __except (FAILED(device->GetDeviceRemovedReason()) ? EXCEPTION_EXECUTE_HANDLER : EXCEPTION_CONTINUE_SEARCH) {
        return false;
    }
}

bool Gpu::guarded(std::string_view doing, void (*fn)(void*), void* context) {
    check_alive(doing);
    if (lost_) return false;
    if (!run_or_fault(impl_->device, fn, context)) check_alive(doing);
    return !lost_;
}

void Gpu::pretend_to_fail() {
    nvrhi::RefCountPtr<ID3D12Device5> d;
    if (SUCCEEDED(impl_->device->QueryInterface(IID_PPV_ARGS(&d)))) d->RemoveDevice();
}

void Gpu::check_alive(std::string_view doing) {
    const HRESULT reason = impl_->device->GetDeviceRemovedReason();
    if (SUCCEEDED(reason) || lost_) return;
    lost_ = true;
    const char* name = reason == DXGI_ERROR_DEVICE_HUNG ? "the card stopped on our commands" : reason == DXGI_ERROR_DEVICE_REMOVED ? "device removed" : reason == DXGI_ERROR_DEVICE_RESET ? "device reset"
                       : reason == DXGI_ERROR_DRIVER_INTERNAL_ERROR ? "driver error" : reason == DXGI_ERROR_INVALID_CALL ? "invalid call" : "unknown";
    Json report = {{"reason", name}, {"code", std::format("0x{:08X}", u32(reason))}, {"while", doing}, {"adapter", adapter_}, {"details", crash_details()}};
    nvrhi::RefCountPtr<ID3D12DeviceRemovedExtendedData1> dred;
    if (SUCCEEDED(impl_->device->QueryInterface(IID_PPV_ARGS(&dred)))) {
        D3D12_DRED_AUTO_BREADCRUMBS_OUTPUT1 crumbs{};
        Json lists = Json::array();
        if (SUCCEEDED(dred->GetAutoBreadcrumbsOutput1(&crumbs)))
            for (const auto* n = crumbs.pHeadAutoBreadcrumbNode; n && lists.size() < 16; n = n->pNext) {
                const u32 done = n->pLastBreadcrumbValue ? *n->pLastBreadcrumbValue : 0;
                if (done == n->BreadcrumbCount || !done) continue;  // finished, or never started
                std::map<u32, std::string> names;
                for (u32 i = 0; i < n->BreadcrumbContextsCount; ++i) names[n->pBreadcrumbContexts[i].BreadcrumbIndex] = narrow(n->pBreadcrumbContexts[i].pContextString);
                Json near_failure = Json::array();
                for (u32 i = done > 8 ? done - 8 : 0; i < std::min(n->BreadcrumbCount, done + 8); ++i) {
                    Json op = {{"op", op_name(n->pCommandHistory[i])}, {"done", i < done}};
                    if (names.contains(i)) op["name"] = names[i];
                    near_failure.push_back(std::move(op));
                }
                lists.push_back({{"done", done}, {"total", n->BreadcrumbCount}, {"around_the_failure", near_failure}});
            }
        report["unfinished_work"] = lists;
        D3D12_DRED_PAGE_FAULT_OUTPUT1 fault{};
        if (SUCCEEDED(dred->GetPageFaultAllocationOutput1(&fault)) && fault.PageFaultVA) {
            Json f = {{"address", std::format("0x{:X}", fault.PageFaultVA)}};
            auto collect = [](const D3D12_DRED_ALLOCATION_NODE1* n) { Json a = Json::array(); for (; n && a.size() < 8; n = n->pNext) a.push_back(n->ObjectNameA ? n->ObjectNameA : narrow(n->ObjectNameW)); return a; };
            f["live_there"] = collect(fault.pHeadExistingAllocationNode);
            f["freed_there"] = collect(fault.pHeadRecentFreedAllocationNode);
            report["page_fault"] = f;
        }
    }
    report["log"] = log_tail(20);
    const fs::path file = runs_dir("crash") / std::format("gpu_{:%Y%m%d_%H%M%S}.json", std::chrono::floor<std::chrono::seconds>(std::chrono::system_clock::now()));
    write_text(file, report.dump(2));
    log_error("graphics device lost: {}. Report: {}", name, shown_path(file));
    access_.publish("/render/crash/last", report);
    access_.emit_from_outside("render.device_lost", "", {{"reason", name}, {"file", shown_path(file)}});
}

Json Gpu::memory() const {
    DXGI_QUERY_VIDEO_MEMORY_INFO m{};
    impl_->adapter->QueryVideoMemoryInfo(0, DXGI_MEMORY_SEGMENT_GROUP_LOCAL, &m);
    auto mb = [](u64 b) { return std::round(double(b) / double(1 << 20) * 10) / 10; };
    return {{"used_mb", mb(m.CurrentUsage)}, {"windows_allows_mb", mb(m.Budget)}};
}

}  // namespace ssg
