#include "TubeElectromagnetics.h"
#include "TubeElasticity.h"
#include <mfem.hpp>
#include <Eigen/Geometry>
#include <Eigen/LU>
#include <cmath>
#include <stdexcept>

namespace bio
{
ElectromagneticResult solveElectromagnetics(const MeshData& lumen,
    const std::vector<Eigen::Vector3d>& velocity, const Eigen::Vector3d& magneticField,
    double conductivity)
{
    if (!(conductivity > 0) || !std::isfinite(conductivity) || !magneticField.allFinite()
        || velocity.size() != lumen.points.size())
        throw std::invalid_argument("Invalid electromagnetic inputs");

    auto mesh = makeTubeMesh(lumen);
    mfem::H1_FECollection linear(1, 3);
    mfem::FiniteElementSpace scalar(&mesh, &linear), vectorSpace(&mesh, &linear, 3);
    mfem::GridFunction motion(&vectorSpace);
    for (int i = 0; i < mesh.GetNV(); ++i)
    {
        const Eigen::Vector3d emf = velocity[i].cross(magneticField);
        if (!emf.allFinite())
            throw std::invalid_argument("Invalid electromagnetic inputs");
        for (int d = 0; d < 3; ++d)
            motion[vectorSpace.DofToVDof(i, d)] = emf[d];
    }

    // div J = 0 with zero normal current gives (grad phi, grad w) = (v x B, grad w).
    // Uniform conductivity cancels. Pin one vertex to remove the constant nullspace.
    mfem::VectorGridFunctionCoefficient emf(&motion);
    mfem::LinearForm rhs(&scalar);
    rhs.AddDomainIntegrator(new mfem::DomainLFGradIntegrator(emf));
    rhs.Assemble();
    mfem::BilinearForm laplace(&scalar);
    laplace.AddDomainIntegrator(new mfem::DiffusionIntegrator);
    laplace.Assemble();
    mfem::GridFunction phi(&scalar);
    phi = 0.0;
    mfem::Array<int> reference({0});
    // Branch cross-section centres are appended after all radial nodes.
    if (!lumen.branchPorts.empty())
        for (int i = mesh.GetNV() - 1; i >= 0; --i)
            if (lumen.branchPorts[i] == BranchPort::Inlet)
            {
                reference[0] = i;
                break;
            }
    mfem::SparseMatrix matrix;
    mfem::Vector x, b;
    laplace.FormLinearSystem(reference, phi, rhs, matrix, x, b);
    mfem::GSSmoother smoother(matrix);
    mfem::CGSolver solver;
    solver.SetOperator(matrix);
    solver.SetPreconditioner(smoother);
    solver.SetRelTol(1e-11);
    solver.SetMaxIter(2000);
    solver.Mult(b, x);
    if (!solver.GetConverged())
        throw std::runtime_error("Electric potential solve did not converge");
    laplace.RecoverFEMSolution(x, rhs, phi);

    ElectromagneticResult result;
    result.nodalForce.assign(lumen.points.size(), Eigen::Vector3d::Zero());
    result.potential.assign(phi.GetData(), phi.GetData() + phi.Size());
    for (const auto& c : lumen.cells)
    {
        Eigen::Matrix3d dx;
        Eigen::Vector3d dp;
        for (int j = 0; j < 3; ++j)
        {
            dx.col(j) = lumen.points[c[j+1]] - lumen.points[c[0]];
            dp[j] = phi[c[j+1]] - phi[c[0]];
        }
        const Eigen::Vector3d electric = -dx.inverse().transpose() * dp;
        Eigen::Vector3d sum = Eigen::Vector3d::Zero();
        double squared = 0;
        Eigen::Vector3d currents[4];
        for (int i = 0; i < 4; ++i)
        {
            auto& current = currents[i];
            current = conductivity * (electric + velocity[c[i]].cross(magneticField));
            sum += current;
            squared += current.squaredNorm();
        }
        // Exact tetrahedral mean of |J|^2 for affine J, including its within-cell variation.
        const double heat = (sum.squaredNorm() + squared) / (20 * conductivity);
        result.electricField.push_back(electric);
        result.currentDensity.push_back(sum / 4);
        result.lorentzForce.push_back(result.currentDensity.back().cross(magneticField));
        result.jouleDensity.push_back(heat);
        const double volume = std::abs(dx.determinant()) / 6;
        result.joulePower += heat * volume;
        // Consistent mass weights integrate N_i (J x B) exactly. This preserves
        // the balance between mechanical work and heat for insulating boundaries.
        for (int i = 0; i < 4; ++i)
            result.nodalForce[c[i]] += (volume/20) * (sum + currents[i]).cross(magneticField);
    }
    return result;
}
}
