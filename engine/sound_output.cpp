#include "engine/sound_output.h"
#include "base/files.h"

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
// clang-format: the property headers need windows.h first
#include <mmdeviceapi.h>
#include <audioclient.h>
#include <avrt.h>
#include <functiondiscoverykeys_devpkey.h>
#include <wrl/client.h>

namespace ssg {

using Microsoft::WRL::ComPtr;

SoundOutput::SoundOutput(Mixer& mixer, bool speakers) : mixer_(mixer) {
    thread_ = std::thread([this, speakers] {
        SetThreadDescription(GetCurrentThread(), L"sound");
        run(speakers);
    });
}
SoundOutput::~SoundOutput() { quit_ = true; thread_.join(); }

std::string SoundOutput::device() const { std::scoped_lock lock(mutex_); return device_; }

bool SoundOutput::record(double seconds) {
    if (taping_) return false;
    tape_.assign(size_t(seconds * kSoundRate) * 2, 0.f);
    tape_at_ = 0;
    taping_.store(1, std::memory_order_release);
    return true;
}
std::optional<std::vector<float>> SoundOutput::recorded() {
    if (taping_.load(std::memory_order_acquire) != 2) return std::nullopt;
    std::vector<float> out = std::move(tape_);
    taping_ = 0;
    return out;
}

void SoundOutput::fill(std::span<float> stereo) {
    const double start = seconds_since_start();
    mixer_.mix(stereo);
    const float ms = float((seconds_since_start() - start) * 1000) * (kSoundRate / 100.f) / float(std::max<size_t>(1, stereo.size() / 2));
    cost_ms = cost_ms + (ms - cost_ms) * 0.02f;
    if (ms > worst_ms) worst_ms = ms;
    if (taping_.load(std::memory_order_acquire) == 1) {
        const size_t n = std::min(stereo.size(), tape_.size() - tape_at_);
        std::copy_n(stereo.data(), n, tape_.data() + tape_at_);
        if ((tape_at_ += n) == tape_.size()) taping_.store(2, std::memory_order_release);
    }
}

void SoundOutput::run(bool speakers) {
    const HRESULT com = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    while (!quit_) {
        if (speakers && play_on_device()) continue;
        // By the clock: 10 ms every 10 ms. With speakers wanted but missing, look again after a second.
        { std::scoped_lock lock(mutex_); device_ = "none"; }
        std::array<float, kSoundRate / 100 * 2> block;
        double due = seconds_since_start();
        for (int i = 0; !quit_ && (!speakers || i < 100); ++i) {
            fill(block);
            due += 0.01;
            if (const double left = due - seconds_since_start(); left > 0) Sleep(DWORD(left * 1000)); else if (left < -0.5) due = seconds_since_start();
        }
    }
    if (SUCCEEDED(com)) CoUninitialize();
}

bool SoundOutput::play_on_device() {
    ComPtr<IMMDeviceEnumerator> all;
    ComPtr<IMMDevice> device;
    ComPtr<IAudioClient> client;
    ComPtr<IAudioRenderClient> render;
    if (FAILED(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL, IID_PPV_ARGS(&all)))) return false;
    if (FAILED(all->GetDefaultAudioEndpoint(eRender, eConsole, &device)) || FAILED(device->Activate(__uuidof(IAudioClient), CLSCTX_ALL, nullptr, &client))) return false;
    WAVEFORMATEX f{};
    f.wFormatTag = WAVE_FORMAT_IEEE_FLOAT;
    f.nChannels = 2;
    f.nSamplesPerSec = kSoundRate;
    f.wBitsPerSample = 32;
    f.nBlockAlign = 8;
    f.nAvgBytesPerSec = kSoundRate * 8;
    constexpr DWORD kFlags = AUDCLNT_STREAMFLAGS_EVENTCALLBACK | AUDCLNT_STREAMFLAGS_AUTOCONVERTPCM | AUDCLNT_STREAMFLAGS_SRC_DEFAULT_QUALITY;  // Windows adapts it to whatever the device wants
    if (const HRESULT r = client->Initialize(AUDCLNT_SHAREMODE_SHARED, kFlags, 300'000, 0, &f, nullptr); FAILED(r)) { log_warn("sound: the device refused, {:x}", u32(r)); return false; }
    const HANDLE ready = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    struct Close { HANDLE h; ~Close() { CloseHandle(h); } } close{ready};
    UINT32 size = 0;
    if (FAILED(client->SetEventHandle(ready)) || FAILED(client->GetBufferSize(&size)) || FAILED(client->GetService(IID_PPV_ARGS(&render)))) return false;
    std::wstring id;
    if (wchar_t* text = nullptr; SUCCEEDED(device->GetId(&text))) { id = text; CoTaskMemFree(text); }
    {
        ComPtr<IPropertyStore> about;
        PROPVARIANT name;
        PropVariantInit(&name);
        std::string shown = "speakers";
        if (SUCCEEDED(device->OpenPropertyStore(STGM_READ, &about)) && SUCCEEDED(about->GetValue(PKEY_Device_FriendlyName, &name)) && name.vt == VT_LPWSTR) {
            char text[256]{};
            WideCharToMultiByte(CP_UTF8, 0, name.pwszVal, -1, text, sizeof text - 1, nullptr, nullptr);
            shown = text;
        }
        PropVariantClear(&name);
        std::scoped_lock lock(mutex_);
        device_ = shown;
    }
    DWORD task = 0;
    const HANDLE fast = AvSetMmThreadCharacteristicsW(L"Pro Audio", &task);
    std::vector<float> block(size_t(size) * 2);
    bool playing = false;
    double look = seconds_since_start() + 1;
    while (!quit_) {
        UINT32 full = 0;
        if (FAILED(client->GetCurrentPadding(&full))) break;  // unplugged, or another format was chosen
        if (playing && full == 0) ++gaps;
        if (const UINT32 room = size - full; room > 0) {
            fill(std::span(block.data(), size_t(room) * 2));
            BYTE* to = nullptr;
            if (FAILED(render->GetBuffer(room, &to))) break;
            std::memcpy(to, block.data(), size_t(room) * 8);
            if (FAILED(render->ReleaseBuffer(room, 0))) break;
        }
        if (!playing) { if (FAILED(client->Start())) break; playing = true; }
        WaitForSingleObject(ready, 100);
        if (seconds_since_start() > look) {  // another device chosen in Windows?
            look = seconds_since_start() + 1;
            ComPtr<IMMDevice> now;
            wchar_t* text = nullptr;
            if (SUCCEEDED(all->GetDefaultAudioEndpoint(eRender, eConsole, &now)) && SUCCEEDED(now->GetId(&text))) {
                const bool other = id != text;
                CoTaskMemFree(text);
                if (other) break;
            }
        }
    }
    client->Stop();
    if (fast) AvRevertMmThreadCharacteristics(fast);
    if (!quit_) Sleep(50);  // a device that fails at once must not keep this thread spinning
    return true;
}

}  // namespace ssg
