#pragma once
#include "MeshData.h"

namespace bio
{
struct WallLayers
{
    int count = 2;
    double growth = 1;
    bool reverse = false;
    std::vector<double> offsets(double thickness) const;
};

// Wall columns precede any lumen-only vertices in generated meshes.
bool validWallLayers(const MeshData& mesh, std::size_t wallPoints, std::size_t width);

// Standard generated walls only. Tagged meshes use explicit face labels.
std::size_t wallStride(const MeshData& wall);
MeshData makeTubeSample(std::size_t layers = 16);
inline constexpr std::size_t tubeSectors = 24, tubeLayers = 16, tubeLumenRings = 4;
MeshData makeHollowTube(double innerRadius, double thickness, std::size_t layers = tubeLayers,
                        std::size_t sectors = tubeSectors, WallLayers radial = {});
MeshData makeTubeLumen(const MeshData& wall, std::size_t layers = tubeLayers,
                       std::size_t sectors = tubeSectors, std::size_t rings = tubeLumenRings);
}
