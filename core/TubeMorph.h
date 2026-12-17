#pragma once
#include "MeshData.h"
#include <string>
#include <span>

namespace bio
{
struct TubeMorph
{
    double startZ;
    double endZ;
    double reduction;
    double minimumQuality;
    std::span<const std::size_t> region = {};
};

std::string narrowTube(const MeshData& reference, const TubeMorph& settings, MeshData& result);
}
