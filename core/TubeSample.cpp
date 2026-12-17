#include "TubeSample.h"
#include <numbers>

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
}
