#pragma once
#include "QtCompat.h"
#include "TubeFlow.h"
#include <QString>

struct PulseCase
{
    QString name;
    bio::MeshData mesh;
    double inlet = 0, viscosity = 0, density = 0;
    bio::OutletPressures outlets{0.0};
    bio::PulseSettings pulse;
    QString error;
    std::vector<double> result; // last time, inlet flow, peak WSS, outlet pressures
};

using PulseProject = std::vector<PulseCase>;
void saveProject(const QString& path, const PulseProject& project);
PulseProject loadProject(const QString& path);
void runProject(PulseProject& project, int parallelism, bio::SolveProgress& progress);
