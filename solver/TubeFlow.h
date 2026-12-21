#pragma once
#include "MeshData.h"

namespace bio
{
struct FlowResult
{
    MeshData lumen;
    std::vector<Eigen::Vector3d> velocity;
    std::vector<double> pressure;
    std::vector<double> wallPressure;
    std::vector<Eigen::Vector3d> wallShear;
    std::vector<double> shearMagnitude;
    double rigidFlow = 0;
    double residual = 0;
    int iterations = 0;
    int picardIterations = 0;
    double inletFlow = 0;
    double outletFlow = 0;
};

FlowResult solveNavierStokes(const MeshData& wall, double inlet, double outlet, double viscosity, double density);
FlowResult solveStokes(const MeshData& wall, double inlet, double outlet, double viscosity);
}
