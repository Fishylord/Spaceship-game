// Checks that a library was built the way the design needs it.
#include <doctest/doctest.h>

#include <Jolt/Jolt.h>
#include <Jolt/Core/Factory.h>
#include <Jolt/Core/JobSystemSingleThreaded.h>
#include <Jolt/Core/TempAllocator.h>
#include <Jolt/Physics/Body/BodyCreationSettings.h>
#include <Jolt/Physics/Collision/Shape/SphereShape.h>
#include <Jolt/Physics/PhysicsSystem.h>
#include <Jolt/RegisterTypes.h>

TEST_CASE("Jolt keeps positions in 64-bit (decision D-004)") {
    static_assert(sizeof(JPH::Real) == 8);
    JPH::RegisterDefaultAllocator();
    JPH::Factory::sInstance = new JPH::Factory;
    JPH::RegisterTypes();
    {
        struct Layers final : JPH::BroadPhaseLayerInterface {
            JPH::uint GetNumBroadPhaseLayers() const override { return 1; }
            JPH::BroadPhaseLayer GetBroadPhaseLayer(JPH::ObjectLayer) const override { return JPH::BroadPhaseLayer(0); }
        } layers;
        const JPH::ObjectVsBroadPhaseLayerFilter wide;
        const JPH::ObjectLayerPairFilter pairs;
        JPH::PhysicsSystem physics;
        physics.Init(16, 0, 16, 16, layers, wide, pairs);
        physics.SetGravity(JPH::Vec3::sZero());
        JPH::BodyCreationSettings settings(new JPH::SphereShape(1), JPH::RVec3(1.0e10, 0, 0), JPH::Quat::sIdentity(), JPH::EMotionType::Dynamic, 0);
        settings.mLinearVelocity = JPH::Vec3(1, 0, 0);
        settings.mLinearDamping = 0;
        auto& bodies = physics.GetBodyInterface();
        const JPH::BodyID id = bodies.CreateAndAddBody(settings, JPH::EActivation::Activate);
        JPH::TempAllocatorMalloc memory;
        JPH::JobSystemSingleThreaded jobs(64);
        for (int i = 0; i < 60; ++i) physics.Update(1.0f / 60, 1, &memory, &jobs);
        // At ten million kilometres a 32-bit position could only move in steps of 1,024 m.
        CHECK(bodies.GetPosition(id).GetX() - 1.0e10 == doctest::Approx(1.0).epsilon(0.001));
        bodies.RemoveBody(id);
        bodies.DestroyBody(id);
    }
    JPH::UnregisterTypes();
    delete JPH::Factory::sInstance;
    JPH::Factory::sInstance = nullptr;
}
