#pragma once
#include "MeshData.h"
#include <string>

namespace bio
{
std::string validateMesh(const MeshData& mesh);
std::string checkDeformation(const MeshData& mesh, const Positions& candidate, double minimumQuality);
}
