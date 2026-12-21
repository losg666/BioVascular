#pragma once
#include "MeshData.h"

namespace bio
{
MeshData makeTubeSample(std::size_t layers = 16);
MeshData makeHollowTube(double innerRadius, double thickness);
}
