// What is heard: turns what the simulation shows into voices for the mixer. Never writes to the simulation.
#pragma once
#include "engine/camera.h"
#include "engine/sound_output.h"

#include <random>

namespace ssg {

struct SoundType {                       // one entry of "sounds" in data/audio/sounds.json
    std::string id;
    Bus bus{};
    float reach_m = 100, gain = 1;       // reach_m: how far away it is half as loud
    u32 most = 6, variants = 1;
    bool loop = false;
    Json recipe;
    std::vector<std::shared_ptr<const Sound>> made;
    bool silent() const { return made.empty() || !made[0] || made[0]->samples.empty(); }  // not made yet, or no recording
};
struct SoundBook {                       // the whole file
    std::map<std::string, SoundType> types;
    struct Use { const SoundType* type = nullptr; float gain = 1, pitch = 1; };
    struct Loop { const SoundType* type = nullptr; float gain[2]{1, 1}, pitch[2]{1, 1}; };
    std::map<std::string, Use> weapons, alerts, others;
    std::map<std::string, std::vector<std::pair<float, const SoundType*>>> hits;  // by size, small ones first
    std::map<std::string, std::vector<Loop>> engines;
    std::map<std::string, float> mix;
    float pass_mps = 700, own_nearer = 0.4f, cockpit_cut_hz = 2600, cockpit_gain = 0.6f;
    const SoundType* hit(const std::string& kind, float size_m) const;
    static std::shared_ptr<SoundBook> read(const Json& file, std::vector<std::string>& problems);
    void make_all(const std::atomic<bool>& quit);  // the samples; takes a second or so, on a few threads
};

enum class SoundMode : u8 { Auto, Cockpit, Exterior, Silent };

// How something at a place is heard. Apart so that it can be tested.
struct Ear { DVec3 pos; Quat rot; DVec3 velocity; bool cockpit = false, silent = false; };
Hearing hear(const SoundBook& book, const Ear& ear, DVec3 at, DVec3 velocity, float reach_m, bool own);

class Sounds {
public:
    Sounds(Access& access, SceneFeed& feed, bool speakers);  // adds the audio commands
    ~Sounds();
    void files_changed() { reload_ = true; }                 // any thread
    void event(const std::string& type);                     // something that concerns the player's ship
    void flashes(std::span<const SceneFlash> fresh);
    void update(const Camera& camera, const std::string& ship, bool viewer);  // once a frame

private:
    struct Voice {
        const SoundType* type = nullptr;
        u64 key = 0, ship = 0;           // key: which loop it is; 0 for sounds that end by themselves
        DVec3 at, drift;
        double since = 0;
        float gain = 1, pitch = 1, loud = 0, weight = 1;
        bool own = false, flat = false, leaving = false, wanted = false;  // flat: comes from nowhere, as alerts do
    };
    struct Wish { const SoundType* type; u64 ship; DVec3 at, drift; float gain, pitch; bool own; float many; };
    void load();
    void wake();                         // makes sure there are samples and something that plays them
    void adopt();
    void play(const Wish& w);
    void alert(const std::string& what, double wait_s);
    void loops(const Camera& camera, const SceneShip* own);
    void loop(u64 key, const SoundType* type, DVec3 at, DVec3 velocity, float gain, float pitch, bool own);
    std::optional<DVec3> place(const Voice& v) const;
    void set_volumes();
    void save() const;
    void publish();

    Access& access_;
    SceneFeed& feed_;
    bool speakers_;
    Mixer mixer_;
    std::unique_ptr<SoundOutput> output_;
    std::shared_ptr<SoundBook> book_;
    struct Old { std::shared_ptr<SoundBook> book; u64 order; double since; };
    std::vector<Old> old_;               // still in use by the sound thread for a moment
    std::mutex mutex_;
    std::shared_ptr<SoundBook> fresh_;   // from the thread that makes the samples
    std::atomic<bool> quit_{false}, reload_{false};
    std::thread maker_;
    std::vector<std::string> problems_;

    std::array<Voice, kVoices> voices_;
    std::vector<Wish> wishes_;
    struct Wanted { u64 key; const SoundType* type; Hearing hearing; float loud; bool own; };
    std::vector<Wanted> wanted_;
    std::unordered_map<u64, float> effort_;  // of each ship's engines, smoothed
    std::unordered_map<u64, const SceneShip*> ships_;
    std::map<std::string, double> last_alert_;
    Ear ear_;
    u64 own_ = 0;
    bool own_great_ = false;
    std::map<std::string, float> volume_;    // chosen by the player: master and each bus, 0 to 1.5
    bool muted_ = false;
    SoundMode mode_ = SoundMode::Auto;
    float far_ = 0;                      // how much goes on that is too far or too much to be heard one by one
    bool locked_ = false, low_ = false;
    int low_left_ = 0;
    u64 pass_tick_ = 0;
    double last_s_ = 0, next_publish_ = 0, missile_due_ = 0, low_due_ = 0;
    u32 played_ = 0, dropped_ = 0;
    std::minstd_rand dice_;              // only for variety, never for the simulation
    std::string tape_;                   // where the recording goes
};

}  // namespace ssg
