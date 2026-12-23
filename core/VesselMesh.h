#pragma once
#include "MeshData.h"
#include <string>

namespace bio
{
using Face = std::array<std::size_t, 3>;
Face oppositeFace(const TetCell& cell, int opposite);
std::string validateVessel(const MeshData& mesh);
std::vector<int> outletTags(const MeshData& mesh);
double inletRadius(const MeshData& mesh);
bool hasSolid(const MeshData& mesh);

struct VesselDomain
{
    MeshData mesh;
    std::vector<std::size_t> nodes, cells; // subdomain to original mesh
};
VesselDomain extractDomain(const MeshData& source, int region);
}
