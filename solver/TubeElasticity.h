#pragma once
#include "MeshData.h"
namespace mfem { class Mesh; }

namespace bio
{
enum TubeBoundary { Inlet = 1, Outlet = 2, Wall = 3, InnerWall = 4, RightOutlet = 5 };

// Generated bifurcations have tagged caps. Straight templates use the Z planes.
mfem::Mesh makeTubeMesh(const MeshData& source, double innerRadius = 0,
                        const MeshData* reference = nullptr);
struct ElasticResult
{
    std::vector<Eigen::Vector3d> displacement;
    std::vector<double> vonMises;
    std::array<double, 2> peaks() const;
};

struct WallInertia
{
    double factor; // density / dt^2
    Positions predictor;
};

ElasticResult solveTension(const MeshData& source, double young, double poisson, double traction,
                           TubeBoundary clamp = Inlet);
ElasticResult solveWallPressure(const MeshData& source, double innerRadius, double young, double poisson,
                                const std::vector<double>& nodalPressure, const MeshData& reference,
                                const std::vector<Eigen::Vector3d>& shear = {}, const WallInertia* inertia = nullptr);
ElasticResult solvePressure(const MeshData& source, double innerRadius, double young,
                            double poisson, double pressure, const MeshData* reference = nullptr);
}
