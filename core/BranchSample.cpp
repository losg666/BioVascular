#include "BranchSample.h"
#include <algorithm>
#include <cmath>

namespace bio
{
MeshData makeBranchSample()
{
    constexpr int n = 6;
    constexpr int layers = 24;
    MeshData mesh;
    std::size_t shared[layers / 2 + 1][n + 1]{};
    for (int side : {-1, 1})
    {
        // Both halves share the trunk seam up to Z = 0. Above it the outlets separate.
        std::size_t grid[layers + 1][n + 1][n + 1];
        for (int k = 0; k <= layers; ++k)
        {
            const double z = (k - layers / 2) * 0.25;
            for (int j = 0; j <= n; ++j)
            {
                for (int i = 0; i <= n; ++i)
                {
                    auto& index = grid[k][j][i];
                    if (side == 1 && i == 0 && z <= 0)
                    {
                        index = shared[k][j];
                        continue;
                    }
                    index = mesh.points.size();
                    if (side == -1 && i == n && z <= 0)
                        shared[k][j] = index;

                    const double u = 2.0 * i / n - 1;
                    const double v = 2.0 * j / n - 1;
                    const double shift = side * (0.5 + 0.4 * std::clamp(z, 0.0, 2.0));
                    // Blend the rectangular junction into a circular cross section on each arm.
                    const double x = z > 0 ? u : shift + u * 0.5;
                    const double roundness = std::min(std::abs(z), 1.0);
                    const double sx = std::lerp(1.0, std::sqrt(1 - v*v/2), roundness);
                    const double sy = std::lerp(1.0, std::sqrt(1 - x*x/2), roundness);
                    const double radius = z > 0 ? 0.5 : 0.5 + 0.5 * roundness;
                    mesh.points.emplace_back(z > 0 ? shift + 0.5 * u * sx : x * sx, radius * v * sy, z);
                    mesh.nodeIds.push_back(index + 1);
                }
            }
        }

        // Split each hexahedron around the same body diagonal to match adjacent faces.
        for (int k = 0; k < layers; ++k)
        {
            for (int j = 0; j < n; ++j)
            {
                for (int i = 0; i < n; ++i)
                {
                    const auto a = grid[k][j][i];
                    const auto b = grid[k+1][j+1][i+1];
                    const std::size_t ring[] = {
                        grid[k][j][i+1], grid[k][j+1][i+1], grid[k][j+1][i],
                        grid[k+1][j+1][i], grid[k+1][j][i], grid[k+1][j][i+1]
                    };
                    for (int t = 0; t < 6; ++t)
                    {
                        mesh.cells.push_back({a, ring[t], ring[(t+1)%6], b});
                        mesh.cellIds.push_back(mesh.cells.size());
                    }
                }
            }
        }
    }
    return mesh;
}
}
