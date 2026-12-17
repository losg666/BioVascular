#include "TubeMorph.h"
#include "BernsteinBasis.h"
#include "MeshQuality.h"
#include <Eigen/Geometry>

namespace bio
{
std::string narrowTube(const MeshData& reference, const TubeMorph& settings, MeshData& result)
{
    if (!(settings.startZ < settings.endZ) || !(settings.reduction > 0 && settings.reduction <= 1)
        || !(settings.minimumQuality >= 0 && settings.minimumQuality <= 1))
        return "Invalid interval, reduction or quality limit";

    Eigen::AlignedBox3d bounds;
    for (const auto& point : reference.points)
        bounds.extend(point);
    const Eigen::Vector2d center = bounds.center().head<2>();
    auto candidate = reference;
    bool moved = false;
    for (auto& point : candidate.points)
    {
        if (point.z() <= settings.startZ || point.z() >= settings.endZ)
            continue;

        // A 2 x 2 x 3 FFD lattice with a radial displacement on its middle plane.
        // The two linear directions reproduce X/Y exactly. B1(0.5) is 0.5.
        const double u = (point.z() - settings.startZ) / (settings.endZ - settings.startZ);
        const double factor = 2 * settings.reduction * bernsteinBasis(2, u)[1];
        const Eigen::Vector2d delta = factor * (point.head<2>() - center);
        point.head<2>() -= delta;
        moved |= !delta.isZero(0);
    }
    if (!moved)
        return "No movable nodes in this interval";

    // Check every incident tetrahedron, including cells crossing the interval boundary.
    for (std::size_t i = 0; i < candidate.cells.size(); ++i)
    {
        const auto before = reference.tetrahedron(i);
        const auto after = candidate.tetrahedron(i);
        if (before == after)
            continue;
        const auto base = evaluateQuality(before);
        const auto q = evaluateQuality(after);
        if (base.degenerate || q.degenerate)
            return "Degenerate cell " + std::to_string(reference.cellIds[i]);
        if ((base.determinant < 0) != (q.determinant < 0))
            return "Orientation change at cell " + std::to_string(reference.cellIds[i]);
        if (std::abs(q.scaledJacobian) < settings.minimumQuality)
            return "Below quality limit at cell " + std::to_string(reference.cellIds[i]);
    }
    result = std::move(candidate);
    return {};
}
}
