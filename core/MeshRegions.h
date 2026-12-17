#pragma once
#include "MeshData.h"

namespace bio
{
using MeshRegion = std::vector<std::size_t>;

std::vector<MeshRegion> connectedRegions(const MeshData& mesh, double startZ, double endZ);
}
