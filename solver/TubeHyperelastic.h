#pragma once
#include "TubeElasticity.h"
#include <memory>

namespace bio
{
// Displacement is measured from the supplied geometry, including after prestressing.
class HyperelasticWall
{
public:
    HyperelasticWall(const MeshData& wall, const MeshData& boundaryReference, double radius,
                     double young, double poisson, double referencePressure = 0);
    ~HyperelasticWall();

    ElasticResult solve(const std::vector<double>& pressure, const Positions& shear = {},
                        const WallInertia* inertia = nullptr, const Positions& guess = {}) const;

private:
    struct Model;
    std::unique_ptr<Model> model;
};
}
