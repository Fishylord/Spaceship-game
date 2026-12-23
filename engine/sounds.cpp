#include "engine/sounds.h"
#include "engine/recordings.h"
#include "base/files.h"

namespace ssg {
namespace {

constexpr u32 kLoops = 24, kOnce = kVoices - kLoops;  // the last voices are for loops: engines, motors
constexpr float kFaint = 0.004f;
constexpr const char* kModes[] = {"auto", "cockpit", "exterior", "silent"};

struct SetMix { std::string bus; float gain_frac = 1; };
struct SetMute { std::optional<bool> on; };
struct SetMode { std::string mode; };
struct Play { std::string sound_id; std::optional<DVec3> at; float gain_frac = 1; };
struct Render { std::string sound_id; u32 variant = 0; };
struct Capture { float duration_s = 5; std::string path; };

float mixed(const float (&two)[2], float t) { return two[0] + (two[1] - two[0]) * t; }

}  // namespace

const SoundType* SoundBook::hit(const std::string& kind, float size_m) const {
    const auto it = hits.find(kind);
    const SoundType* best = nullptr;
    if (it != hits.end()) for (const auto& [from, type] : it->second) if (size_m >= from) best = type;
    return best;
}

std::shared_ptr<SoundBook> SoundBook::read(const Json& file, std::vector<std::string>& problems) {
    auto b = std::make_shared<SoundBook>();
    try {
        const Json space = file.value("space", Json::object()), mix = file.value("mix", Json::object());
        b->pass_mps = space.value("pass_speed_mps", b->pass_mps);
        b->own_nearer = space.value("own_nearer", b->own_nearer);
        b->cockpit_cut_hz = space.value("cockpit_cut_hz", b->cockpit_cut_hz);
        b->cockpit_gain = space.value("cockpit_gain", b->cockpit_gain);
        for (const auto& [k, v] : mix.items()) b->mix[k] = v.get<float>();
        for (const auto& [id, j] : file.at("sounds").items()) {
            for (const std::string& p : recipe_problems(j)) problems.push_back(id + ": " + p);
            SoundType t;
            t.id = id;
            const std::string bus = j.value("bus", "");
            const auto known = std::ranges::find(kBusNames, bus, [](const char* c) { return std::string(c); });
            if (known == std::end(kBusNames)) problems.push_back(id + ": bus should be weapons, impacts, engines or alerts");
            else t.bus = Bus(known - std::begin(kBusNames));
            t.reach_m = std::max(1.f, j.value("reach_m", 100.f));
            t.gain = j.value("gain", 1.f);
            t.most = std::clamp(j.value("most", 6u), 1u, kOnce);
            t.variants = std::clamp(j.value("variants", 1u), 1u, 8u);
            t.loop = j.value("loop", false);
            t.recipe = j;
            for (const char* other : {"bus", "reach_m", "gain", "most", "variants"}) t.recipe.erase(other);  // changing these needs no new samples
            if (const auto clips = own_clips(own_sounds_folder(), id); !clips.empty()) {  // the player's own take its place
                t.recipe = {{"loop", t.loop}, {"own", Json::array()}};
                std::error_code none;
                for (const fs::path& c : clips) t.recipe["own"].push_back({c.string(), fs::last_write_time(c, none).time_since_epoch().count()});  // the time: so that a new version is noticed
                t.variants = u32(std::min<size_t>(clips.size(), 16));
            }
            b->types[id] = std::move(t);
        }
        auto find = [&](const std::string& where, const std::string& id) -> const SoundType* {
            const auto it = b->types.find(id);
            if (it == b->types.end()) { problems.push_back(where + ": there is no sound called " + id); return nullptr; }
            return &it->second;
        };
        for (const auto& [id, j] : file.at("weapons").items()) b->weapons[id] = {find("weapons " + id, j.value("sound", "")), j.value("gain", 1.f), j.value("pitch", 1.f)};
        for (const auto& [id, j] : file.at("alerts").items()) b->alerts[id] = {find("alerts " + id, j.get<std::string>())};
        for (const auto& [id, j] : file.at("others").items()) b->others[id] = {find("others " + id, j.get<std::string>())};
        for (const auto& [id, list] : file.at("hits").items()) for (const Json& j : list) b->hits[id].emplace_back(j.at(0).get<float>(), find("hits " + id, j.at(1).get<std::string>()));
        for (const auto& [id, list] : file.at("engines").items())
            for (const Json& j : list) {
                Loop l;
                l.type = find("engines " + id, j.value("sound", ""));
                if (l.type && !l.type->loop) problems.push_back("engines " + id + ": " + l.type->id + " is not a loop");
                for (int i = 0; i < 2; ++i) { l.gain[i] = j.at("gain").at(i).get<float>(); l.pitch[i] = j.at("pitch").at(i).get<float>(); }
                b->engines[id].push_back(l);
            }
    } catch (const std::exception& e) { problems.push_back(e.what()); }
    return b;
}

void SoundBook::make_all(const std::atomic<bool>& quit) {
    std::vector<std::pair<SoundType*, u32>> work;
    for (auto& [id, t] : types) if (t.made.empty()) { t.made.resize(t.variants); for (u32 v = 0; v < t.variants; ++v) work.emplace_back(&t, v); }
    auto effort = [](const auto& w) { return w.first->recipe.value("length_s", 1.f) * float(w.first->recipe.value("layers", Json::array()).size()); };
    std::ranges::stable_sort(work, std::greater{}, effort);  // the longest first, so that no thread is left with it at the end
    const KeepRecordings keep;
    std::atomic<size_t> next{0};
    auto run = [&] { for (size_t i; !quit && (i = next++) < work.size();) work[i].first->made[work[i].second] = std::make_shared<const Sound>(make_sound(work[i].first->recipe, work[i].second)); };
    std::vector<std::jthread> helpers;
    for (u32 i = 1; i < std::clamp(std::thread::hardware_concurrency() / 2, 2u, 8u) && work.size() > 4; ++i) helpers.emplace_back(run);
    run();
}

Hearing hear(const SoundBook& book, const Ear& ear, DVec3 at, DVec3 velocity, float reach_m, bool own) {
    const DVec3 away = at - ear.pos;
    const double real = length(away), d = real * (own ? book.own_nearer : 1.f);
    const Vec3 way = real > 1e-6 ? to_float(rotate(to_double(conjugate(ear.rot)), away * (1 / real))) : Vec3{0, 0, -1};
    float gain = 1 / (1 + std::pow(float(d) / reach_m, 1.4f));
    float cut = 20000 / (1 + float(d) / (reach_m * 2.5f));
    if (way.z > 0) { gain *= 1 - 0.15f * way.z; cut *= 1 - 0.4f * way.z; }  // behind
    if (ear.silent) { gain *= own ? 0.7f : 0.f; cut = std::min(cut, 900.f); }
    else if (ear.cockpit && !own) { gain *= book.cockpit_gain; cut = std::min(cut, book.cockpit_cut_hz); }
    else if (ear.cockpit) cut = std::min(cut, book.cockpit_cut_hz * 2.5f);
    // Close up it is all around, farther off it has a side.
    const float side = way.x * float(real / (real + reach_m * 0.12)) * 0.85f, angle = (side + 1) * 0.7853982f;
    const double leaving = real > 1e-6 ? dot(velocity - ear.velocity, away * (1 / real)) : 0;
    const double c = book.pass_mps;
    return {gain * std::cos(angle) * 1.2f, gain * std::sin(angle) * 1.2f, float(std::clamp(c / std::max(c * 0.3, c + leaving), 0.6, 1.7)), std::max(300.f, cut)};
}

Sounds::Sounds(Access& access, SceneFeed& feed, bool speakers) : access_(access), feed_(feed), speakers_(speakers) {
    for (const char* b : kBusNames) volume_[b] = 1;
    volume_["master"] = 1;
    const Json kept = Json::parse(read_text(runs_dir("settings") / "sound.json").value_or(""), nullptr, false);
    if (kept.is_object()) {
        for (auto& [bus, v] : volume_) if (kept.contains(bus) && kept[bus].is_number()) v = std::clamp(kept[bus].get<float>(), 0.f, 1.5f);
        muted_ = kept.value("muted", false);
        for (u8 i = 0; i < 4; ++i) if (kept.value("mode", "") == kModes[i]) mode_ = SoundMode(i);
    }
    load();
    if (speakers_) wake();

    using K = CommandKind;
    auto known = [this](const std::string& id) {
        if (book_->types.contains(id)) return ok();
        std::vector<std::string> all;
        for (const auto& [name, t] : book_->types) all.push_back(name);
        Result r = fail("unknown_target", std::format("There is no sound called '{}'.", id), "sound_id");
        r.error->did_you_mean = closest(id, all);
        return r;
    };
    auto save_path = [](std::string path, const std::string& fallback) { const fs::path p = project_root() / (path.empty() ? "runs/sounds/" + fallback + ".wav" : path); return p; };
    {
        auto c = access.commands.add<SetMix>("audio.set_mix", K::Session, "Sets how loud everything, or one kind of sound, is. Kept for next time.");
        c.arg("bus", &SetMix::bus).need().one_of({"master", "weapons", "impacts", "engines", "alerts"});
        c.arg("gain_frac", &SetMix::gain_frac).need().range(0, 1.5).doc("1 is normal");
        c.example({{"bus", "engines"}, {"gain_frac", 0.5}}).see({"/audio"}).on_host();
        c.apply([this](Context&, const SetMix& a) { volume_[a.bus] = a.gain_frac; if (a.bus == "master") muted_ = false; save(); next_publish_ = 0; return ok(); });
    }
    {
        auto c = access.commands.add<SetMute>("audio.set_mute", K::Session, "Sound off or on. Without 'on' it switches over.");
        c.arg("on", &SetMute::on).doc("true: silent");
        c.example({{"on", true}}).see({"/audio"}).on_host();
        c.apply([this](Context&, const SetMute& a) { muted_ = a.on.value_or(!muted_); save(); next_publish_ = 0; return ok({{"muted", muted_}}); });
    }
    {
        auto c = access.commands.add<SetMode>("audio.set_mode", K::Session, "How space sounds. auto: muffled in the cockpit, full outside. silent: only your own ship, through its hull, and alerts.");
        c.arg("mode", &SetMode::mode).need().one_of({"auto", "cockpit", "exterior", "silent"});
        c.example({{"mode", "exterior"}}).see({"/audio"}).on_host();
        c.apply([this](Context&, const SetMode& a) { for (u8 i = 0; i < 4; ++i) if (a.mode == kModes[i]) mode_ = SoundMode(i); save(); next_publish_ = 0; return ok(); });
    }
    {
        auto c = access.commands.add<Play>("audio.play", K::Session, "Plays a sound once, to try it. A loop plays through once.");
        c.arg("sound_id", &Play::sound_id).need().doc("A name in data/audio/sounds.json");
        c.arg("at", &Play::at).doc("Where; without it, at the listener");
        c.arg("gain_frac", &Play::gain_frac).range(0, 4);
        c.example({{"sound_id", "turbolaser_heavy"}}).see({"/audio/voices"}).on_host();
        c.check([known](Context&, const Play& a) { return known(a.sound_id); });
        c.apply([this](Context&, const Play& a) {
            wake();
            const SoundType& t = book_->types.at(a.sound_id);
            if (std::ranges::any_of(t.made, [](const auto& m) { return !m; }) || t.made.empty()) return fail("precondition_failed", "The sounds are still being made. Try again in a second.");
            if (t.silent()) return fail("precondition_failed", std::format("There is no recording for {} yet.", t.id), "sound_id");
            play({&t, 0, a.at.value_or(ear_.pos), ear_.velocity, a.gain_frac, 1, true, 1});
            return ok();
        });
    }
    {
        auto c = access.commands.add<Render>("audio.render_recipe", K::Session, "Makes one sound from its recipe, writes it to a WAV file and measures it.");
        c.arg("sound_id", &Render::sound_id).need();
        c.arg("variant", &Render::variant).range(0, 7);
        c.example({{"sound_id", "lance"}}).see({"/audio"}).on_host();
        c.check([known](Context&, const Render& a) { return known(a.sound_id); });
        c.apply([this, save_path](Context&, const Render& a) {
            const Sound s = make_sound(book_->types.at(a.sound_id).recipe, a.variant);
            if (s.samples.empty()) return fail("precondition_failed", std::format("There is no recording for {} yet.", a.sound_id), "sound_id");
            const fs::path file = save_path("", std::format("{}_{}", a.sound_id, a.variant));
            if (!save_wav(file, s.samples, 1)) return fail("io_error", "The file could not be written.");
            return ok({{"path", shown_path(file)}, {"seconds", s.seconds()}, {"look", look_at_sound(s.samples).json()}});
        });
    }
    {
        auto c = access.commands.add<Capture>("audio.capture", K::Session, "Records what is heard to a WAV file, also without speakers. audio.captured tells when it is done, with its levels.");
        c.arg("duration_s", &Capture::duration_s).range(0.1, 120);
        c.arg("path", &Capture::path).doc("Inside the project; runs/sounds/capture.wav if left out");
        c.example({{"duration_s", 5}}).see({"/audio/stats"}).raises({"audio.captured"}).on_host();
        c.check([save_path](Context&, const Capture& a) { return inside_project(save_path(a.path, "capture")) ? ok() : fail("bad_argument", "'path' should be inside the project.", "path"); });
        c.apply([this, save_path](Context&, const Capture& a) {
            wake();
            if (!output_->record(a.duration_s)) return fail("precondition_failed", "It is still recording.");
            tape_ = save_path(a.path, "capture").string();
            return ok({{"path", shown_path(tape_)}});
        });
    }
}

Sounds::~Sounds() {
    quit_ = true;
    if (maker_.joinable()) maker_.join();
    output_.reset();  // before the samples go
}

void Sounds::load() {
    reload_ = false;
    std::vector<std::string> problems;
    std::shared_ptr<SoundBook> next;
    try { next = SoundBook::read(Json::parse(read_text(project_root() / "data" / "audio" / "sounds.json").value_or("")), problems); } catch (const std::exception& e) { problems.push_back(e.what()); }
    for (const auto& p : problems) log_error("sounds: {}", p);
    problems_ = problems;
    if (!problems.empty() && book_) return;  // a mistake keeps the last good sounds
    if (!next || !problems.empty()) next = std::make_shared<SoundBook>();
    if (!output_) { book_ = std::move(next); return; }
    for (auto& [id, t] : next->types)  // only what changed is made again
        if (const auto was = book_->types.find(id); was != book_->types.end() && was->second.recipe == t.recipe && was->second.made.size() == t.variants && std::ranges::all_of(was->second.made, [](const auto& m) { return bool(m); })) t.made = was->second.made;
    if (maker_.joinable()) maker_.join();
    maker_ = std::thread([this, next] {
        const double start = seconds_since_start();
        next->make_all(quit_);
        if (quit_) return;
        log_info("sounds made in {:.0f} ms", (seconds_since_start() - start) * 1000);
        std::scoped_lock lock(mutex_);
        fresh_ = next;
    });
}

void Sounds::wake() {
    if (output_) return;
    output_ = std::make_unique<SoundOutput>(mixer_, speakers_);
    load();
}

void Sounds::adopt() {
    std::shared_ptr<SoundBook> next;
    { std::scoped_lock lock(mutex_); next = std::exchange(fresh_, nullptr); }
    if (next) {
        for (u32 i = 0; i < kVoices; ++i) if (voices_[i].type) { mixer_.stop(i); voices_[i] = {}; voices_[i].leaving = true; }
        wishes_.clear();
        old_.push_back({book_, mixer_.sent(), seconds_since_start()});
        book_ = next;
    }
    std::erase_if(old_, [&](const Old& o) { return mixer_.heard() >= o.order && seconds_since_start() - o.since > 3; });
}

std::optional<DVec3> Sounds::place(const Voice& v) const {
    if (!v.ship) return v.at;
    const auto it = ships_.find(v.ship);
    if (it == ships_.end()) return std::nullopt;
    const Pose p = feed_.pose(*it->second, false);
    return p.pos + rotate(to_double(p.rot), v.at);
}

void Sounds::play(const Wish& w) {
    const SoundType& t = *w.type;
    if (t.silent()) return;
    Voice v;
    v.type = &t;
    v.ship = w.ship;
    v.at = w.at;
    v.drift = w.drift;
    v.gain = w.gain * t.gain * std::sqrt(w.many);
    v.pitch = w.pitch * (t.bus == Bus::Alerts ? 1.f : 0.97f + 0.06f * float(dice_() % 1000) / 1000);
    v.own = w.own;
    v.flat = t.bus == Bus::Alerts;
    v.since = seconds_since_start();
    v.weight = v.flat ? 100.f : w.own ? 4.f : 1.f;
    Hearing h{0.7f * v.gain, 0.7f * v.gain, v.pitch, 20000};
    if (!v.flat) {
        const std::optional<DVec3> at = place(v);
        if (!at) return;
        DVec3 speed = w.drift;
        if (const auto s = ships_.find(w.ship); s != ships_.end()) speed = s->second->velocity;
        h = hear(*book_, ear_, *at, speed, t.reach_m, w.own);
        h.left *= v.gain;
        h.right *= v.gain;
        h.pitch = std::clamp(h.pitch, 0.8f, 1.25f) * v.pitch;
    }
    v.loud = std::max(h.left, h.right);
    if (v.loud < kFaint) { far_ += std::sqrt(std::max(0.f, v.loud)) * 0.05f; ++dropped_; return; }

    u32 same = 0, weakest_same = kVoices, weakest = kVoices, free = kVoices;
    for (u32 i = 0; i < kOnce; ++i) {
        const Voice& o = voices_[i];
        if (!o.type) { if (!o.leaving && free == kVoices) free = i; continue; }
        if (o.leaving) continue;
        const auto worth = [&](const Voice& x) { return x.loud * x.weight * std::exp(-float(v.since - x.since) * 1.5f); };  // what has rung for a while is missed least
        if (o.type == &t) { ++same; if (weakest_same == kVoices || worth(o) < worth(voices_[weakest_same])) weakest_same = i; }
        if (weakest == kVoices || worth(o) < worth(voices_[weakest])) weakest = i;
        if (weakest == i && worth(o) >= v.loud * v.weight) weakest = kVoices;
    }
    if (same >= t.most) {
        Voice& o = voices_[weakest_same];
        if (o.loud * o.weight * std::exp(-float(v.since - o.since) * 1.5f) > v.loud * v.weight) { far_ += v.loud * 0.02f; ++dropped_; return; }
        mixer_.stop(weakest_same);
        o.leaving = true;
    }
    if (free == kVoices) free = weakest;
    if (free == kVoices) { far_ += v.loud * 0.02f; ++dropped_; return; }
    if (!mixer_.start(free, t.made[dice_() % t.made.size()].get(), t.bus, h, false)) return;
    voices_[free] = v;
    ++played_;
}

void Sounds::alert(const std::string& what, double wait_s) {
    const auto it = book_->alerts.find(what);
    if (it == book_->alerts.end() || !it->second.type) return;
    const double now = seconds_since_start();
    double& last = last_alert_.try_emplace(it->second.type->id, -1e9).first->second;
    if (now - last < wait_s) return;
    last = now;
    play({it->second.type, 0, {}, {}, it->second.gain, it->second.pitch, true, 1});
}

void Sounds::event(const std::string& type) {
    // Great ships lose something all the time in a battle: they are told less often.
    if (output_ && own_) alert(type, (type == "shield.torn" ? 2.5 : type == "missile.struck" ? 0.1 : 1.2) * (own_great_ ? 5 : 1));
}

void Sounds::flashes(std::span<const SceneFlash> fresh) {
    if (!output_ || fresh.empty() || book_->types.empty()) return;
    const Scene& scene = feed_.scene();
    const double now = double(scene.tick) * kTickSeconds, stale = std::max(0.25, scene.speed * 0.1);
    for (const SceneFlash& f : fresh) {
        if (now - f.at_s > stale) continue;  // while the window was hidden
        const Flash& x = f.flash;
        SoundBook::Use use;
        const char* kind = nullptr;
        switch (x.kind) {
            case Flash::Muzzle: {
                const WeaponType* w = scene.catalog ? scene.catalog->weapon(x.weapon) : nullptr;
                if (w) if (const auto it = book_->weapons.find(w->id); it != book_->weapons.end()) use = it->second;
                break;
            }
            case Flash::Hull: kind = "hull"; break;
            case Flash::Shield: kind = "shield"; break;
            case Flash::Ricochet: kind = "ricochet"; break;
            case Flash::Burst: kind = "burst"; break;
            case Flash::Lost: kind = "lost"; break;
            case Flash::Cone: break;
        }
        if (kind) use.type = book_->hit(kind, x.size_m);
        if (!use.type) continue;
        const bool own = own_ && x.ship == own_;
        auto wish = [&](const SoundType* type, float gain, float pitch) {
            for (Wish& w : wishes_) if (w.type == type && w.ship == x.ship && (x.ship || length(w.at - x.at) < 60)) { w.many += 1; return; }  // a salvo is one sound, only fuller
            wishes_.push_back({type, x.ship, x.at, to_double(x.drift), gain, pitch, own, 1});
        };
        wish(use.type, use.gain, use.pitch);
        if (own && x.kind != Flash::Muzzle)  // felt through the hull
            if (const auto it = book_->others.find("own_hull"); it != book_->others.end() && it->second.type) {
                const auto s = std::ranges::find(scene.ships, own_, &SceneShip::id);
                const float size = s != scene.ships.end() ? s->type->radius_m : 10.f;
                const float strong = std::clamp(x.size_m / (size * 0.12f), 0.f, 1.f) * (x.kind == Flash::Shield ? 0.35f : 1.f);
                if (strong > 0.08f) wish(it->second.type, strong, 1.25f - 0.5f * strong);
            }
    }
}

void Sounds::loop(u64 key, const SoundType* type, DVec3 at, DVec3 velocity, float gain, float pitch, bool own) {
    if (!type || type->silent()) return;
    Hearing h = hear(*book_, ear_, at, velocity, type->reach_m, own);
    h.left *= gain * type->gain;
    h.right *= gain * type->gain;
    h.pitch *= pitch;
    if (const float loud = std::max(h.left, h.right); loud > kFaint) wanted_.push_back({key, type, h, loud * (own ? 4 : 1), own});
}

void Sounds::loops(const Camera& camera, const SceneShip* own) {
    const Scene& scene = feed_.scene();
    const float dt = float(std::clamp(seconds_since_start() - last_s_, 0.0, 0.1));
    wanted_.clear();
    std::erase_if(effort_, [&](const auto& e) { return !ships_.contains(e.first); });
    for (const SceneShip& s : scene.ships) {
        if (s.wreck || s.destroyed || s.inside || s.engines.empty()) continue;
        float push = 0, most = 0, jets = 0, jets_most = 0;
        Vec3 stern{};
        for (const SceneEngine& e : s.engines) {
            const float f = e.force_max_n, out = std::abs(e.output_frac) * f;
            if (e.thruster) { jets += out; jets_most += f; } else { push += out; most += f; stern = stern + e.pos_m * f; }
        }
        if (most <= 0) continue;
        stern = stern * (1 / most);
        float& effort = effort_.try_emplace(s.id, push / most).first->second;
        effort += (std::min(1.f, push / most) - effort) * std::min(1.f, dt / (0.08f + s.type->length_m / 900));
        const Pose p = feed_.pose(s, &s == own);
        const Vec3 local = to_float(rotate(to_double(conjugate(p.rot)), ear_.pos - p.pos));
        // A great ship is heard from the part of it that is nearest, drawn a little towards its engines.
        const Vec3 near{std::clamp(local.x, s.type->low.x, s.type->high.x), std::clamp(local.y, s.type->low.y, s.type->high.y), std::clamp(local.z, s.type->low.z, s.type->high.z)};
        const Vec3 from = s.type->length_m > 100 ? near + (stern - near) * 0.35f : stern;
        const DVec3 at = p.pos + rotate(to_double(p.rot), to_double(from));
        const auto it = book_->engines.contains(s.type->id) ? book_->engines.find(s.type->id) : book_->engines.find("other");
        if (it == book_->engines.end()) continue;
        u64 n = 0;
        for (const SoundBook::Loop& l : it->second) loop(s.id * 8 + n++, l.type, at, s.velocity, mixed(l.gain, std::sqrt(effort)), mixed(l.pitch, effort), &s == own);
        if (&s == own && jets_most > 0) if (const auto j = book_->others.find("jets"); j != book_->others.end()) loop(s.id * 8 + 7, j->second.type, at, s.velocity, std::min(1.f, 2 * jets / jets_most), 1, true);
    }
    if (const auto m = book_->others.find("missile_motor"); m != book_->others.end())
        for (const SceneMissile& x : scene.missiles) if (x.push > 0.05f) loop((x.id + 1) * 8 + (u64(1) << 60), m->second.type, x.pos, x.velocity, x.push, std::clamp(1.3f - x.type->flight->body_m * 0.02f, 0.5f, 1.3f), false);
    far_ = std::max(0.f, far_ - far_ * dt * 0.9f);
    if (const auto b = book_->others.find("battle"); b != book_->others.end() && b->second.type && far_ > 0.01f && !ear_.silent) {
        const float g = std::min(0.8f, far_ * 0.5f);
        if (!b->second.type->silent()) wanted_.push_back({u64(1) << 61, b->second.type, {g * 0.7f, g * 0.7f, 1, ear_.cockpit ? 700.f : 2500.f}, g, false});
    }
    (void)camera;

    std::ranges::sort(wanted_, [](const Wanted& a, const Wanted& b) { return a.loud != b.loud ? a.loud > b.loud : a.key < b.key; });
    if (wanted_.size() > kLoops - 4) wanted_.resize(kLoops - 4);  // a few to spare, for those that are fading out
    for (u32 i = kOnce; i < kVoices; ++i) voices_[i].wanted = false;
    for (const Wanted& w : wanted_) {
        u32 slot = kVoices, free = kVoices;
        for (u32 i = kOnce; i < kVoices; ++i) {
            if (voices_[i].type && !voices_[i].leaving && voices_[i].key == w.key && voices_[i].type == w.type) slot = i;
            else if (!voices_[i].type && !voices_[i].leaving && free == kVoices) free = i;
        }
        if (slot != kVoices) mixer_.change(slot, w.hearing);
        else if (free != kVoices && mixer_.start(free, w.type->made[0].get(), w.type->bus, w.hearing, true)) { slot = free; voices_[slot] = {}; voices_[slot].type = w.type; voices_[slot].key = w.key; voices_[slot].own = w.own; }
        if (slot != kVoices) { voices_[slot].wanted = true; voices_[slot].loud = w.loud; }
    }
    for (u32 i = kOnce; i < kVoices; ++i) if (voices_[i].type && !voices_[i].leaving && !voices_[i].wanted) { mixer_.stop(i); voices_[i].leaving = true; }
}

void Sounds::update(const Camera& camera, const std::string& ship, bool viewer) {
    if (reload_) load();
    const double now = seconds_since_start();
    if (now > next_publish_) { next_publish_ = now + 0.25; publish(); }
    if (!output_) return;
    if (!tape_.empty()) if (const auto tape = output_->recorded()) {
        const bool good = save_wav(tape_, *tape, 2);
        std::vector<float> one(tape->size() / 2);
        for (size_t i = 0; i < one.size(); ++i) one[i] = ((*tape)[i * 2] + (*tape)[i * 2 + 1]) * 0.5f;
        Json data = look_at_sound(one).json();
        float peak = 0;
        for (float x : *tape) peak = std::max(peak, std::abs(x));
        data["peak"] = peak;
        data["path"] = shown_path(tape_);
        data["ok"] = good;
        access_.emit_from_outside("audio.captured", "", std::move(data));
        tape_.clear();
    }
    adopt();
    for (u32 i = 0; i < kVoices; ++i) if ((voices_[i].type || voices_[i].leaving) && !mixer_.busy(i)) voices_[i] = {};
    const Scene& scene = feed_.scene();
    ships_.clear();
    for (const SceneShip& s : scene.ships) ships_[s.id] = &s;
    const SceneShip* own = ship.empty() ? nullptr : scene.find(ship);
    const u64 id = own ? own->id : 0;
    own_great_ = own && own->type->length_m > 100;
    mixer_.alive();
    if (id != own_) { own_ = id; locked_ = own && own->fire.locked; low_ = own && own->hull_frac < 0.35f; low_left_ = 0; }

    const View& view = camera.view();
    ear_.pos = view.pos;
    ear_.rot = view.rot;
    ear_.cockpit = mode_ == SoundMode::Cockpit || (mode_ == SoundMode::Auto && !view.hide.empty());
    ear_.silent = mode_ == SoundMode::Silent;
    const SceneShip* with = camera.mode == CameraMode::Chase || camera.mode == CameraMode::Cockpit ? scene.find(camera.ship) : nullptr;
    ear_.velocity = with ? with->velocity : DVec3{};
    set_volumes();
    mixer_.set_world(scene.speed < 1 ? std::max(0.25f, float(scene.speed)) : 1.f, scene.paused || viewer ? 0.f : 1.f);
    if (book_->types.empty() || scene.paused) { wishes_.clear(); last_s_ = now; return; }

    // Bolts that go by close.
    if (scene.tick != pass_tick_) {
        const double span = std::min<double>(double(scene.tick - std::min(scene.tick, pass_tick_)), 6) * kTickSeconds;
        pass_tick_ = scene.tick;
        if (const auto it = book_->others.find("bolt_pass"); it != book_->others.end() && it->second.type)
            for (const SceneShot& s : scene.shots) {
                const DVec3 r = s.pos - ear_.pos, v = s.velocity - ear_.velocity;
                const double t = -dot(r, v) / std::max(1.0, dot(v, v));
                if (s.age_s < 0.1f || t > 0 || t <= -span) continue;
                const DVec3 nearest = r + v * t;
                if (length(nearest) < 45 + s.width_m * 20) wishes_.push_back({it->second.type, 0, ear_.pos + nearest, s.velocity, std::min(1.5f, 0.8f + s.width_m * 0.3f), std::clamp(1.1f - s.width_m * 0.15f, 0.5f, 1.1f), false, 1});
            }
    }
    if (scene.speed <= 4) {
        std::ranges::stable_sort(wishes_, [](const Wish& a, const Wish& b) { return a.own > b.own; });
        for (const Wish& w : wishes_) play(w);
    } else far_ += 0.02f * float(std::min<size_t>(wishes_.size(), 20));  // time runs too fast for single shots
    wishes_.clear();

    if (own && !own->destroyed) {
        if (own->fire.locked && !locked_) alert("locked", 0.3);
        locked_ = own->fire.locked;
        double soon = 1e9;
        for (const SceneMissile& m : scene.missiles) if (m.target == own_ && m.sees && m.side != own->side) {
            const DVec3 r = own->pos1 - m.pos;
            const double d = length(r), closing = dot(m.velocity - own->velocity, r * (1 / std::max(1.0, d)));
            if (closing > 20) soon = std::min(soon, std::max(0.0, d - own->type->radius_m) / closing);
        }
        if (soon < 20 && now > missile_due_) { missile_due_ = now + std::clamp(soon * 0.1, 0.09, 0.8); alert("missile_coming", 0); }  // faster as it comes nearer
        const bool low = own->hull_frac < 0.35f;
        if (low && !low_) low_left_ = 3;
        low_ = low || (low_ && own->hull_frac < 0.45f);
        if (low_left_ > 0 && now > low_due_) { low_due_ = now + 1.6; --low_left_; alert("hull_low", 0); }
    }
    for (u32 i = 0; i < kOnce; ++i) {
        Voice& v = voices_[i];
        if (!v.type || v.leaving || v.flat) continue;
        const std::optional<DVec3> at = place(v);
        if (!at) continue;  // its ship is gone: it rings on where it was
        if (!v.ship) v.at = v.at + v.drift * (std::min(0.1, now - last_s_) * std::min(1.0, scene.speed));
        const auto s = ships_.find(v.ship);
        Hearing h = hear(*book_, ear_, *at, s != ships_.end() ? s->second->velocity : v.drift, v.type->reach_m, v.own);
        h.left *= v.gain;
        h.right *= v.gain;
        h.pitch = std::clamp(h.pitch, 0.8f, 1.25f) * v.pitch;
        v.loud = std::max(h.left, h.right);
        mixer_.change(i, h);
    }
    loops(camera, own);
    last_s_ = now;
}

void Sounds::set_volumes() {
    auto of = [&](const char* name) { const auto m = book_->mix.find(name); return (m == book_->mix.end() ? 1.f : m->second) * volume_[name] * volume_[name]; };  // squared: even steps to the ear
    for (size_t i = 0; i < size_t(Bus::kCount); ++i) mixer_.set_volume(Bus(i), of(kBusNames[i]));
    mixer_.set_master(muted_ ? 0 : of("master"));
}

void Sounds::save() const {
    Json j = Json::object();
    for (const auto& [bus, v] : volume_) j[bus] = v;
    j["muted"] = muted_;
    j["mode"] = kModes[size_t(mode_)];
    write_text(runs_dir("settings") / "sound.json", j.dump(2));
}

void Sounds::publish() {
    const auto peaks = mixer_.peaks();
    auto round = [](float v) { return std::round(double(v) * 1000) / 1000; };
    Json buses = Json::array();
    static const std::pair<const char*, const char*> kShown[] = {{"master", "Everything"}, {"weapons", "Weapons"}, {"impacts", "Hits and explosions"}, {"engines", "Engines"}, {"alerts", "Alerts"}};
    for (size_t i = 0; i < std::size(kShown); ++i) {
        const float v = volume_[kShown[i].first];
        auto step = [&](float by) { return std::round(std::clamp(v + by, 0.f, 1.5f) * 10) / 10.0; };
        buses.push_back({{"id", kShown[i].first}, {"name", kShown[i].second}, {"gain", round(v)}, {"percent", std::lround(v * 100)}, {"width", std::format("{:.0f}%", v / 1.5f * 100)}, {"less", step(-0.1f)}, {"more", step(0.1f)}, {"peak", round(peaks[i ? i - 1 : peaks.size() - 1])}});
    }
    Json modes = Json::array();
    static constexpr const char* kModeNames[] = {"By view", "Cockpit", "Full", "Silent space"};
    for (int i = 0; i < 4; ++i) modes.push_back({{"id", kModes[i]}, {"name", kModeNames[i]}, {"on", i == int(mode_)}});
    access_.publish("/audio", {{"on", output_ != nullptr}, {"device", output_ ? output_->device() : "none"}, {"muted", muted_}, {"mode", kModes[size_t(mode_)]}, {"buses", std::move(buses)}, {"modes", std::move(modes)}, {"problems", problems_}});
    if (!output_) return;
    Json list = Json::array();
    for (u32 i = 0; i < kVoices; ++i) if (const Voice& v = voices_[i]; v.type) list.push_back({{"sound", v.type->id}, {"bus", kBusNames[size_t(v.type->bus)]}, {"loud", round(v.loud)}, {"own", v.own}, {"loop", i >= kOnce}});
    access_.publish("/audio/voices", std::move(list));
    const bool made = std::ranges::all_of(book_->types, [](const auto& t) { return !t.second.made.empty() && t.second.made[0]; });
    access_.publish("/audio/stats", {{"ready", made && !book_->types.empty()}, {"playing", mixer_.playing()}, {"played", played_}, {"dropped", dropped_}, {"far", round(far_)}, {"mix_ms", round(output_->cost_ms)}, {"mix_worst_ms", round(output_->worst_ms)}, {"gaps", output_->gaps.load()}, {"note", "mix_ms: to mix 10 ms"}});
}

}  // namespace ssg
