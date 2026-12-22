// Ship models. Detailed ones are made by tools/blender and lie outside the project, in <build folder>/../assets.
// A ship without one, or one far away, is drawn as plain boxes from its ship file.
#pragma once
#include "engine/gpu.h"
#include "sim/catalog.h"

#include <filesystem>

namespace ssg {

struct MeshVertex { Vec3 position; u32 normal, colour, surface; };  // colour: red, green, blue, openness. surface: roughness, metal, glow, plates
std::vector<MeshVertex> ship_boxes(const ShipType& type);  // three per triangle

class Meshes {
public:
    explicit Meshes(Gpu& gpu) : gpu_(gpu) {}
    struct Part { std::string name; u32 first_vertex{}, vertices{}, first_index{}, indices{}; Vec3 low, high; nvrhi::rt::AccelStructHandle rays; };
    struct Placed { u32 part{}; Vec3 at, up; float heading_deg{}, sway_deg{}; };  // turrets, sorted by part
    struct Mesh { nvrhi::BufferHandle vertices, indices; std::vector<Part> parts; std::vector<Placed> placed; };
    struct Ship { Mesh close, distant; bool detailed{}; };
    const Ship& of(const ShipType& type, nvrhi::ICommandList* cmd);  // builds it the first time, and again when its file changes
    Json list() const;

private:
    struct Made { u64 hash{}; std::filesystem::file_time_type time{}; double checked = -1; Ship ship; };
    void upload(Mesh& mesh, const std::string& name, std::span<const std::byte> vertices, std::span<const std::byte> indices, nvrhi::ICommandList* cmd);
    bool load(Mesh& mesh, const std::filesystem::path& file, const std::string& name, nvrhi::ICommandList* cmd);
    Gpu& gpu_;
    std::map<std::string, Made> made_;
};

}  // namespace ssg
