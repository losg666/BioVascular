#pragma once

#include <Eigen/Core>
#include <array>

namespace bio
{
using Tetrahedron = std::array<Eigen::Vector3d, 4>;

double jacobianDeterminant(const Tetrahedron& points);
double signedVolume(const Tetrahedron& points);
}
