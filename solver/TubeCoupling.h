#pragma once
#include "TubeElasticity.h"
#include "TubeFlow.h"
#include "TubeElectromagnetics.h"

namespace bio
{
struct CoupledResult
{
    FlowResult flow;
    ElasticResult wall;
    ElectromagneticResult electric;
};

CoupledResult solveCoupledTube(const MeshData& source, const MeshData& reference, double radius,
                               double young, double poisson, double inlet, OutletPressures outlet,
                               double viscosity, double density, const MagneticField& magnetic = {},
                               SolveProgress* progress = nullptr);
}
