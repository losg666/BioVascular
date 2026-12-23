#include "VesselMesh.h"
#include "MeshQuality.h"
#include "MeshValidation.h"
#include <Eigen/Geometry>
#include <algorithm>
#include <map>
#include <numbers>
#include <set>
#include <stdexcept>

namespace bio
{
Face oppositeFace(const TetCell& cell, int opposite)
{
    Face face{cell[(opposite+1)%4], cell[(opposite+2)%4], cell[(opposite+3)%4]};
    std::sort(face.begin(), face.end());
    return face;
}

std::vector<int> outletTags(const MeshData& mesh)
{
    std::set<int> tags;
    for (const auto& cell : mesh.vessel)
        for (int tag : cell.faces)
            if (tag >= 10)
                tags.insert(tag);
    return {tags.begin(), tags.end()};
}

bool hasSolid(const MeshData& mesh)
{
    for (const auto& cell : mesh.vessel)
        if (cell.region == 2)
            return true;
    return false;
}

double inletRadius(const MeshData& mesh)
{
    double area = 0;
    for (std::size_t i = 0; i < mesh.vessel.size(); ++i)
        for (int j = 0; j < 4; ++j)
            if (mesh.vessel[i].faces[j] == 1)
            {
                const auto [a,b,c] = oppositeFace(mesh.cells[i], j);
                area += (mesh.points[b]-mesh.points[a]).cross(mesh.points[c]-mesh.points[a]).norm()/2;
            }
    return std::sqrt(area/std::numbers::pi);
}

std::string validateVessel(const MeshData& mesh)
{
    if (auto error = validateMesh(mesh); !error.empty())
        return error;
    if (mesh.vessel.size() != mesh.cells.size())
        return "Incomplete vessel tags";
    struct Owner { int region, tag; std::size_t cell, opposite; };
    std::map<Face, Owner> faces;
    std::set<int> tags;
    std::set<std::size_t> noSlip;
    std::vector<std::vector<std::size_t>> adjacent(mesh.cells.size());
    // Check both sides before MFEM builds faces. A conforming interface
    // has exactly one owner in each region and tag 4 on both sides.
    for (std::size_t i = 0; i < mesh.cells.size(); ++i)
    {
        if (evaluateQuality(mesh.tetrahedron(i)).degenerate)
            return "Degenerate cell " + std::to_string(mesh.cellIds[i]);
        const auto& cell = mesh.vessel[i];
        if (cell.region != 1 && cell.region != 2)
            return "Invalid vessel region";
        for (int j = 0; j < 4; ++j)
        {
            const auto face = oppositeFace(mesh.cells[i], j);
            const int tag = cell.faces[j];
            auto [it, first] = faces.emplace(face, Owner{cell.region, tag, i, mesh.cells[i][j]});
            if (first)
                continue;
            auto& other = it->second;
            if (!other.region || tag != other.tag || tag != (other.region == cell.region ? 0 : 4))
                return "Invalid vessel interface or interior face";
            const auto& x = mesh.points;
            const auto normal = (x[face[1]]-x[face[0]]).cross(x[face[2]]-x[face[0]]);
            if ((normal.dot(x[other.opposite]-x[face[0]]) > 0) ==
                (normal.dot(x[mesh.cells[i][j]]-x[face[0]]) > 0))
                return "Invalid vessel interface or interior face";
            if (tag == 4)
            {
                tags.insert(tag);
                noSlip.insert(face.begin(), face.end());
            }
            else
            {
                adjacent[i].push_back(other.cell);
                adjacent[other.cell].push_back(i);
            }
            other.region = 0;
        }
    }
    const bool solid = hasSolid(mesh);
    for (const auto& [face, owner] : faces)
    {
        if (!owner.region)
            continue;
        const int tag = owner.tag;
        if (owner.region == 1)
        {
            if (tag != 1 && tag != 3 && tag < 10)
                return "Invalid vessel boundary";
            if (tag == 3)
                noSlip.insert(face.begin(), face.end());
        }
        else if (tag != 2 && tag != 3)
            return "Invalid vessel boundary";
        tags.insert(tag);
    }
    if (!tags.contains(1) || *tags.rbegin() < 10 || noSlip.empty() ||
        (solid && (!tags.contains(2) || !tags.contains(4))))
        return "Missing vessel boundary";
    // Each connected domain needs a pressure reference or a mechanical support.
    std::vector<bool> visited(mesh.cells.size());
    for (std::size_t i = 0; i < visited.size(); ++i)
    {
        if (visited[i])
            continue;
        std::vector<std::size_t> pending{i};
        std::set<int> boundary;
        visited[i] = true;
        while (!pending.empty())
        {
            const auto k = pending.back();
            pending.pop_back();
            for (int tag : mesh.vessel[k].faces)
                boundary.insert(tag);
            for (auto n : adjacent[k])
                if (!visited[n])
                {
                    visited[n] = true;
                    pending.push_back(n);
                }
        }
        if (mesh.vessel[i].region == 1 ? (!boundary.contains(1) || *boundary.rbegin() < 10 ||
            (!boundary.contains(3) && !boundary.contains(4))) : (!boundary.contains(2) || !boundary.contains(4)))
            return "Missing vessel boundary";
    }
    std::set<int> open;
    for (const auto& [face, owner] : faces)
        if (owner.region == 1 && (owner.tag == 1 || owner.tag >= 10))
            for (auto node : face)
                if (!noSlip.contains(node))
                    open.insert(owner.tag);
    if (open.size() != outletTags(mesh).size()+1)
        return "Vessel port has no free velocity node";
    return {};
}

VesselDomain extractDomain(const MeshData& source, int region)
{
    VesselDomain part;
    auto& mesh = part.mesh;
    std::vector<std::size_t> local(source.points.size(), source.points.size());
    for (std::size_t i = 0; i < source.cells.size(); ++i)
    {
        if (source.vessel.at(i).region != region)
            continue;
        auto cell = source.cells[i];
        for (auto& n : cell)
        {
            if (local.at(n) == source.points.size())
            {
                local[n] = mesh.points.size();
                part.nodes.push_back(n);
                mesh.points.push_back(source.points[n]);
                mesh.nodeIds.push_back(source.nodeIds.at(n));
            }
            n = local[n];
        }
        part.cells.push_back(i);
        mesh.cells.push_back(cell);
        mesh.cellIds.push_back(source.cellIds.at(i));
        mesh.vessel.push_back(source.vessel[i]);
    }
    if (part.cells.empty())
        throw std::invalid_argument("Missing vessel region");
    return part;
}
}
