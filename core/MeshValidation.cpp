#include "MeshValidation.h"
#include <algorithm>
#include <set>
#include <unordered_set>

namespace bio
{
std::string validateMesh(const MeshData& mesh)
{
    if (mesh.points.empty() || mesh.cells.empty())
        return "Empty tetrahedral mesh";
    if (mesh.nodeIds.size() != mesh.points.size() || mesh.cellIds.size() != mesh.cells.size())
        return "ID count does not match mesh size";

    std::unordered_set<NodeId> nodes;
    for (std::size_t i = 0; i < mesh.points.size(); ++i)
    {
        if (!mesh.points[i].allFinite())
            return "Non-finite coordinates at node " + std::to_string(mesh.nodeIds[i]);
        if (!nodes.insert(mesh.nodeIds[i]).second)
            return "Duplicate node ID " + std::to_string(mesh.nodeIds[i]);
    }

    std::unordered_set<CellId> ids;
    std::set<TetCell> connectivity;
    for (std::size_t i = 0; i < mesh.cells.size(); ++i)
    {
        if (!ids.insert(mesh.cellIds[i]).second)
            return "Duplicate cell ID " + std::to_string(mesh.cellIds[i]);

        // Compare a sorted copy so reversed duplicates cannot change the input orientation.
        auto cell = mesh.cells[i];
        std::sort(cell.begin(), cell.end());
        if (cell.back() >= mesh.points.size())
            return "Invalid node index in cell " + std::to_string(mesh.cellIds[i]);
        if (std::adjacent_find(cell.begin(), cell.end()) != cell.end())
            return "Repeated node in cell " + std::to_string(mesh.cellIds[i]);
        if (!connectivity.insert(cell).second)
            return "Duplicate connectivity in cell " + std::to_string(mesh.cellIds[i]);
    }
    return {};
}
}
