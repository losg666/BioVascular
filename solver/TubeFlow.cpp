#include "TubeFlow.h"
#include "TubeElectromagnetics.h"
#include "TubeElasticity.h"
#include "TubeSample.h"
#include "BranchSample.h"
#include <mfem.hpp>
#include <Eigen/Geometry>
#include <Eigen/LU>
#include <cmath>
#include <numbers>
#include <stdexcept>

namespace bio
{
namespace
{
constexpr std::size_t rings = 4, stride = 1 + rings * tubeSectors;

MeshData makeLumen(const MeshData& wall)
{
    if (!wall.branchPorts.empty())
        return makeBranchLumen(wall);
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

FlowResult solveStokes(const MeshData& wall, double inlet, OutletPressures outlet, double viscosity)
{
    return solveNavierStokes(wall, inlet, outlet, viscosity, 0);
}

static void recoverFlow(FlowResult& result, const MeshData& wall, mfem::Mesh& mesh,
                        mfem::FiniteElementSpace& v, mfem::BlockVector& solution,
                        double pressureScale, double outlet, double length, double viscosity)
{
    result.velocity.resize(mesh.GetNV());
    result.pressure.resize(mesh.GetNV());
    for (int i = 0; i < mesh.GetNV(); ++i)
    {
        for (int d = 0; d < 3; ++d)
            result.velocity[i][d] = solution.GetBlock(0)[v.DofToVDof(i,d)] * pressureScale*length/viscosity;
        result.pressure[i] = outlet + pressureScale*solution.GetBlock(1)[i];
    }
    result.wallPressure.resize(wall.points.size());
    result.wettedFaces.clear();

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
            result.wettedFaces.push_back({face[0], face[1], face[2]});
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
                const auto index = wall.branchPorts.empty()
                    ? 3*((node/stride)*tubeSectors + node%stride - (stride-tubeSectors))
                    : std::size_t(node) - 2;
                result.wallPressure.at(index) = result.pressure[node];
                result.wallShear.at(index) += tangent;
                area.at(index) += normal.norm();
            }
            continue;
        }
        const double flux = normal.dot(u[face[0]]+u[face[1]]+u[face[2]])/6;
        if (attr == Inlet)
            result.inletFlow -= flux;
        else
        {
            result.outletFlow += flux;
            if (attr == RightOutlet)
                result.rightFlow += flux;
            else if (!wall.branchPorts.empty())
                result.leftFlow += flux;
        }
    }
    for (std::size_t i = 0; i < wall.points.size()/3; ++i)
    {
        if (!(area[3*i] > 0))
            throw std::invalid_argument("Incomplete lumen interface");
        result.wallShear[3*i] /= area[3*i];
        const auto node = wall.branchPorts.empty() ? (i/tubeSectors+1)*stride-tubeSectors + i%tubeSectors : 3*i+2;
        result.shearMagnitude[node] = result.wallShear[3*i].norm();
    }
}

static std::vector<FlowResult> solveFlow(const MeshData& wall, double inlet, OutletPressures outlets,
                                         double viscosity, double density, const MagneticField& magnetic,
                                         SolveProgress* progress, const PulseSettings* pulse)
{
    if (progress && progress->cancelled)
        throw std::runtime_error("Solve cancelled");
    if (!magnetic.tesla.allFinite() || !(magnetic.conductivity > 0) || !std::isfinite(magnetic.conductivity))
        throw std::invalid_argument("Invalid electromagnetic inputs");
    if (!(density >= 0) || !std::isfinite(density))
        throw std::invalid_argument("Invalid flow parameters");
    // Use the left outlet as pressure datum. The second traction is independent
    // of the inlet waveform, even when the inlet equals the left pressure.
    const double outlet = outlets.left;
    const double rightDrop = outlets.right - outlet;
    if (!(viscosity > 0) || !std::isfinite(viscosity) || !std::isfinite(inlet-outlet) ||
        !std::isfinite(rightDrop) || (wall.branchPorts.empty() && rightDrop != 0))
        throw std::invalid_argument("Invalid flow parameters");
    int steps = 1;
    double dt = 0;
    double pressureScale = std::max(std::abs(inlet-outlet), std::abs(rightDrop));
    if (pulse)
    {
        const double period = 60 / pulse->heartRate;
        const double perCycle = std::ceil(period / pulse->maxStep);
        if (!(density > 0 && period > 0 && std::isfinite(period) && perCycle >= 4 &&
              pulse->cycles > 0 && perCycle * pulse->cycles <= 10000 && pulse->saveEvery > 0 &&
              std::ceil(perCycle * pulse->cycles / pulse->saveEvery) <= 120 &&
              pulse->amplitude >= 0 && std::isfinite(pulse->amplitude)))
            throw std::invalid_argument("Invalid pulse settings");
        steps = int(perCycle) * pulse->cycles;
        dt = period / perCycle;
        // Use one scale throughout, including zero crossings and reversed flow.
        pressureScale = std::max(std::abs(pressureScale), pulse->amplitude);
        if (pressureScale == 0)
            pressureScale = 1;
    }
    std::vector<FlowResult> frames;
    FlowResult result;
    result.lumen = makeLumen(wall);
    // Scale the linear system by the inlet radius so velocity and pressure
    // blocks remain comparable even for millimetre vessels expressed in metres.
    const double length = wall.branchPorts.empty()
        ? (result.lumen.points[stride-tubeSectors] - result.lumen.points[0]).norm()
        : (wall.points[0] - wall.points[3 * branchHalfSectors]).norm() / 2;
    if (!(length > 0) || !std::isfinite(length))
        throw std::invalid_argument("Invalid flow parameters");
    auto scaled = result.lumen;
    for (auto& point : scaled.points)
        point /= length;
    auto mesh = makeTubeMesh(scaled);
    mfem::H1_FECollection linear(1, 3);
    mfem::FiniteElementSpace v(&mesh, &linear, 3), p(&mesh, &linear);
    const int groups = mesh.bdr_attributes.Max();
    mfem::Array<int> fixed(groups), entry(groups), right(groups), essential, marker;
    fixed = 0;
    entry = 0;
    fixed[Wall-1] = entry[Inlet-1] = 1;
    v.GetEssentialTrueDofs(fixed, essential);
    v.GetEssentialVDofs(fixed, marker);

    // Assemble the unit pressure load once. Transient steps scale it by the instantaneous drop.
    // Natural end condition: du/dn - p n = -p_end n. Wall velocity is zero.
    mfem::ConstantCoefficient one(1);
    mfem::LinearForm force(&v);
    force.AddBoundaryIntegrator(new mfem::VectorBoundaryFluxLFIntegrator(one, -1), entry);
    force.Assemble();
    mfem::LinearForm rightForce(&v);
    if (rightDrop != 0)
    {
        right = 0;
        right[RightOutlet-1] = 1;
        rightForce.AddBoundaryIntegrator(new mfem::VectorBoundaryFluxLFIntegrator(one, -1), right);
        rightForce.Assemble();
        for (int i : essential)
            rightForce[i] = 0;
    }
    BubbleWeight weight;
    const double transient = pulse ? density * length * length / (viscosity * dt) : 0;
    mfem::ConstantCoefficient timeWeight(transient);
    mfem::BilinearForm diffusion(&v), stabilization(&p), mass(&p);
    diffusion.AddDomainIntegrator(new mfem::VectorDiffusionIntegrator);
    if (pulse)
        diffusion.AddDomainIntegrator(new mfem::VectorMassIntegrator(timeWeight));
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
    if (!pulse && pressureScale != 0)
    {
        force *= (inlet - outlet) / pressureScale;
        if (rightDrop != 0)
            force.Add(rightDrop / pressureScale, rightForce);
        rhs.GetBlock(0) = force;
        mfem::MINRESSolver solver;
        solver.SetOperator(system);
        solver.SetPreconditioner(preconditioner);
        solver.SetRelTol(1e-9);
        solver.SetMaxIter(1500);
        solver.Mult(rhs, solution);
        if (!solver.GetConverged())
            throw std::runtime_error("Stokes solve did not converge");
    }

    // Picard linearization in scaled variables. Freeze the advecting P1 field
    // and retain the Stokes pressure stabilization. Convection breaks symmetry.
    const double inertia = density * pressureScale * length * length / (viscosity*viscosity);
    const bool feedback = !magnetic.tesla.isZero(0) && pressureScale != 0;
    for (int t = 1; t <= steps; ++t)
    {
        if (pulse)
        {
            if (progress)
                progress->timeStep = t;
            const double phase = 2 * std::numbers::pi * pulse->cycles * t / steps;
            const double drop = inlet - outlet + pulse->amplitude * std::sin(phase);
            auto& load = rhs.GetBlock(0);
            load.Set(drop / pressureScale, force);
            if (rightDrop != 0)
                load.Add(rightDrop / pressureScale, rightForce);
            // Backward Euler on P1 velocity. Reuse the scalar mass matrix for
            // each component of the previous time level, with no slip at walls.
            const int n = mesh.GetNV();
            for (int d = 0; d < 3; ++d)
            {
                mfem::Vector oldVelocity(solution.GetBlock(0), d*n, n), history(load, d*n, n);
                mass.SpMat().AddMult(oldVelocity, history, transient);
            }
            for (int i : essential)
                load[i] = 0;
        }
        if (pulse || inertia != 0 || feedback)
        {
            const int n = mesh.GetNV();
            mfem::Array<int> components({0, n, 2*n, 3*n}), wallDofs;
            p.GetEssentialTrueDofs(fixed, wallDofs);
            mfem::GridFunction previous(&v);
            mfem::VectorGridFunctionCoefficient wind(&previous);
            mfem::Vector applied(feedback ? v.GetVSize() : 0), change(applied.Size());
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
                            result.velocity[i][d] = previous[v.DofToVDof(i,d)] * pressureScale*length/viscosity;
                    const auto em = solveElectromagnetics(result.lumen, result.velocity,
                                                           magnetic.tesla, magnetic.conductivity);
                    const double scale = pressureScale*length*length;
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
                // One Oseen solve per time step, with the wind frozen at u(n-1).
                if (pulse)
                    break;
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
        if (pulse && t % pulse->saveEvery && t != steps)
            continue;
        result.time = t * dt;
        result.inletFlow = result.outletFlow = 0;
        result.leftFlow = result.rightFlow = 0;
        recoverFlow(result, wall, mesh, v, solution, pressureScale, outlet, length, viscosity);
        if (t == steps)
            frames.push_back(std::move(result));
        else
            frames.push_back(result);
    }
    return frames;
}

FlowResult solveNavierStokes(const MeshData& wall, double inlet, OutletPressures outlet, double viscosity, double density,
                             const MagneticField& magnetic, SolveProgress* progress)
{
    auto frames = solveFlow(wall, inlet, outlet, viscosity, density, magnetic, progress, nullptr);
    return std::move(frames.front());
}

std::vector<FlowResult> solvePulsatile(const MeshData& wall, double meanInlet, OutletPressures outlet,
                                       double viscosity, double density, const PulseSettings& pulse,
                                       SolveProgress* progress)
{
    return solveFlow(wall, meanInlet, outlet, viscosity, density, {}, progress, &pulse);
}
}
