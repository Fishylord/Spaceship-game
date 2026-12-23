#include "engine/recordings.h"
#include "base/files.h"

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <wrl/client.h>

namespace ssg {
namespace {

using Microsoft::WRL::ComPtr;

struct Decoder {  // Media Foundation, for as long as one file is read
    HRESULT com = CoInitializeEx(nullptr, COINIT_MULTITHREADED), started = MFStartup(MF_VERSION, MFSTARTUP_LITE);
    ~Decoder() { if (SUCCEEDED(started)) MFShutdown(); if (SUCCEEDED(com)) CoUninitialize(); }
};

std::vector<float> decode(const fs::path& file) {
    const Decoder decoder;
    ComPtr<IMFSourceReader> reader;
    ComPtr<IMFMediaType> want, got;
    constexpr DWORD kSound = DWORD(MF_SOURCE_READER_FIRST_AUDIO_STREAM);
    if (FAILED(decoder.started) || FAILED(MFCreateSourceReaderFromURL(file.wstring().c_str(), nullptr, &reader)) || FAILED(MFCreateMediaType(&want))) return {};
    want->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Audio);
    want->SetGUID(MF_MT_SUBTYPE, MFAudioFormat_Float);
    if (FAILED(reader->SetCurrentMediaType(kSound, nullptr, want.Get())) || FAILED(reader->GetCurrentMediaType(kSound, &got))) return {};
    UINT32 channels = 0, rate = 0;
    got->GetUINT32(MF_MT_AUDIO_NUM_CHANNELS, &channels);
    got->GetUINT32(MF_MT_AUDIO_SAMPLES_PER_SECOND, &rate);
    if (!channels || !rate) return {};
    std::vector<float> one;
    while (one.size() < size_t(rate) * 600) {
        DWORD flags = 0;
        ComPtr<IMFSample> sample;
        if (FAILED(reader->ReadSample(kSound, 0, nullptr, &flags, nullptr, &sample)) || flags & MF_SOURCE_READERF_ENDOFSTREAM) break;
        ComPtr<IMFMediaBuffer> buffer;
        BYTE* bytes = nullptr;
        DWORD size = 0;
        if (!sample || FAILED(sample->ConvertToContiguousBuffer(&buffer)) || FAILED(buffer->Lock(&bytes, nullptr, &size))) continue;
        const float* x = reinterpret_cast<const float*>(bytes);
        for (size_t i = 0; i + channels <= size / sizeof(float); i += channels) {
            float sum = 0;
            for (u32 c = 0; c < channels; ++c) sum += x[i + c];
            one.push_back(sum / float(channels));
        }
        buffer->Unlock();
    }
    if (rate == kSoundRate || one.size() < 4) return one;
    std::vector<float> out(size_t(double(one.size() - 3) * kSoundRate / rate));  // to our rate, along smooth curves
    for (size_t i = 0; i < out.size(); ++i) {
        const double at = double(i) * rate / kSoundRate;
        const size_t n = size_t(at);
        const float t = float(at - double(n)), a = one[n ? n - 1 : 0], b = one[n], c = one[n + 1], d = one[n + 2];
        out[i] = b + 0.5f * t * (c - a + t * (2 * a - 5 * b + 4 * c - d + t * (3 * (b - c) + d - a)));
    }
    return out;
}

std::mutex mutex;
int keepers = 0;
std::vector<Samples> kept;

}  // namespace

KeepRecordings::KeepRecordings() { std::scoped_lock lock(mutex); ++keepers; }
KeepRecordings::~KeepRecordings() { std::scoped_lock lock(mutex); if (!--keepers) kept.clear(); }

Samples read_recording(const fs::path& file) {
    static std::map<std::string, std::weak_ptr<const std::vector<float>>> known;
    std::error_code gone;
    const auto when = fs::last_write_time(file, gone);
    if (gone) return nullptr;
    const std::string key = file.string() + "|" + std::to_string(when.time_since_epoch().count());
    std::scoped_lock lock(mutex);  // also keeps two threads from reading the same file twice
    if (Samples there = known[key].lock()) return there;
    std::vector<float> x = decode(file);
    if (x.empty()) { log_warn("sounds: {} cannot be read", shown_path(file)); return nullptr; }
    Samples made = std::make_shared<const std::vector<float>>(std::move(x));
    known[key] = made;
    if (keepers) kept.push_back(made);
    return made;
}

fs::path own_sounds_folder() { return project_root() / "data" / "audio" / "own"; }

Samples find_recording(const std::string& name) {
    for (const fs::path& folder : {own_sounds_folder(), project_root() / "data" / "audio" / "recordings"}) if (Samples x = read_recording(folder / name)) return x;
    return nullptr;
}

std::vector<fs::path> own_clips(const fs::path& folder, const std::string& id) {
    std::vector<fs::path> out;
    std::error_code none;
    for (const auto& f : fs::directory_iterator(folder, none)) {
        const std::string name = f.path().stem().string();
        if (!f.is_regular_file() || !name.starts_with(id)) continue;
        if (name.substr(id.size()).find_first_not_of(" _-()0123456789") == std::string::npos) out.push_back(f.path());
    }
    std::ranges::sort(out);
    return out;
}

}  // namespace ssg
