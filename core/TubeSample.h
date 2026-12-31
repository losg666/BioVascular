#pragma once
#include "MeshData.h"

namespace bio
{
MeshData makeTubeSample(std::size_t layers = 16);
inline constexpr std::size_t tubeSectors = 24, tubeLayers = 16, tubeLumenRings = 4;
MeshData makeHollowTube(double innerRadius, double thickness, std::size_t layers = tubeLayers,
                        std::size_t sectors = tubeSectors);
MeshData makeTubeLumen(const MeshData& wall, std::size_t layers = tubeLayers,
                       std::size_t sectors = tubeSectors, std::size_t rings = tubeLumenRings);
}
