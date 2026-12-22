#include "MeshValidation.h"
#include "TubeMorph.h"
#include "FfdCage.h"

namespace bio
{
std::string narrowTube(const MeshData& reference, const TubeMorph& settings, MeshData& result)
{
    if (!(settings.reduction > 0 && settings.reduction <= 1))
        return "Invalid radius reduction";
    FfdCage cage;
    if (!cage.bind(reference.points, settings.startZ, settings.endZ, settings.region))
        return "No movable nodes in this interval";

    auto middle = cage.plane(1);
    const Eigen::Vector3d center = (middle[0] + middle[2]) * 0.5;
    // The middle Bernstein weight peaks at 0.5, so the control displacement is doubled.
    for (auto& control : middle)
        control += (2 * settings.reduction) * (center - control);
    auto points = cage.deform(middle);
    if (points == reference.points)
        return "No movable nodes in this interval";
    const auto error = checkDeformation(reference, points, settings.minimumQuality);
    if (!error.empty())
        return error;
    result = reference;
    result.points = std::move(points);
    return {};
}
}
