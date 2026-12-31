#pragma once
#include "TubeSample.h"
#include <optional>

namespace bio
{
struct VesselLesion
{
    double center, width; // Fractions of centerline arc length; width is the full affected length.
    double radiusChange;  // Positive for dilation, negative for stenosis.
    std::optional<double> azimuth; // Radians in the transported section frame; empty is concentric.
};

struct VesselSection
{
    double fraction, area;
    Eigen::Vector3d center, tangent;
};

struct CenterlineVessel
{
    MeshData mesh;
    std::vector<VesselSection> sections;
    double length, lumenVolume, minimumJacobian;
};

MeshData makeTaggedTube(double radius, double thickness, std::size_t layers,
                        std::size_t sectors, std::size_t rings, WallLayers radial = {});

CenterlineVessel makeCenterlineVessel(const Positions& control, double radius, double thickness,
                                    const std::vector<VesselLesion>& lesions, WallLayers radial = {});
}
