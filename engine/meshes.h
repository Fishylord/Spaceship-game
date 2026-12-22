// Grey boxes for each ship type: the blocks in its ship file, or its hull zones if it has none. Thrown away in M2.
#pragma once
#include "engine/gpu.h"
#include "sim/catalog.h"

namespace ssg {

struct MeshVertex { Vec3 position, normal; u32 colour; };
std::vector<MeshVertex> ship_boxes(const ShipType& type);  // three per triangle

class Meshes {
public:
    explicit Meshes(Gpu& gpu) : gpu_(gpu) {}
    struct Mesh { nvrhi::BufferHandle vertices; u32 count{}; };
    const Mesh& of(const ShipType& type, nvrhi::ICommandList* cmd);  // builds it the first time, and again when the file changes

private:
    Gpu& gpu_;
    std::map<std::string, std::pair<u64, Mesh>> made_;
};

}  // namespace ssg
