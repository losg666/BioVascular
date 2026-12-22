#pragma once
#include "MeshData.h"

namespace bio
{
MeshData makeBranchSample();
inline constexpr int branchLayers = 12, branchHalfSectors = 12;
MeshData makeHollowBranch(double trunkRadius, double branchRadius, double thickness, double angleDegrees);
MeshData makeBranchLumen(const MeshData& wall);
}
