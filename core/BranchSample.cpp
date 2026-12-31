#include "BranchSample.h"
#include <algorithm>
#include <cmath>
#include <numbers>
#include <stdexcept>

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

static constexpr int half = branchHalfSectors, layers = branchLayers;
static constexpr std::size_t jointNodes = 3 * (3 * half - 1), sectionNodes = 6 * half;

static constexpr std::size_t wallNodes = jointNodes + 3 * layers * sectionNodes;

// All arcs run from +Y to -Y. Only the first arc stores the two poles.
static std::size_t arcNode(std::size_t start, int arc, int i, std::size_t width)
{
    if (arc == 0 || i == 0 || i == half)
        return start + width * i;
    return start + width * (half + 1 + (arc - 1) * (half - 1) + i - 1);
}

static void connectBranch(MeshData& mesh, bool lumen, std::size_t width)
{
    // Keep three fluid rings independent of the solid resolution.
    const auto sectionSize = width * 2 * half;
    const auto jointSize = width * (3 * half - 1);
    mesh.branchPorts.resize(mesh.points.size(), BranchPort::None);
    std::size_t start = jointSize, center = wallNodes;
    for (int port : {0, -1, 1})
    {
        const auto cap = port == 0 ? BranchPort::Inlet : port < 0 ? BranchPort::Left : BranchPort::Right;
        const int joint[] = {port == 1 ? 1 : 0, port == -1 ? 1 : 2};
        for (int k = 1; k <= layers; ++k, start += sectionSize)
        {
            const auto prevCenter = k == 1 ? wallNodes : center;
            ++center;
            if (k == layers)
            {
                std::fill_n(mesh.branchPorts.begin() + start, sectionSize, cap);
                if (lumen)
                    mesh.branchPorts[center] = cap;
            }
            // The trunk uses joint arcs 0/2, the left branch 0/1 and the right 1/2.
            for (int side = 0; side < 2; ++side)
            {
                const auto previous = k == 1 ? 0 : start - sectionSize;
                const int arc = k == 1 ? joint[side] : side;
                for (int i = 0; i < half; ++i)
                {
                    const auto u = arcNode(previous, arc, i, width), v = arcNode(previous, arc, i+1, width);
                    const auto w = arcNode(start, side, i, width), x = arcNode(start, side, i+1, width);
                    if (lumen)
                    {
                        // Fill the axial prism using the same diagonal as the first ring.
                        TetCell prism[] = {{prevCenter,u,v,x}, {prevCenter,w,u,x}, {prevCenter,center,w,x}};
                        for (auto cell : prism)
                        {
                            if (side != (port == 0))
                                std::swap(cell[1], cell[2]);
                            mesh.cells.push_back(cell);
                        }
                    }
                    for (std::size_t j = 0; j+1 < width; ++j)
                    {
                        const std::size_t ring[] = {v, v+1, u+1, w+1, w, x};
                        for (int n = 0; n < 6; ++n)
                        {
                            TetCell cell{u+j, ring[n]+j, ring[(n+1)%6]+j, x+1+j};
                            if (side == (port == 0))
                                std::swap(cell[1], cell[2]);
                            mesh.cells.push_back(cell);
                        }
                    }
                }
            }
        }
    }
    for (std::size_t i = 0; i < mesh.points.size(); ++i)
        mesh.nodeIds.push_back(i + 1);
    for (std::size_t i = 0; i < mesh.cells.size(); ++i)
        mesh.cellIds.push_back(i + 1);
}

MeshData makeHollowBranch(double trunkRadius, double branchRadius, double thickness, double angleDegrees, WallLayers radial)
{
    if (!(trunkRadius > 0 && branchRadius > 0 && thickness > 0 &&
          angleDegrees >= 30 && angleDegrees <= 150 && std::isfinite(trunkRadius + branchRadius + thickness)))
        throw std::invalid_argument("Invalid hollow branch dimensions or included angle");
    const double angle = angleDegrees * std::numbers::pi / 360;
    const double s = std::sin(angle), c = std::cos(angle);
    const double outer = std::max(trunkRadius, branchRadius) + thickness;
    const double transition = outer / s;
    MeshData mesh;
    const auto offsets = radial.offsets(thickness);
    mesh.points.reserve(wallNodes / 3 * offsets.size());

    // Each joint half-ring is shared by two ports. The three cutting planes
    // bisect the angles between the corresponding axes.
    for (int arc = 0; arc < 3; ++arc)
        for (int i = arc ? 1 : 0; i <= half - (arc != 0); ++i)
            for (std::size_t j = 0; j < offsets.size(); ++j)
            {
                const double r = trunkRadius + offsets[j];
                const double phi = std::numbers::pi * i / half;
                const double x = r * std::sin(phi);
                mesh.points.emplace_back((arc - 1) * x, r * std::cos(phi),
                                         arc == 1 ? x / s : -x * std::tan(angle / 2));
            }

    for (int port : {0, -1, 1})
    {
        const Eigen::Vector3d axis(port * s, 0, port ? c : -1);
        const Eigen::Vector3d across(port ? c : 1, 0, -port * s);
        const int joint[] = {port == 1 ? 1 : 0, port == -1 ? 1 : 2};
        for (int k = 1; k <= layers; ++k)
        {
            // First straighten the cut ring, then taper to a circular outlet.
            const double t = std::min(1., k / 4.);
            const double distance = port ? t * transition + std::max(0, k - 4) * outer / 4
                                         : k * outer / 4;
            const double radius = port ? std::lerp(trunkRadius, branchRadius, std::clamp((k - 4.) / 4, 0., 1.))
                                       : trunkRadius;
            for (int side = 0; side < 2; ++side)
                for (int i = side; i <= half - side; ++i)
                    for (std::size_t j = 0; j < offsets.size(); ++j)
                    {
                        const double phi = std::numbers::pi * i / half;
                        const double r = radius + offsets[j];
                        Eigen::Vector3d point = distance * axis + (2 * side - 1) * r * std::sin(phi) * across;
                        point.y() = r * std::cos(phi);
                        if (k < 4)
                            point += (1 - t) * mesh.points[arcNode(0, joint[side], i, offsets.size()) + j].dot(axis) * axis;
                        mesh.points.push_back(point);
                    }
        }
    }
    connectBranch(mesh, false, offsets.size());
    return mesh;
}

MeshData makeBranchLumen(const MeshData& wall)
{
    const auto width = wallStride(wall);
    if (wall.points.size() != wallNodes / 3 * width || wall.branchPorts.size() != wall.points.size())
        throw std::invalid_argument("Invalid branch boundary tags");
    MeshData mesh;
    mesh.points.resize(wallNodes);
    // The junction centre is shared by all three half-disks. Elsewhere
    // use the current inner contour so FFD edits and FSI move the lumen.
    for (std::size_t start = 0; start < wallNodes; )
    {
        const auto count = start ? sectionNodes : jointNodes;
        Eigen::Vector3d mid = Eigen::Vector3d::Zero();
        if (!start)
            mid = (wall.points[0] + wall.points[width*half]) / 2;
        else
        {
            for (std::size_t i = start; i < start + count; i += 3)
                mid += wall.points[i/3*width];
            mid /= 2 * half;
        }
        mesh.points.push_back(mid);
        for (std::size_t i = start; i < start + count; i += 3)
        {
            mesh.points[i] = (2 * mid + wall.points[i/3*width]) / 3;
            mesh.points[i+1] = (mid + 2 * wall.points[i/3*width]) / 3;
            mesh.points[i+2] = wall.points[i/3*width];
        }
        start += count;
    }
    connectBranch(mesh, true, 3);
    for (std::size_t i = 0; i < mesh.cells.size(); ++i)
        if (!(signedVolume(mesh.tetrahedron(i)) > 0))
            throw std::invalid_argument("Inverted lumen element");
    return mesh;
}
}
