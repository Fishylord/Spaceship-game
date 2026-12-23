// Ship models: data/ships/<id>/model.mesh, built by tools/models.ps1. A ship without one, or one far away, is drawn as its
// solid shape: the same bodies that shots hit.
#pragma once
#include "engine/gpu.h"
#include "sim/catalog.h"

#include <filesystem>
#include <future>

namespace ssg {

struct MeshVertex { Vec3 position; u32 normal, colour, surface; };  // normal: its fourth byte is the zone, for the ship viewer. colour: red, green, blue, openness. surface: roughness, metal, glow, plates

std::vector<MeshVertex> missile_shape(const std::string& weapon, Vec3 glow);  // three corners per triangle

class Meshes {
public:
    explicit Meshes(Gpu& gpu) : gpu_(gpu) {}
    struct Part { std::string name; u32 first_vertex{}, vertices{}, first_index{}, indices{}; Vec3 low, high; nvrhi::rt::AccelStructHandle rays; };
    struct Split {  // plates across the borders of zones, cut up for shadow rays
        std::future<std::vector<std::pair<u32, std::array<Vec3, 3>>>> made;
        nvrhi::BufferHandle vertices, indices;
        std::vector<std::pair<u32, u32>> zones;
        u32 count{};
    };
    struct Mesh { nvrhi::BufferHandle vertices, indices; std::vector<Part> parts; std::vector<u32> of_kind, guns_of_kind, of_door; std::vector<std::pair<u32, u32>> zones; std::shared_ptr<Split> split; u32 mean_colour = 0xff9a9d9f; };  // parts: the hull, then turrets. of_kind: the house by ShipType::turret_kinds, guns_of_kind: its barrels, 0 without. of_door: by ShipType::doors
    struct Ship { Mesh close, solid; bool detailed{}; u64 triangles{}; };
    // The parts of a hull that has lost zones: pieces of the index list to draw, and what shadow rays search. The triangles of a zone lie together.
    struct Cut { std::vector<std::pair<u32, u32>> ranges; nvrhi::rt::AccelStructHandle rays; double used = 0; };
    const Cut& cut(const Mesh& mesh, ZoneSet gone, nvrhi::ICommandList* cmd);
    const Ship& of(const ShipType& type, nvrhi::ICommandList* cmd);  // builds it the first time, and again when its file changes
    const Mesh& missile(const WeaponType& type, nvrhi::ICommandList* cmd);  // one long, nose forward; see missile_models.cpp
    Json list() const;

private:
    struct Made { u64 hash{}; std::filesystem::file_time_type time{}; double checked = -1; Ship ship; u32 turrets{}; };
    void upload(Mesh& mesh, const std::string& name, std::span<const std::byte> vertices, std::span<const std::byte> indices, nvrhi::ICommandList* cmd);
    bool load(Mesh& mesh, const std::filesystem::path& file, const ShipType& type, nvrhi::ICommandList* cmd);
    Gpu& gpu_;
    std::map<std::string, Made> made_;
    std::map<std::string, Mesh> missiles_;
    std::map<std::pair<nvrhi::IBuffer*, ZoneSet>, Cut> cuts_;
    void sort_by_zone(Mesh& mesh, const ShipType& type, std::span<const std::byte> vertices, std::vector<u32>& indices);
    void finish(Split& s, nvrhi::ICommandList* cmd);
};

}  // namespace ssg
