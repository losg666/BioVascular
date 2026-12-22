#pragma once
#include "MeshData.h"

namespace bio
{
struct ElectromagneticResult
{
    std::vector<double> potential; // V at vertices, zero at the inlet centre
    std::vector<Eigen::Vector3d> electricField, currentDensity, lorentzForce; // cell averages
    std::vector<double> jouleDensity; // W/m^3
    std::vector<Eigen::Vector3d> nodalForce; // consistent P1 load, N
    double joulePower = 0; // W
};

// SI inputs, uniform imposed magnetic field, insulating walls and caps.
ElectromagneticResult solveElectromagnetics(const MeshData& lumen,
    const std::vector<Eigen::Vector3d>& velocity, const Eigen::Vector3d& magneticField,
    double conductivity);
}
