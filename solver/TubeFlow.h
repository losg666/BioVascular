#pragma once
#include "MeshData.h"
#include <atomic>

namespace bio
{
struct MagneticField
{
    Eigen::Vector3d tesla = Eigen::Vector3d::Zero();
    double conductivity = 0.7;
};

struct SolveProgress
{
    std::atomic<bool> cancelled{false};
    std::atomic<int> wallStep{0}, flowStep{0};
    std::atomic<double> wallResidual{0}, velocityResidual{0}, forceResidual{0};
};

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
    double velocityResidual = 0;
    double forceResidual = 0;
    int iterations = 0;
    int picardIterations = 0;
    double inletFlow = 0;
    double outletFlow = 0;
};

FlowResult solveNavierStokes(const MeshData& wall, double inlet, double outlet, double viscosity, double density,
                             const MagneticField& magnetic = {}, SolveProgress* progress = nullptr);
FlowResult solveStokes(const MeshData& wall, double inlet, double outlet, double viscosity);
}
