#pragma once
#include "MeshData.h"
#include <span>

namespace bio
{
// Use the same node indices for both geometries. Empty selection includes all cells.
double sectionArea(const MeshData& mesh, std::span<const Eigen::Vector3d> points,
                   double z, std::span<const std::size_t> region = {});
}
