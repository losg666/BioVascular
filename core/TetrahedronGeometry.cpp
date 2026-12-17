#include "TetrahedronGeometry.h"
#include <Eigen/Geometry>

namespace bio
{
double jacobianDeterminant(const Tetrahedron& points)
{
    const Eigen::Vector3d a = points[1] - points[0];
    const Eigen::Vector3d b = points[2] - points[0];
    const Eigen::Vector3d c = points[3] - points[0];
    return a.dot(b.cross(c));
}

double signedVolume(const Tetrahedron& points)
{
    return jacobianDeterminant(points) / 6.0;
}
}
