#include "sim/motion.h"
#include "base/files.h"
#include "sim/world.h"

#include <Jolt/Jolt.h>
#include <Jolt/Core/Factory.h>
#include <Jolt/Core/JobSystemSingleThreaded.h>
#include <Jolt/Core/TempAllocator.h>
#include <Jolt/Physics/Body/BodyCreationSettings.h>
#include <Jolt/Physics/Collision/ContactListener.h>
#include <Jolt/Physics/Collision/Shape/BoxShape.h>
#include <Jolt/Physics/Collision/Shape/ConvexHullShape.h>
#include <Jolt/Physics/Collision/Shape/OffsetCenterOfMassShape.h>
#include <Jolt/Physics/Collision/Shape/StaticCompoundShape.h>
#include <Jolt/Physics/PhysicsSystem.h>
#include <Jolt/RegisterTypes.h>

namespace ssg {
namespace {

JPH::Vec3 to_jolt(DVec3 v) { return {float(v.x), float(v.y), float(v.z)}; }
JPH::RVec3 to_jolt_place(DVec3 v) { return {v.x, v.y, v.z}; }
JPH::Quat to_jolt(DQuat q) { return JPH::Quat(float(q.x), float(q.y), float(q.z), float(q.w)).Normalized(); }
template <class V> DVec3 from_jolt(V v) { return {double(v.GetX()), double(v.GetY()), double(v.GetZ())}; }

struct OneLayer final : JPH::BroadPhaseLayerInterface {
    JPH::uint GetNumBroadPhaseLayers() const override { return 1; }
    JPH::BroadPhaseLayer GetBroadPhaseLayer(JPH::ObjectLayer) const override { return JPH::BroadPhaseLayer(0); }
};

struct Touch { u32 a, b; DVec3 point, normal; };

struct Listener final : JPH::ContactListener {
    std::vector<Touch> touches;
    std::vector<u64> family;  // pieces of one ship, which pass through each other
    JPH::ValidateResult OnContactValidate(const JPH::Body& a, const JPH::Body& b, JPH::RVec3Arg, const JPH::CollideShapeResult&) override {
        return family[a.GetID().GetIndex()] == family[b.GetID().GetIndex()] ? JPH::ValidateResult::RejectAllContactsForThisBodyPair : JPH::ValidateResult::AcceptAllContactsForThisBodyPair;
    }
    void OnContactAdded(const JPH::Body& a, const JPH::Body& b, const JPH::ContactManifold& m, JPH::ContactSettings&) override {
        touches.push_back({a.GetID().GetIndex(), b.GetID().GetIndex(), from_jolt(m.GetWorldSpaceContactPointOn1(0)), from_jolt(m.mWorldSpaceNormal)});
    }
    void OnContactPersisted(const JPH::Body& a, const JPH::Body& b, const JPH::ContactManifold& m, JPH::ContactSettings& s) override { OnContactAdded(a, b, m, s); }
};

void start_jolt() {
    static std::once_flag once;
    std::call_once(once, [] {
        JPH::RegisterDefaultAllocator();
        if (!JPH::Factory::sInstance) JPH::Factory::sInstance = new JPH::Factory;
        JPH::RegisterTypes();
    });
}

constexpr JPH::uint kMaxBodies = 4096;
constexpr double kTooFast = 50'000;  // m/s: left out of collisions until it slows

}  // namespace

struct Contacts::Impl {
    OneLayer layers;
    JPH::ObjectVsBroadPhaseLayerFilter wide;
    JPH::ObjectLayerPairFilter pairs;
    JPH::TempAllocatorImpl memory{32 * 1024 * 1024};
    JPH::JobSystemSingleThreaded jobs{JPH::cMaxPhysicsJobs};
    struct Made { u32 zone; i32 door; Vec3 at; Quat turn; JPH::ShapeRefC shape; };
    std::map<u64, std::vector<Made>> made;                       // the bodies of a ship, by the content of its file
    std::map<std::tuple<u64, ZoneSet, u32>, JPH::ShapeRefC> shapes;  // put together, by that, the zones that are gone and the doors that are open

    const JPH::Shape* shape(const ShipType& t, const HullState& now) {
        u32 open = 0;
        for (u32 i = 0; i < t.doors.size(); ++i) open |= u32(now.open[i] > 0.5f) << i;
        auto& s = shapes[{t.content_hash, now.gone, open}];
        if (s) return s;
        auto& list = made[t.content_hash];
        if (list.empty()) make(t, list);
        JPH::StaticCompoundShapeSettings all;
        HullState parted;  // a door is bumped into where it is shut or where it is open, whichever is nearer
        for (u32 i = 0; i < t.doors.size(); ++i) parted.open[i] = float(open >> i & 1);
        for (const Made& m : list) {
            if (now.gone.has(m.zone)) continue;
            const Placed p = m.door < 0 ? Placed{} : t.door_place(u32(m.door), parted);
            const Vec3 at = p(m.at);
            const Quat turn = normalized(p.turn * m.turn);
            all.AddShape({at.x, at.y, at.z}, JPH::Quat(turn.x, turn.y, turn.z, turn.w), m.shape);
        }
        const auto whole = all.Create();
        if (whole.HasError()) { log_error("collision shape of {}: {}", t.id, whole.GetError().c_str()); return nullptr; }
        return s = whole.Get();
    }

    void make(const ShipType& t, std::vector<Made>& list) {
        auto add = [&](const SolidBody& body, u32 zone, Vec3 at, Quat turn, i32 door = -1) {
            JPH::Array<JPH::Vec3> points;
            Vec3 low{1e30f, 1e30f, 1e30f}, high = low * -1.f;
            for (const Vec3& p : body.points) {
                points.push_back({p.x, p.y, p.z});
                low = {std::min(low.x, p.x), std::min(low.y, p.y), std::min(low.z, p.z)};
                high = {std::max(high.x, p.x), std::max(high.y, p.y), std::max(high.z, p.z)};
            }
            const Vec3 half = (high - low) * 0.5f, mid = (high + low) * 0.5f;
            const float round = std::min(0.05f, std::min({half.x, half.y, half.z}) * 0.2f);
            const auto one = JPH::ConvexHullShapeSettings(points, round).Create();
            if (!one.HasError()) { list.push_back({zone, door, at, turn, one.Get()}); return; }
            // Too thin for a hull: a box round it.
            const Vec3 least{std::max(half.x, 0.01f), std::max(half.y, 0.01f), std::max(half.z, 0.01f)}, place = at + rotate(turn, mid);
            list.push_back({zone, door, place, turn, new JPH::BoxShape({least.x, least.y, least.z}, std::min(0.05f, std::min({least.x, least.y, least.z}) * 0.5f))});
        };
        // Small gear is bumped into in clusters: one body round the pieces of a zone that lie close together. Shots still tell them apart.
        const float small = std::max(2.5f, t.length_m * 0.045f), cell = small * 2;
        std::map<std::array<int, 4>, SolidBody> clusters;
        for (const auto& b : t.bodies) {
            Vec3 low{1e30f, 1e30f, 1e30f}, high = low * -1.f;
            for (const Vec3& p : b.points) { low = {std::min(low.x, p.x), std::min(low.y, p.y), std::min(low.z, p.z)}; high = {std::max(high.x, p.x), std::max(high.y, p.y), std::max(high.z, p.z)}; }
            const Vec3 size = high - low, mid = (high + low) * 0.5f;
            if (std::max({size.x, size.y, size.z}) > small) { add(b, b.zone, {}, {}); continue; }
            auto& c = clusters[{int(b.zone), int(std::floor(mid.x / cell)), int(std::floor(mid.y / cell)), int(std::floor(mid.z / cell))}];
            c.zone = b.zone;
            c.points.insert(c.points.end(), b.points.begin(), b.points.end());
        }
        for (const auto& [key, c] : clusters) add(c, c.zone, {}, {});
        for (u32 i = 0; i < t.doors.size(); ++i) for (const auto& b : t.doors[i].bodies) add(b, b.zone, {}, {}, i32(i));
        for (const auto& u : t.turrets) for (const auto& b : t.turret_kinds[u.kind].house) add(b, u.zone, u.pos_m, turret_rotation(u.up, u.heading_deg));
    }

    void step(std::vector<Move*>& group, const World& world, std::vector<Impact>& impacts);
};

Contacts::Contacts() { start_jolt(); impl_ = std::make_unique<Impl>(); }
Contacts::~Contacts() = default;

void Contacts::Impl::step(std::vector<Move*>& group, const World& world, std::vector<Impact>& impacts) {
    const double dt = kTickSeconds;
    // Seen from the heaviest body, a capital ship stands still and only the fighters sweep.
    const Move& main = **std::ranges::max_element(group, [](const Move* a, const Move* b) { return a->mass_kg < b->mass_kg || (a->mass_kg == b->mass_kg && a->id > b->id); });
    const DVec3 anchor = main.at0, drift = (main.at1 - main.at0) * (1 / dt);

    JPH::PhysicsSystem physics;  // a new one each time: nothing carries over from tick to tick
    const auto n = JPH::uint(group.size());
    physics.Init(n, 1, std::max(64u, n * 32), std::max(256u, n * 64), layers, wide, pairs);
    physics.SetGravity(JPH::Vec3::sZero());
    JPH::PhysicsSettings settings;
    settings.mConstraintWarmStart = false;
    settings.mUseBodyPairContactCache = false;
    settings.mAllowSleeping = false;
    physics.SetPhysicsSettings(settings);
    Listener listener;
    physics.SetContactListener(&listener);
    auto& space = physics.GetBodyInterfaceNoLock();

    std::vector<JPH::Vec3> speed0(n), spin0(n);
    for (JPH::uint i = 0; i < n; ++i) {
        const Move& m = *group[i];
        const ShipType& type = world.catalog->ships.at(world.reg.get<Ship>(m.e).type);
        const Hull* hull = world.reg.try_get<Hull>(m.e);
        const JPH::Shape* s = shape(type, world.hull_state(m.e, type));
        listener.family.push_back(hull && hull->from.id ? hull->from.id : m.id);
        if (!s) return;
        const JPH::Vec3 com = to_jolt(m.com_m);
        JPH::BodyCreationSettings c(new JPH::OffsetCenterOfMassShape(s, com - s->GetCenterOfMass()), to_jolt_place(m.origin0 - anchor), to_jolt(m.rot0), JPH::EMotionType::Dynamic, 0);
        speed0[i] = to_jolt((m.at1 - m.at0) * (1 / dt) - drift);
        spin0[i] = to_jolt(m.spin_mid);
        c.mLinearVelocity = speed0[i];
        c.mAngularVelocity = spin0[i];
        c.mGravityFactor = 0;
        c.mLinearDamping = c.mAngularDamping = 0;
        c.mMaxLinearVelocity = 100'000;
        c.mMaxAngularVelocity = 100;
        c.mAllowSleeping = false;
        c.mFriction = 0.3f;
        c.mRestitution = 0.2f;
        c.mMotionQuality = type.length_m < 100 ? JPH::EMotionQuality::LinearCast : JPH::EMotionQuality::Discrete;
        c.mOverrideMassProperties = JPH::EOverrideMassProperties::MassAndInertiaProvided;
        c.mMassPropertiesOverride.mMass = float(m.mass_kg);
        const SymMat3& I = m.inertia;
        c.mMassPropertiesOverride.mInertia = JPH::Mat44(JPH::Vec4(float(I.xx), float(I.xy), float(I.xz), 0), JPH::Vec4(float(I.xy), float(I.yy), float(I.yz), 0), JPH::Vec4(float(I.xz), float(I.yz), float(I.zz), 0), JPH::Vec4(0, 0, 0, 1));
        space.CreateBodyWithID(JPH::BodyID(i), c);
        space.AddBody(JPH::BodyID(i), JPH::EActivation::Activate);
    }
    physics.Update(float(dt), 1, &memory, &jobs);

    std::ranges::sort(listener.touches, [](const Touch& a, const Touch& b) { return std::tuple(a.a, a.b, a.point.x, a.point.y, a.point.z) < std::tuple(b.a, b.b, b.point.x, b.point.y, b.point.z); });
    std::vector<char> touched(n);
    std::map<std::pair<u32, u32>, Impact> hits;
    for (const auto& c : listener.touches) {
        const Move &a = *group[c.a], &b = *group[c.b];
        const DVec3 p = anchor + c.point;
        const DVec3 closing = (from_jolt(speed0[c.a]) + cross(a.spin_mid, p - a.at0)) - (from_jolt(speed0[c.b]) + cross(b.spin_mid, p - b.at0));
        const double v = std::max(0.0, dot(closing, c.normal));
        touched[c.a] = touched[c.b] = 1;
        Impact& hit = hits[{c.a, c.b}];
        if (hit.a && v <= hit.speed_mps) continue;
        hit = {a.id, b.id, p, v, 0.5 * a.mass_kg * b.mass_kg / (a.mass_kg + b.mass_kg) * v * v};
    }
    for (JPH::uint i = 0; i < n; ++i) {
        const JPH::BodyID id(i);
        if (touched[i]) {
            Move& m = *group[i];
            m.touched = true;
            m.velocity = m.velocity + from_jolt(space.GetLinearVelocity(id) - speed0[i]);
            m.spin = m.spin + from_jolt(space.GetAngularVelocity(id) - spin0[i]);
            m.at1 = anchor + drift * dt + from_jolt(space.GetCenterOfMassPosition(id));
            const JPH::Quat q = space.GetRotation(id);
            m.rot1 = normalized(DQuat{q.GetX(), q.GetY(), q.GetZ(), q.GetW()});
        }
        space.RemoveBody(id);
        space.DestroyBody(id);
    }
    for (const auto& [pair, hit] : hits) if (hit.speed_mps > 0.5) impacts.push_back(hit);
}

std::vector<Impact> Contacts::resolve(std::vector<Move>& moves, const World& world) {
    std::vector<Impact> impacts;
    groups = bodies = 0;
    // Balls around everything, swept along this tick's path, sorted from left to right. Only overlapping ones can touch.
    auto reach = [&](const Move& m) { return m.radius_m + length(m.at1 - m.at0) + 0.1; };
    if (order_.size() != moves.size()) { order_.resize(moves.size()); for (u32 i = 0; i < order_.size(); ++i) order_[i] = i; }
    std::vector<double> left(moves.size());
    for (size_t i = 0; i < moves.size(); ++i) left[i] = moves[i].radius_m > 0 ? moves[i].origin0.x - reach(moves[i]) : 1e300;
    std::ranges::sort(order_, [&](u32 a, u32 b) { return left[a] < left[b] || (left[a] == left[b] && a < b); });

    auto family = [&](const Move& m) { const Hull* h = world.reg.try_get<Hull>(m.e); return h && h->from.id ? h->from.id : m.id; };
    std::vector<u32> owner(moves.size());
    for (u32 i = 0; i < owner.size(); ++i) owner[i] = i;
    auto root = [&](u32 i) { while (owner[i] != i) i = owner[i] = owner[owner[i]]; return i; };
    bool any = false;
    for (size_t k = 0; k < order_.size(); ++k) {
        const Move& a = moves[order_[k]];
        if (a.radius_m <= 0) break;
        const double ra = reach(a);
        if (length(a.velocity) > kTooFast) continue;
        for (size_t j = k + 1; j < order_.size() && left[order_[j]] <= a.origin0.x + ra; ++j) {
            const Move& b = moves[order_[j]];
            const DVec3 d = a.origin0 - b.origin0;
            const double r = a.radius_m + b.radius_m + length((a.at1 - a.at0) - (b.at1 - b.at0)) + 0.2;
            if (dot(d, d) > r * r || length(b.velocity) > kTooFast || family(a) == family(b)) continue;
            const u32 x = root(order_[k]), y = root(order_[j]);
            owner[std::max(x, y)] = std::min(x, y);
            any = true;
        }
    }
    if (!any) return impacts;
    std::map<u32, std::vector<Move*>> found;
    for (u32 i = 0; i < moves.size(); ++i) if (moves[i].radius_m > 0 && length(moves[i].velocity) <= kTooFast) found[root(i)].push_back(&moves[i]);
    for (auto& [first, group] : found) {
        if (group.size() < 2) continue;
        if (group.size() > kMaxBodies) { log_warn("{} bodies in one group: too many to collide", group.size()); continue; }
        ++groups;
        bodies += u32(group.size());
        impl_->step(group, world, impacts);
    }
    return impacts;
}

}  // namespace ssg
