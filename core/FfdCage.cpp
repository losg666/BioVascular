#include "FfdCage.h"
#include "BernsteinBasis.h"
#include "MeshQuality.h"
#include <Eigen/Geometry>
#include <numeric>

namespace bio
{
bool FfdCage::bind(const Positions& points, double startZ, double endZ,
                   std::span<const std::size_t> region)
{
    if (points.empty() || !(endZ > startZ) || !std::isfinite(endZ - startZ))
        return false;
    Eigen::AlignedBox3d box;
    const auto count = region.empty() ? points.size() : region.size();
    for (std::size_t j = 0; j < count; ++j)
    {
        const auto i = region.empty() ? j : region[j];
        if (i >= points.size())
            return false;
        box.extend(points[i]);
    }
    const auto size = box.sizes().eval();
    if (!(size.x() > 0 && size.y() > 0) || !size.allFinite())
        return false;

    const double levels[] = {startZ, std::midpoint(startZ, endZ), endZ};
    for (int layer = 0; layer < 3; ++layer)
    {
        const auto& low = box.min();
        const auto& high = box.max();
        planes[layer] = {{{low.x(), low.y(), levels[layer]}, {high.x(), low.y(), levels[layer]},
                          {high.x(), high.y(), levels[layer]}, {low.x(), high.y(), levels[layer]}}};
    }
    preview = points;
    indices.clear();
    reference.clear();
    weights.clear();
    for (std::size_t j = 0; j < count; ++j)
    {
        const auto i = region.empty() ? j : region[j];
        if (points[i].z() > startZ && points[i].z() < endZ)
            indices.push_back(i);
    }
    reference.reserve(indices.size());
    weights.reserve(indices.size());
    for (auto i : indices)
    {
        const auto& point = points[i];
        const double u = (point.x() - box.min().x()) / size.x();
        const double v = (point.y() - box.min().y()) / size.y();
        const double w = (point.z() - startZ) / (endZ - startZ);
        const double middle = bernsteinBasis(2, w)[1];
        reference.push_back(point);
        weights.push_back(middle * Eigen::Vector4d((1-u)*(1-v), u*(1-v), u*v, (1-u)*v));
    }
    return !indices.empty();
}

const Positions& FfdCage::deform(const ControlPlane& middle)
{
    Eigen::Matrix<double, 3, 4> delta;
    for (int i = 0; i < 4; ++i)
        delta.col(i) = middle[i] - planes[1][i];
    for (std::size_t i = 0; i < indices.size(); ++i)
        preview[indices[i]] = reference[i] + delta * weights[i];
    return preview;
}

std::string checkDeformation(const MeshData& mesh, const Positions& candidate, double minimumQuality)
{
    if (candidate.size() != mesh.points.size() || !(minimumQuality >= 0 && minimumQuality <= 1))
        return "Invalid deformation size or quality limit";
    for (const auto& p : candidate)
        if (!p.allFinite())
            return "Non-finite coordinates";

    // Cells crossing a fixed plane still need validation when just one node moved.
    for (std::size_t i = 0; i < mesh.cells.size(); ++i)
    {
        const auto& c = mesh.cells[i];
        const Tetrahedron after{candidate[c[0]], candidate[c[1]], candidate[c[2]], candidate[c[3]]};
        const auto before = mesh.tetrahedron(i);
        if (before == after)
            continue;
        const auto base = evaluateQuality(before);
        const auto q = evaluateQuality(after);
        if (base.degenerate || q.degenerate)
            return "Degenerate cell " + std::to_string(mesh.cellIds[i]);
        if ((base.determinant < 0) != (q.determinant < 0))
            return "Orientation change at cell " + std::to_string(mesh.cellIds[i]);
        if (std::abs(q.scaledJacobian) < minimumQuality)
            return "Below quality limit at cell " + std::to_string(mesh.cellIds[i]);
    }
    return {};
}
}
