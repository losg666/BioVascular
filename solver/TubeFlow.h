#pragma once
#include "MeshData.h"
#include <atomic>

namespace bio
{
struct OutletPressures
{
    OutletPressures(double common) : left(common), right(common) {}
    OutletPressures(double leftPa, double rightPa) : left(leftPa), right(rightPa) {}
    double left, right;
};

struct MagneticField
{
    Eigen::Vector3d tesla = Eigen::Vector3d::Zero();
    double conductivity = 0.7;
};

struct SolveProgress
{
    std::atomic<bool> cancelled{false};
    std::atomic<int> timeStep{0}, wallStep{0}, flowStep{0};
    std::atomic<double> wallResidual{0}, velocityResidual{0}, forceResidual{0};
};

struct PulseSettings
{
    double heartRate = 75; // beats/min
    double amplitude = 0;  // Pa
    double maxStep = 0.05; // seconds
    int cycles = 1;
    int saveEvery = 1;
};

struct FlowResult
{
    double time = 0;
    MeshData lumen;
    std::vector<Eigen::Vector3d> velocity;
    std::vector<double> pressure;
    std::vector<double> wallPressure;
    std::vector<Eigen::Vector3d> wallShear;
    std::vector<double> shearMagnitude;
    std::vector<std::array<int, 3>> wettedFaces;
    double rigidFlow = 0;
    double residual = 0;
    double velocityResidual = 0;
    double forceResidual = 0;
    int iterations = 0;
    int picardIterations = 0;
    double inletFlow = 0;
    double outletFlow = 0;
    double leftFlow = 0, rightFlow = 0;
};

std::vector<FlowResult> solvePulsatile(const MeshData& wall, double meanInlet, OutletPressures outlet,
                                       double viscosity, double density, const PulseSettings& pulse,
                                       SolveProgress* progress = nullptr);
FlowResult solveNavierStokes(const MeshData& wall, double inlet, OutletPressures outlet, double viscosity, double density,
                             const MagneticField& magnetic = {}, SolveProgress* progress = nullptr);
FlowResult solveStokes(const MeshData& wall, double inlet, OutletPressures outlet, double viscosity);
}
