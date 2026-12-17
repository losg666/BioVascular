#include "MeshRegions.h"

namespace bio
{
namespace
{
std::size_t root(std::vector<std::size_t>& parents, std::size_t i)
{
    while (parents[i] != i)
    {
        parents[i] = parents[parents[i]];
        i = parents[i];
    }
    return i;
}
}

std::vector<MeshRegion> connectedRegions(const MeshData& mesh, double startZ, double endZ)
{
    const auto count = mesh.points.size();
    std::vector<std::size_t> parents(count, count);
    // Fixed end planes must not join two independently movable branches.
    for (const auto& cell : mesh.cells)
    {
        auto first = count;
        for (auto index : cell)
        {
            const double z = mesh.points[index].z();
            if (z <= startZ || z >= endZ)
                continue;
            if (parents[index] == count)
                parents[index] = index;
            if (first == count)
                first = root(parents, index);
            else
                parents[root(parents, index)] = first;
        }
    }

    std::vector<MeshRegion> regions;
    std::vector<std::size_t> regionOfRoot(count, count);
    for (std::size_t i = 0; i < count; ++i)
    {
        if (parents[i] == count)
            continue;
        auto& group = regionOfRoot[root(parents, i)];
        if (group == count)
        {
            group = regions.size();
            regions.emplace_back();
        }
        regions[group].push_back(i);
    }
    return regions;
}
}
