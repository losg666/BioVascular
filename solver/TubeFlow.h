#pragma once
#include "MeshData.h"
#include <atomic>
#include <optional>

namespace bio
{
struct OutletPressures
{
    OutletPressures(double common) : values{common} {}
    OutletPressures(double left, double right) : values{left, right} {}
    explicit OutletPressures(std::vector<double> pressures) : values(std::move(pressures)) {}
    std::vector<double> values; // ascending outlet tag order, one value broadcasts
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

struct Windkessel
{
    double proximal, distal, compliance; // Pa s/m^3, Pa s/m^3, m^3/Pa
};

struct CarreauYasuda
{
    double zeroViscosity = 0.056, timeConstant = 3.313, exponent = 0.3568, shape = 2;
    double viscosity(double rate, double highShear) const;
};

struct DynamicWall
{
    double radius, young, poisson;
    double density = 1100, relaxation = 0.65, tolerance = 1e-6;
    int maxIterations = 20;
    MeshData reference;
    bool hyperelastic = false;
    double referencePressure = 0; // Pa, pressure sustaining the input geometry
};

struct Artery
{
    double length, radius, speed; // m, m, m/s
    int cells;
};

struct ArteryState
{
    std::vector<double> flow, pressure; // face flows, downstream cell pressures relative to Pref
    double capacitor = 0, reference = 0;
};

struct PulseSettings
{
    double heartRate = 75; // beats/min
    double amplitude = 0;  // Pa
    double maxStep = 0.05; // seconds
    int cycles = 1;
    int saveEvery = 1;
    std::vector<std::pair<double, double>> waveform; // seconds, Pa or m^3/s
    bool prescribeFlow = false;
    std::vector<std::optional<Windkessel>> rcr = std::vector<std::optional<Windkessel>>(2);
    int stepLimit = 0; // Benchmark prefix, preserving the original period and dt
    std::optional<CarreauYasuda> blood;
    std::optional<DynamicWall> wall;
    std::vector<std::optional<Artery>> arteries;
};

struct Section
{
    int tag = 0;
    double area = 0, pressure = 0, flow = 0;
};

struct CycleAnalysis
{
    std::vector<double> tawss, osi, rrt;
    std::optional<double> relativeFlowError, relativePressureError;
};

struct FlowResult
{
    double time = 0;
    std::vector<Section> sections; // inlet followed by outlets in ascending tag order
    std::vector<double> boundaryPressure;
    std::vector<ArteryState> arteries;
    CycleAnalysis cycle; // final frame only
    MeshData lumen;
    std::vector<Eigen::Vector3d> velocity;
    std::vector<double> pressure;
    std::vector<double> wallPressure;
    std::vector<Eigen::Vector3d> wallShear;
    std::vector<double> shearMagnitude;
    std::vector<std::array<int, 3>> wettedFaces;
    std::vector<double> shearRate, apparentViscosity;
    Positions wallDisplacement, wallVelocity;
    int wallIterations = 0;
    double wallResidual = 0;
    double rigidFlow = 0;
    double residual = 0;
    double velocityResidual = 0;
    double forceResidual = 0;
    int iterations = 0;
    double setupSeconds = 0;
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
