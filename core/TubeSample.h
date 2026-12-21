#pragma once
#include "MeshData.h"

namespace bio
{
MeshData makeTubeSample(std::size_t layers = 16);
inline constexpr std::size_t tubeSectors = 24, tubeLayers = 16;
MeshData makeHollowTube(double innerRadius, double thickness);
}
