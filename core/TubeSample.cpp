#include "TubeSample.h"
#include <numbers>
#include <cmath>
#include <stdexcept>

namespace bio
{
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

MeshData makeHollowTube(double innerRadius, double thickness, std::size_t layers)
{
    if (!(innerRadius > 0 && thickness > 0 && layers > 0) || !std::isfinite(innerRadius + thickness))
        throw std::invalid_argument("Expected positive finite radius and wall thickness");

    constexpr std::size_t sectors = tubeSectors, stride = sectors * 3;
    MeshData mesh;
    for (std::size_t k = 0; k <= layers; ++k)
    {
        for (std::size_t i = 0; i < sectors; ++i)
        {
            const double angle = 2 * std::numbers::pi * i / sectors;
            for (int j = 0; j <= 2; ++j)
            {
                const double r = innerRadius + j * thickness / 2;
                mesh.points.emplace_back(r * std::cos(angle), r * std::sin(angle), 6.0 * k / layers);
                mesh.nodeIds.push_back(mesh.points.size());
            }
        }
    }

    // Two radial cells per sector. Use the same face diagonals across the periodic seam.
    for (std::size_t k = 0; k < layers; ++k)
        for (std::size_t i = 0; i < sectors; ++i)
            for (std::size_t j = 0; j < 2; ++j)
            {
                const auto a = k * stride + 3 * i + j;
                const auto b = k * stride + 3 * ((i + 1) % sectors) + j;
                const std::size_t ring[] = {a+1, b+1, b, b+stride, a+stride, a+stride+1};
                for (int t = 0; t < 6; ++t)
                {
                    mesh.cells.push_back({a, ring[t], ring[(t+1)%6], b+stride+1});
                    mesh.cellIds.push_back(mesh.cells.size());
                }
            }
    return mesh;
}

MeshData makeTubeLumen(const MeshData& wall, std::size_t layers)
{
    constexpr std::size_t rings = tubeLumenRings, stride = 1 + rings * tubeSectors;
    if (layers == 0 || wall.points.size() != (layers + 1) * tubeSectors * 3)
        throw std::invalid_argument("Expected a generated hollow tube");

    // Each concentric ring follows the edited inner contour. The outermost
    // triangles use the same diagonal as the solid's inner boundary.
    MeshData mesh;
    for (std::size_t k = 0; k <= layers; ++k)
    {
        const auto start = 3 * k * tubeSectors;
        Eigen::Vector3d center = Eigen::Vector3d::Zero();
        for (std::size_t i = 0; i < tubeSectors; ++i)
            center += wall.points[start + 3*i];
        center /= tubeSectors;
        // The fixed caps must remain exactly coplanar for boundary tagging.
        // Averaging e.g. 0.006 m can shift the centre by a few ulps.
        if (k == 0 || k == layers)
            center.z() = wall.points[start].z();
        mesh.points.push_back(center);
        for (std::size_t r = 1; r <= rings; ++r)
            for (std::size_t i = 0; i < tubeSectors; ++i)
            {
                const auto& p = wall.points[start + 3*i];
                mesh.points.push_back(r == rings ? p : center + (p-center) * (double(r)/rings));
            }
    }
    for (std::size_t k = 0; k < layers; ++k)
        for (std::size_t i = 0; i < tubeSectors; ++i)
        {
            const auto c = k * stride;
            auto a = c + 1 + i, b = c + 1 + (i+1)%tubeSectors;
            mesh.cells.push_back({c, a, b, b+stride});
            mesh.cells.push_back({c, a+stride, a, b+stride});
            mesh.cells.push_back({c, c+stride, a+stride, b+stride});
            for (std::size_t r = 1; r < rings; ++r, a += tubeSectors, b += tubeSectors)
            {
                const auto outer = a + tubeSectors;
                const std::size_t ring[] = {outer, b+tubeSectors, b, b+stride, a+stride, outer+stride};
                for (int t = 0; t < 6; ++t)
                    mesh.cells.push_back({a, ring[t], ring[(t+1)%6], b+stride+tubeSectors});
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
