#pragma once
#include "TubeElasticity.h"
#include "TubeFlow.h"

namespace bio
{
struct CoupledResult
{
    FlowResult flow;
    ElasticResult wall;
};

CoupledResult solveCoupledTube(const MeshData& source, const MeshData& reference, double radius,
                               double young, double poisson, double inlet, double outlet,
                               double viscosity, double density);
}
