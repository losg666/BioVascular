#pragma once
#include "MeshData.h"
#include <string>

namespace bio
{
struct TubeMorph
{
    double startZ;
    double endZ;
    double reduction;
    double minimumQuality;
};

std::string narrowTube(const MeshData& reference, const TubeMorph& settings, MeshData& result);
}
