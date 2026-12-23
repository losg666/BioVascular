#pragma once

#include "TetrahedronGeometry.h"
#include <cstdint>
#include <vector>

namespace bio
{
using Positions = std::vector<Eigen::Vector3d>;
using NodeId = std::int64_t;
using CellId = std::int64_t;
using TetCell = std::array<std::size_t, 4>;
enum class BranchPort : unsigned char { None, Inlet, Left, Right };

struct VesselCell
{
    int region; // 1 lumen, 2 wall
    std::array<int, 4> faces; // opposite each local vertex
    bool operator==(const VesselCell&) const = default;
};

struct MeshData
{
    Positions points;
    std::vector<TetCell> cells;
    // Connectivity uses local indices. External IDs need not be consecutive.
    std::vector<NodeId> nodeIds;
    std::vector<CellId> cellIds;
    // Generated Y meshes retain cap membership as coordinates change.
    std::vector<BranchPort> branchPorts;
    std::vector<VesselCell> vessel;

    Tetrahedron tetrahedron(std::size_t index) const
    {
        const auto& c = cells.at(index);
        return {points.at(c[0]), points.at(c[1]), points.at(c[2]), points.at(c[3])};
    }
};
}
