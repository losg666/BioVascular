#include "TubeFlow.h"
#include "TubeElectromagnetics.h"
#include "TubeElasticity.h"
#include "TubeSample.h"
#include <mfem.hpp>
#include <Eigen/Geometry>
#include <Eigen/LU>
#include <cmath>
#include <stdexcept>

namespace bio
{
namespace
{
constexpr std::size_t rings = 4, stride = 1 + rings * tubeSectors;

MeshData makeLumen(const MeshData& wall)
{
    if (wall.points.size() != (tubeLayers + 1) * tubeSectors * 3)
        throw std::invalid_argument("Expected a generated hollow tube");

    // Each concentric ring follows the edited inner contour. The outermost
    // triangles use the same diagonal as the solid's inner boundary.
    MeshData mesh;
    for (std::size_t k = 0; k <= tubeLayers; ++k)
    {
        const auto start = 3 * k * tubeSectors;
        Eigen::Vector3d center = Eigen::Vector3d::Zero();
        for (std::size_t i = 0; i < tubeSectors; ++i)
            center += wall.points[start + 3*i];
        center /= tubeSectors;
        // The fixed caps must remain exactly coplanar for boundary tagging.
        // Averaging e.g. 0.006 m can shift the centre by a few ulps.
        if (k == 0 || k == tubeLayers)
            center.z() = wall.points[start].z();
        mesh.points.push_back(center);
        for (std::size_t r = 1; r <= rings; ++r)
            for (std::size_t i = 0; i < tubeSectors; ++i)
            {
                const auto& p = wall.points[start + 3*i];
                mesh.points.push_back(r == rings ? p : center + (p-center) * (double(r)/rings));
            }
    }
    for (std::size_t k = 0; k < tubeLayers; ++k)
        for (std::size_t i = 0; i < tubeSectors; ++i)
        {
            const auto c = k * stride;
            auto a = c + 1 + i, b = c + 1 + (i+1)%tubeSectors;
            mesh.cells.push_back({c, a, b, b+stride});
            mesh.cells.push_back({c, a+stride, a, b+stride});
            mesh.cells.push_back({c, c+stride, a+stride, b+stride});
            for (std::size_t r = 1; r < rings; ++r, a += tubeSectors, b += tubeSectors)
            {
                const auto outer = a + tubeSectors;
                const std::size_t ring[] = {outer, b+tubeSectors, b, b+stride, a+stride, outer+stride};
                for (int t = 0; t < 6; ++t)
                    mesh.cells.push_back({a, ring[t], ring[(t+1)%6], b+stride+tubeSectors});
            }
        }
    for (std::size_t i = 0; i < mesh.points.size(); ++i)
        mesh.nodeIds.push_back(i+1);
    for (std::size_t i = 0; i < mesh.cells.size(); ++i)
    {
        if (!(signedVolume(mesh.tetrahedron(i)) > 0))
            throw std::invalid_argument("Inverted lumen element");
        mesh.cellIds.push_back(i+1);
    }
    return mesh;
}

// Static condensation of the MINI velocity bubble b = L0 L1 L2 L3.
// On a tetrahedron mean(b)=1/840 and mean(|grad b|^2)=24 sum(|grad Li|^2)/9!.
class BubbleWeight final : public mfem::Coefficient
{
public:
    double Eval(mfem::ElementTransformation& transform, const mfem::IntegrationPoint&) override
    {
        const auto& inv = transform.InverseJacobian();
        double sum = 0;
        for (int j = 0; j < 3; ++j)
        {
            double column = 0;
            for (int i = 0; i < 3; ++i)
            {
                column += inv(i,j);
                sum += inv(i,j)*inv(i,j);
            }
            sum += column*column;
        }
        return 362880.0 / (840.0 * 840 * 24 * sum);
    }
};
}

FlowResult solveStokes(const MeshData& wall, double inlet, double outlet, double viscosity)
{
    return solveNavierStokes(wall, inlet, outlet, viscosity, 0);
}

FlowResult solveNavierStokes(const MeshData& wall, double inlet, double outlet, double viscosity, double density,
                             const MagneticField& magnetic, SolveProgress* progress)
{
    if (!magnetic.tesla.allFinite() || !(magnetic.conductivity > 0) || !std::isfinite(magnetic.conductivity))
        throw std::invalid_argument("Invalid electromagnetic inputs");
    if (!(density >= 0) || !std::isfinite(density))
        throw std::invalid_argument("Invalid flow parameters");
    if (!(viscosity > 0) || !std::isfinite(viscosity) || !std::isfinite(inlet-outlet))
        throw std::invalid_argument("Invalid flow parameters");
    FlowResult result;
    result.lumen = makeLumen(wall);
    // Scale the linear system by the inlet radius so velocity and pressure
    // blocks remain comparable even for millimetre vessels expressed in metres.
    const double length = (result.lumen.points[stride-tubeSectors] - result.lumen.points[0]).norm();
    if (!(length > 0) || !std::isfinite(length))
        throw std::invalid_argument("Invalid flow parameters");
    auto scaled = result.lumen;
    for (auto& point : scaled.points)
        point /= length;
    auto mesh = makeTubeMesh(scaled);
    mfem::H1_FECollection linear(1, 3);
    mfem::FiniteElementSpace v(&mesh, &linear, 3), p(&mesh, &linear);
    mfem::Array<int> fixed(3), entry(3), essential, marker;
    fixed = 0;
    entry = 0;
    fixed[Wall-1] = entry[Inlet-1] = 1;
    v.GetEssentialTrueDofs(fixed, essential);
    v.GetEssentialVDofs(fixed, marker);

    // Solve for unit pressure drop and viscosity, then restore physical units.
    // Natural end condition: du/dn - p n = -p_end n. Wall velocity is zero.
    mfem::ConstantCoefficient one(1);
    mfem::LinearForm force(&v);
    force.AddBoundaryIntegrator(new mfem::VectorBoundaryFluxLFIntegrator(one, -1), entry);
    force.Assemble();
    BubbleWeight weight;
    mfem::BilinearForm diffusion(&v), stabilization(&p), mass(&p);
    diffusion.AddDomainIntegrator(new mfem::VectorDiffusionIntegrator);
    stabilization.AddDomainIntegrator(new mfem::DiffusionIntegrator(weight));
    mass.AddDomainIntegrator(new mfem::MassIntegrator);
    for (auto* form : {&diffusion, &stabilization, &mass})
    {
        form->Assemble();
        form->Finalize(0);
    }
    mfem::MixedBilinearForm divergence(&v, &p);
    divergence.AddDomainIntegrator(new mfem::VectorDivergenceIntegrator);
    divergence.Assemble();
    divergence.Finalize();
    for (int i : essential)
        diffusion.SpMat().EliminateRowCol(i, 0.0, force);
    divergence.SpMat().EliminateCols(marker);

    mfem::Array<int> offsets({0, v.GetVSize(), v.GetVSize()+p.GetVSize()});
    mfem::TransposeOperator gradient(&divergence.SpMat());
    mfem::BlockOperator system(offsets);
    system.SetBlock(0, 0, &diffusion.SpMat());
    system.SetBlock(0, 1, &gradient, -1);
    system.SetBlock(1, 0, &divergence.SpMat(), -1);
    system.SetBlock(1, 1, &stabilization.SpMat(), -1);
    mfem::GSSmoother velocityInverse(diffusion.SpMat()), pressureInverse(mass.SpMat());
    mfem::BlockDiagonalPreconditioner preconditioner(offsets);
    preconditioner.SetDiagonalBlock(0, &velocityInverse);
    preconditioner.SetDiagonalBlock(1, &pressureInverse);
    mfem::BlockVector rhs(offsets), solution(offsets);
    rhs = 0.0;
    solution = 0.0;
    rhs.GetBlock(0) = force;
    mfem::MINRESSolver solver;
    solver.SetOperator(system);
    solver.SetPreconditioner(preconditioner);
    solver.SetRelTol(1e-9);
    solver.SetMaxIter(1500);
    solver.Mult(rhs, solution);
    if (!solver.GetConverged())
        throw std::runtime_error("Stokes solve did not converge");

    // Picard linearization in scaled variables. Freeze the advecting P1 field
    // and retain the Stokes pressure stabilization. Convection breaks symmetry.
    const double inertia = density * (inlet-outlet) * length * length / (viscosity*viscosity);
    const bool feedback = !magnetic.tesla.isZero(0) && inlet != outlet;
    if (inertia != 0 || feedback)
    {
        const int n = mesh.GetNV();
        mfem::Array<int> components({0, n, 2*n, 3*n}), wallDofs;
        p.GetEssentialTrueDofs(fixed, wallDofs);
        mfem::GridFunction previous(&v);
        mfem::VectorGridFunctionCoefficient wind(&previous);
        mfem::Vector applied(v.GetVSize()), change(v.GetVSize());
        applied = 0.0;
        for (int step = 1; step <= 20; ++step)
        {
            if (progress && progress->cancelled)
                throw std::runtime_error("Solve cancelled");
            previous = solution.GetBlock(0);
            if (feedback)
            {
                // Recover SI velocity from the current Picard iterate. The force
                // is integrated in N, so divide by the pressure force scale.
                result.velocity.resize(n);
                for (int i = 0; i < n; ++i)
                    for (int d = 0; d < 3; ++d)
                        result.velocity[i][d] = previous[v.DofToVDof(i,d)] * (inlet-outlet)*length/viscosity;
                const auto em = solveElectromagnetics(result.lumen, result.velocity,
                                                       magnetic.tesla, magnetic.conductivity);
                const double scale = (inlet-outlet)*length*length;
                for (int i = 0; i < n; ++i)
                    for (int d = 0; d < 3; ++d)
                    {
                        const int j = v.DofToVDof(i,d);
                        change[j] = marker[j] ? 0 : em.nodalForce[i][d]/scale - applied[j];
                    }
                result.forceResidual = change.Norml2()/force.Norml2();
                applied.Add(step == 1 ? 1.0 : 0.95, change);
                rhs.GetBlock(0) = force;
                rhs.GetBlock(0) += applied;
            }
            mfem::BilinearForm advection(&p);
            advection.AddDomainIntegrator(new mfem::ConvectionIntegrator(wind, inertia));
            advection.Assemble();
            advection.Finalize(0);
            for (int i : wallDofs)
                advection.SpMat().EliminateRowCol(i, mfem::Operator::DIAG_ZERO);
            mfem::BlockOperator transport(components);
            for (int d = 0; d < 3; ++d)
                transport.SetBlock(d, d, &advection.SpMat());
            mfem::SumOperator momentum(&diffusion.SpMat(), 1, &transport, 1, false, false);
            system.SetBlock(0, 0, &momentum);
            mfem::GMRESSolver linearSolver;
            linearSolver.SetOperator(system);
            linearSolver.SetPreconditioner(preconditioner);
            linearSolver.iterative_mode = true;
            linearSolver.SetKDim(60);
            linearSolver.SetMaxIter(800);
            linearSolver.SetRelTol(1e-7);
            linearSolver.SetAbsTol(1e-10);
            linearSolver.Mult(rhs, solution);
            if (!linearSolver.GetConverged())
                throw std::runtime_error("Navier-Stokes linear solve did not converge");
            previous -= solution.GetBlock(0);
            result.picardIterations = step;
            result.velocityResidual = previous.Norml2()/std::max(1e-30, solution.GetBlock(0).Norml2());
            if (progress)
            {
                progress->flowStep = step;
                progress->velocityResidual = result.velocityResidual;
                progress->forceResidual = result.forceResidual;
            }
            if (result.velocityResidual <= 1e-6 && result.forceResidual <= 1e-9)
                break;
            if (step == 20)
                throw std::runtime_error("Picard iteration did not converge");
        }
    }

    result.velocity.resize(mesh.GetNV());
    result.pressure.resize(mesh.GetNV());
    for (int i = 0; i < mesh.GetNV(); ++i)
    {
        for (int d = 0; d < 3; ++d)
            result.velocity[i][d] = solution.GetBlock(0)[v.DofToVDof(i,d)] * (inlet-outlet)*length/viscosity;
        result.pressure[i] = outlet + (inlet-outlet)*solution.GetBlock(1)[i];
    }
    result.wallPressure.resize(wall.points.size());
    for (std::size_t k = 0; k <= tubeLayers; ++k)
        for (std::size_t i = 0; i < tubeSectors; ++i)
            result.wallPressure[3*(k*tubeSectors+i)] = result.pressure[(k+1)*stride-tubeSectors+i];

    // The bubble vanishes on faces, so vertex quadrature integrates cap flux exactly.
    result.wallShear.assign(wall.points.size(), Eigen::Vector3d::Zero());
    result.shearMagnitude.resize(mesh.GetNV());
    std::vector<double> area(wall.points.size());
    mfem::Array<int> face;
    for (int i = 0; i < mesh.GetNBE(); ++i)
    {
        const int attr = mesh.GetBdrAttribute(i);
        mesh.GetBdrElementVertices(i, face);
        const auto& x = result.lumen.points;
        const auto& u = result.velocity;
        const Eigen::Vector3d normal = (x[face[1]]-x[face[0]]).cross(x[face[2]]-x[face[0]]);
        if (attr == Wall)
        {
            // Fluid outward normal. The force on the wall is the negative
            // tangential viscous traction. Average adjacent faces by area.
            int element, info;
            mesh.GetBdrElementAdjacentElement(i, element, info);
            const auto& cell = result.lumen.cells[element];
            Eigen::Matrix3d dx, du;
            for (int j = 0; j < 3; ++j)
            {
                dx.col(j) = x[cell[j+1]] - x[cell[0]];
                du.col(j) = u[cell[j+1]] - u[cell[0]];
            }
            const Eigen::Matrix3d grad = du * dx.inverse();
            const Eigen::Vector3d viscous = -viscosity * (grad + grad.transpose()) * normal;
            const Eigen::Vector3d tangent = viscous - normal * (normal.dot(viscous)/normal.squaredNorm());
            for (int node : face)
            {
                const auto index = 3*((node/stride)*tubeSectors + node%stride - (stride-tubeSectors));
                result.wallShear.at(index) += tangent;
                area.at(index) += normal.norm();
            }
            continue;
        }
        const double flux = normal.dot(u[face[0]]+u[face[1]]+u[face[2]])/6;
        if (attr == Inlet)
            result.inletFlow -= flux;
        else
            result.outletFlow += flux;
    }
    for (std::size_t i = 0; i < wall.points.size()/3; ++i)
    {
        result.wallShear[3*i] /= area[3*i];
        const auto node = (i/tubeSectors+1)*stride-tubeSectors + i%tubeSectors;
        result.shearMagnitude[node] = result.wallShear[3*i].norm();
    }
    return result;
}
}
