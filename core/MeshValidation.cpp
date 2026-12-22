#include "MeshQuality.h"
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
