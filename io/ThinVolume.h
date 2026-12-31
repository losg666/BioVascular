#pragma once
#include "VtkMesh.h"
#include "TubeSample.h"

class vtkPolyData;

namespace bio
{
enum class OffsetSide { Outward, Inward, Both };
enum class ThicknessMode { Uniform, LinearZ, PointData };

struct ThinOptions
{
    WallLayers layers;
    OffsetSide side = OffsetSide::Outward;
    ThicknessMode mode = ThicknessMode::Uniform;
    double thickness = 0.2, endThickness = 0.2;
    int smoothing = 1;
    double edgeLimit = 0; // Optional upper bound in multiples of the shortest incident edge.
    std::vector<std::size_t> selection; // Empty selects all source triangles.
};

struct ThinVolume
{
    VtkMesh mesh;
    double minJacobian = 1, maxEdgeRatio = 1;
    double minThickness = 0, maxThickness = 0;
    std::size_t limited = 0;
};

ThinVolume extrudeSurface(vtkPolyData* source, const ThinOptions& options);
}
