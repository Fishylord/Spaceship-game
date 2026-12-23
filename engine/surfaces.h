// The texture that every hull is made of: brushed and dented metal, scratches, chips and grime. Made from noise at the start, not from files,
// and without seams, so that it can be laid over a ship of any size.
#pragma once
#include "engine/gpu.h"

namespace ssg {

// Red and green: how the surface leans, across and along; blue: scratches and chips, where metal shows; alpha: grime. With all its smaller sizes.
nvrhi::TextureHandle make_metal(nvrhi::IDevice* device, nvrhi::ICommandList* cmd);

}  // namespace ssg
