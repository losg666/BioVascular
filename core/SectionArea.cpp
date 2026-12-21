#include "SectionArea.h"
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace bio
{
namespace
{
double triangle(const Eigen::Vector2d& a, const Eigen::Vector2d& b, const Eigen::Vector2d& c)
{
    return 0.5 * std::abs((b.x()-a.x())*(c.y()-a.y()) - (b.y()-a.y())*(c.x()-a.x()));
}
}

double sectionArea(const MeshData& mesh, std::span<const Eigen::Vector3d> points,
                   double z, std::span<const std::size_t> region)
{
    if (points.size() != mesh.points.size() || !std::isfinite(z))
        throw std::invalid_argument("Invalid section coordinates");
    std::vector<bool> selected;
    if (!region.empty())
    {
        selected.resize(points.size());
        for (auto i : region)
            selected.at(i) = true;
    }

    // Count a shared coplanar face only from above, except at the top cap.
    double top = -INFINITY;
    for (const auto& p : points)
        top = std::max(top, p.z());

    double area = 0;
    for (const auto& cell : mesh.cells)
    {
        if (!selected.empty() && !selected[cell[0]] && !selected[cell[1]]
            && !selected[cell[2]] && !selected[cell[3]])
            continue;
        std::size_t lower[4], upper[4];
        int n = 0, m = 0;
        for (auto i : cell)
        {
            if (points[i].z() < z || (points[i].z() == z && z != top))
                lower[n++] = i;
            else
                upper[m++] = i;
        }
        if (!n || !m)
            continue;

        // A 2+2 split produces a quad in edge order 00,01,10,11.
        // Its diagonal joins 01 and 10. All other cuts give a triangle.
        Eigen::Vector2d cut[4];
        for (int i = 0; i < n; ++i)
        {
            const auto& a = points[lower[i]];
            for (int j = 0; j < m; ++j)
            {
                const auto& b = points[upper[j]];
                const double t = (z - a.z()) / (b.z() - a.z());
                cut[i*m+j] = a.head<2>() + t * (b.head<2>() - a.head<2>());
            }
        }
        area += triangle(cut[0], cut[1], cut[2]);
        if (n == 2)
            area += triangle(cut[1], cut[2], cut[3]);
    }
    return area;
}
}
