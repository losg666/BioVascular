#pragma once
#include "TubeSample.h"

namespace bio
{
MeshData makeBranchSample();
inline constexpr int branchLayers = 12, branchHalfSectors = 12;
MeshData makeHollowBranch(double trunkRadius, double branchRadius, double thickness, double angleDegrees, WallLayers radial = {});
MeshData makeBranchLumen(const MeshData& wall);
}
