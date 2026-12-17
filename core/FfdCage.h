#pragma once
#include "MeshData.h"
#include <span>
#include <string>

namespace bio
{
using Positions = std::vector<Eigen::Vector3d>;
using ControlPlane = std::array<Eigen::Vector3d, 4>;

// The two end planes stay fixed. Only the four middle controls contribute displacements.
class FfdCage
{
public:
    bool bind(const Positions& points, double startZ, double endZ,
              std::span<const std::size_t> region = {});
    const ControlPlane& plane(int layer) const { return planes.at(layer); }
    // The returned buffer is reused on each preview. Copy it only when committing.
    const Positions& deform(const ControlPlane& middle);
    std::span<const std::size_t> activeNodes() const { return indices; }

private:
    std::array<ControlPlane, 3> planes;
    Positions preview;
    std::vector<std::size_t> indices;
    Positions reference;
    std::vector<Eigen::Vector4d> weights;
};

std::string checkDeformation(const MeshData& mesh, const Positions& candidate, double minimumQuality);
}
