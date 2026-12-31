#include "TubeSample.h"
#include "BranchSample.h"
#include "MeshQuality.h"
#include <numbers>
#include <cmath>
#include <stdexcept>

namespace bio
{
std::vector<double> WallLayers::offsets(double thickness) const
{
    if (count < 1 || count > 16 || !(growth >= 1 && growth <= 2) ||
        !(thickness > 0 && std::isfinite(thickness)))
        throw std::invalid_argument("Invalid wall layer parameters");
    // Normalize cumulative widths so reversing the grading preserves both surfaces.
    std::vector<double> distance(count + 1);
    for (int i = 0; i < count; ++i)
        distance[i+1] = distance[i] + std::pow(growth, reverse ? count-1-i : i);
    const double total = distance.back();
    for (auto& value : distance)
        value = thickness * (value / total);
    return distance;
}

bool validWallLayers(const MeshData& mesh, std::size_t wallPoints, std::size_t width)
{
    if (width < 2 || !wallPoints || wallPoints > mesh.points.size() || wallPoints % width)
        return false;
    // Project each layer onto its own column, including oblique junction columns.
    for (std::size_t i = 0; i < wallPoints; i += width)
    {
        const auto axis = mesh.points[i+width-1] - mesh.points[i];
        for (std::size_t j = i+1; j < i+width; ++j)
            if (!((mesh.points[j]-mesh.points[j-1]).dot(axis) > 0))
                return false;
    }
    for (std::size_t i = 0; i < mesh.cells.size(); ++i)
        if ((mesh.vessel.empty() || mesh.vessel[i].region == 2) &&
            !(evaluateQuality(mesh.tetrahedron(i)).scaledJacobian > 0))
            return false;
    return true;
}

std::size_t wallStride(const MeshData& wall)
{
    constexpr auto branchColumns = 3 * branchHalfSectors - 1 + 6 * branchLayers * branchHalfSectors;
    const auto columns = wall.branchPorts.empty() ? (tubeLayers+1)*tubeSectors : branchColumns;
    const auto width = wall.points.size() / columns;
    if (width < 2 || width > 17 || width * columns != wall.points.size())
        throw std::invalid_argument("Invalid generated wall layout");
    return width;
}

MeshData makeTubeSample(std::size_t layers)
{
    constexpr std::size_t sectors = 16;
    constexpr std::size_t stride = sectors + 1;
    MeshData mesh;
    mesh.points.reserve((layers + 1) * stride);
    mesh.cells.reserve(layers * sectors * 3);
    for (std::size_t k = 0; k <= layers; ++k)
    {
        const double z = 0.375 * k;
        mesh.points.emplace_back(0, 0, z);
        for (std::size_t i = 0; i < sectors; ++i)
        {
            const double angle = 2 * std::numbers::pi * i / sectors;
            mesh.points.emplace_back(std::cos(angle), std::sin(angle), z);
        }
    }

    // Use the same diagonal on each shared radial face, including the seam.
    for (std::size_t k = 0; k < layers; ++k)
    {
        const auto a = k * stride;
        for (std::size_t i = 0; i < sectors; ++i)
        {
            const auto b = a + i + 1;
            const auto c = a + (i + 1) % sectors + 1;
            mesh.cells.push_back({a, b, c, c + stride});
            mesh.cells.push_back({a, b + stride, b, c + stride});
            mesh.cells.push_back({a, a + stride, b + stride, c + stride});
        }
    }
    mesh.nodeIds.reserve(mesh.points.size());
    mesh.cellIds.reserve(mesh.cells.size());
    for (std::size_t i = 0; i < mesh.points.size(); ++i)
        mesh.nodeIds.push_back(i + 1);
    for (std::size_t i = 0; i < mesh.cells.size(); ++i)
        mesh.cellIds.push_back(i + 1);
    return mesh;
}

MeshData makeHollowTube(double innerRadius, double thickness, std::size_t layers, std::size_t sectors, WallLayers radial)
{
    if (!(innerRadius > 0 && thickness > 0 && layers > 0 && sectors >= 3) || !std::isfinite(innerRadius + thickness))
        throw std::invalid_argument("Invalid hollow tube dimensions or resolution");

    const auto offsets = radial.offsets(thickness);
    const auto width = offsets.size();
    const std::size_t stride = sectors * width;
    MeshData mesh;
    for (std::size_t k = 0; k <= layers; ++k)
    {
        for (std::size_t i = 0; i < sectors; ++i)
        {
            const double angle = 2 * std::numbers::pi * i / sectors;
            for (double offset : offsets)
            {
                const double r = innerRadius + offset;
                mesh.points.emplace_back(r * std::cos(angle), r * std::sin(angle), 6.0 * k / layers);
                mesh.nodeIds.push_back(mesh.points.size());
            }
        }
    }

    // Use the same face diagonals across the periodic seam.
    for (std::size_t k = 0; k < layers; ++k)
        for (std::size_t i = 0; i < sectors; ++i)
            for (std::size_t j = 0; j+1 < width; ++j)
            {
                const auto a = k * stride + width * i + j;
                const auto b = k * stride + width * ((i + 1) % sectors) + j;
                const std::size_t ring[] = {a+1, b+1, b, b+stride, a+stride, a+stride+1};
                for (int t = 0; t < 6; ++t)
                {
                    mesh.cells.push_back({a, ring[t], ring[(t+1)%6], b+stride+1});
                    mesh.cellIds.push_back(mesh.cells.size());
                }
            }
    return mesh;
}

MeshData makeTubeLumen(const MeshData& wall, std::size_t layers, std::size_t sectors, std::size_t rings)
{
    const std::size_t stride = 1 + rings * sectors;
    const auto columns = (layers + 1) * sectors;
    const auto width = columns ? wall.points.size() / columns : 0;
    if (layers == 0 || sectors < 3 || rings == 0 || width < 2 || width > 17 ||
        wall.points.size() != columns * width || wall.cells.size() != layers * sectors * (width-1) * 6)
        throw std::invalid_argument("Expected a generated hollow tube");

    // Each concentric ring follows the edited inner contour. The outermost
    // triangles use the same diagonal as the solid's inner boundary.
    MeshData mesh;
    for (std::size_t k = 0; k <= layers; ++k)
    {
        const auto start = width * k * sectors;
        Eigen::Vector3d center = Eigen::Vector3d::Zero();
        for (std::size_t i = 0; i < sectors; ++i)
            center += wall.points[start + width*i];
        center /= sectors;
        // The fixed caps must remain exactly coplanar for boundary tagging.
        // Averaging e.g. 0.006 m can shift the centre by a few ulps.
        if (k == 0 || k == layers)
            center.z() = wall.points[start].z();
        mesh.points.push_back(center);
        for (std::size_t r = 1; r <= rings; ++r)
            for (std::size_t i = 0; i < sectors; ++i)
            {
                const auto& p = wall.points[start + width*i];
                mesh.points.push_back(r == rings ? p : center + (p-center) * (double(r)/rings));
            }
    }
    for (std::size_t k = 0; k < layers; ++k)
        for (std::size_t i = 0; i < sectors; ++i)
        {
            const auto c = k * stride;
            auto a = c + 1 + i, b = c + 1 + (i+1)%sectors;
            mesh.cells.push_back({c, a, b, b+stride});
            mesh.cells.push_back({c, a+stride, a, b+stride});
            mesh.cells.push_back({c, c+stride, a+stride, b+stride});
            for (std::size_t r = 1; r < rings; ++r, a += sectors, b += sectors)
            {
                const auto outer = a + sectors;
                const std::size_t ring[] = {outer, b+sectors, b, b+stride, a+stride, outer+stride};
                for (int t = 0; t < 6; ++t)
                    mesh.cells.push_back({a, ring[t], ring[(t+1)%6], b+stride+sectors});
            }
        }
    for (std::size_t i = 0; i < mesh.points.size(); ++i)
        mesh.nodeIds.push_back(i+1);
    for (std::size_t i = 0; i < mesh.cells.size(); ++i)
    {
        if (!(signedVolume(mesh.tetrahedron(i)) > 0))
            throw std::invalid_argument("Inverted lumen element");
        mesh.cellIds.push_back(i+1);
    }
    return mesh;
}
}
