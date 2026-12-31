#include "TubeElasticity.h"
#include "TubeSample.h"
#include "MeshValidation.h"
#include "VesselMesh.h"
#include <map>
#include <mfem.hpp>
#include <Eigen/LU>
#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <climits>

namespace bio
{
std::array<double, 2> ElasticResult::peaks() const
{
    double displacementMax = 0;
    for (const auto& u : displacement)
        displacementMax = std::max(displacementMax, u.norm());
    return {displacementMax, vonMises.empty() ? 0 : *std::max_element(vonMises.begin(), vonMises.end())};
}

mfem::Mesh makeTubeMesh(const MeshData& source, double innerRadius, const MeshData* reference)
{
    if (const auto error = validateMesh(source); !error.empty())
        throw std::invalid_argument(error);
    if (source.points.size() > INT_MAX / 3 || source.cells.size() > INT_MAX / 4)
        throw std::invalid_argument("Mesh exceeds MFEM index range");

    // FFD moves the walls. Classify faces on the initial geometry, but integrate
    // pressure using the coordinates and normals of the geometry being solved.
    if (reference && (reference->nodeIds != source.nodeIds || reference->cells != source.cells
                      || reference->points.size() != source.points.size()))
        throw std::invalid_argument("Tube topology changed since creation");
    const auto& ports = source.branchPorts;
    if ((!ports.empty() && ports.size() != source.points.size()) || (reference && reference->branchPorts != ports))
        throw std::invalid_argument("Invalid branch boundary tags");
    const auto width = !ports.empty() && innerRadius > 0 ? wallStride(source) : 1;
    const auto& initial = reference ? reference->points : source.points;
    mfem::Mesh mesh(3, int(source.points.size()), int(source.cells.size()));
    double low = initial.front().z(), high = low;
    for (std::size_t i = 0; i < initial.size(); ++i)
    {
        mesh.AddVertex(source.points[i].data());
        low = std::min(low, initial[i].z());
        high = std::max(high, initial[i].z());
    }
    for (std::size_t i = 0; i < source.cells.size(); ++i)
    {
        const double det = jacobianDeterminant(source.tetrahedron(i));
        if (!std::isfinite(det) || det == 0)
            throw std::invalid_argument("Invalid tetrahedron " + std::to_string(source.cellIds[i]));
        const auto& c = source.cells[i];
        mesh.AddTet(int(c[0]), int(c[1]), int(c[2]), int(c[3]));
    }
    // Generate exterior faces and orient the copy without changing source IDs.
    mesh.FinalizeTetMesh(1, 0, true);
    // MFEM may reorder tetrahedron vertices. Match by the three original
    // node indices, and compress sparse external outlet IDs to attributes.
    std::map<Face, int> attributes;
    const auto outlets = outletTags(source);
    for (std::size_t i = 0; i < source.vessel.size(); ++i)
    {
        const auto& cell = source.vessel[i];
        for (int j = 0; j < 4; ++j)
        {
            const int tag = cell.faces[j];
            if (!tag)
                continue;
            int attr = Wall;
            if (tag >= 10)
            {
                const int k = int(std::lower_bound(outlets.begin(), outlets.end(), tag)-outlets.begin());
                attr = k == 0 ? Outlet : RightOutlet+k-1;
            }
            else if (tag == 1 || tag == 2)
                attr = Inlet;
            else if (tag == 4 && cell.region == 2)
                attr = InnerWall;
            attributes.emplace(oppositeFace(source.cells.at(i), j), attr);
        }
    }
    mfem::Array<int> face;
    for (int i = 0; i < mesh.GetNBE(); ++i)
    {
        mesh.GetBdrElementVertices(i, face);
        if (!source.vessel.empty())
        {
            Face key{std::size_t(face[0]), std::size_t(face[1]), std::size_t(face[2])};
            std::sort(key.begin(), key.end());
            mesh.SetBdrAttribute(i, attributes.at(key));
            continue;
        }
        if (!ports.empty())
        {
            // Wall vertices are stored as inner-to-outer columns, including at the junction.
            const auto port = ports[face[0]];
            if (port != BranchPort::None && ports[face[1]] == port && ports[face[2]] == port)
                mesh.SetBdrAttribute(i, port == BranchPort::Inlet ? Inlet :
                                        port == BranchPort::Left ? Outlet : RightOutlet);
            else
                mesh.SetBdrAttribute(i, innerRadius > 0 && face[0]%width == 0 && face[1]%width == 0 &&
                                       face[2]%width == 0 ? InnerWall : Wall);
            continue;
        }
        bool inlet = true, outlet = true, inner = innerRadius > 0;
        for (int v : face)
        {
            const auto& p = initial[v];
            inlet &= p[2] == low;
            outlet &= p[2] == high;
            if (inner)
                inner = std::abs(std::hypot(p[0], p[1]) - innerRadius) < 1e-10 * innerRadius;
        }
        mesh.SetBdrAttribute(i, inlet ? Inlet : outlet ? Outlet : inner ? InnerWall : Wall);
    }
    mesh.SetAttributes();
    if (source.vessel.empty() && mesh.bdr_attributes.Size() != 3 + (innerRadius > 0) + !ports.empty())
        throw std::invalid_argument("Tube boundary groups do not match the requested geometry");
    return mesh;
}

static ElasticResult solveTube(const MeshData& source, double young, double poisson, double traction,
                               TubeBoundary clamp, double innerRadius, const MeshData* reference,
                               const std::vector<double>* nodalPressure = nullptr,
                               const std::vector<Eigen::Vector3d>* shear = nullptr, const WallInertia* inertia = nullptr)
{
    if (clamp != Inlet && clamp != Outlet)
        throw std::invalid_argument("Clamp one end of the tube");
    if (!std::isfinite(young) || young <= 0 || !(poisson > -1 && poisson < 0.5) || !std::isfinite(traction))
        throw std::invalid_argument("Invalid material or traction");

    if (!source.vessel.empty() && reference)
    {
        if (source.vessel != reference->vessel || source.cells != reference->cells ||
            source.nodeIds != reference->nodeIds)
            throw std::invalid_argument("Tube topology changed since creation");
        if (const auto error = validateVessel(source); !error.empty())
            throw std::invalid_argument(error);
        const auto part = extractDomain(source, 2);
        std::vector<double> pressures;
        Positions stresses;
        WallInertia local{};
        for (auto node : part.nodes)
        {
            if (inertia)
            {
                local.factor = inertia->factor;
                local.predictor.push_back(inertia->predictor.at(node));
            }
            if (nodalPressure)
                pressures.push_back(nodalPressure->at(node));
            if (shear)
                stresses.push_back(shear->at(node));
        }
        const auto solid = solveTube(part.mesh, young, poisson, traction, clamp, innerRadius, nullptr,
                                     nodalPressure ? &pressures : nullptr, shear ? &stresses : nullptr,
                                     inertia ? &local : nullptr);
        ElasticResult combined;
        combined.displacement.assign(source.points.size(), Eigen::Vector3d::Zero());
        combined.vonMises.resize(source.cells.size());
        for (std::size_t i = 0; i < part.nodes.size(); ++i)
            combined.displacement[part.nodes[i]] = solid.displacement[i];
        for (std::size_t i = 0; i < part.cells.size(); ++i)
            combined.vonMises[part.cells[i]] = solid.vonMises[i];
        return combined;
    }
    auto mesh = makeTubeMesh(source, innerRadius, reference);
    mfem::H1_FECollection basis(1, 3);
    mfem::FiniteElementSpace space(&mesh, &basis, 3);
    const int groups = mesh.bdr_attributes.Max();
    mfem::Array<int> fixed(groups), loaded(groups), essential;
    fixed = 0;
    loaded = 0;
    mfem::Vector load(3);
    load = 0.0;
    load[2] = clamp == Inlet ? traction : -traction;
    mfem::VectorConstantCoefficient force(load);
    mfem::ConstantCoefficient pressure(traction);
    mfem::FiniteElementSpace scalar(&mesh, &basis);
    mfem::GridFunction values(&scalar);
    mfem::GridFunctionCoefficient distributed(&values);
    if (nodalPressure)
        for (int i = 0; i < mesh.GetNV(); ++i)
            values[i] = nodalPressure->at(i);
    mfem::GridFunction shearValues(&space);
    mfem::VectorGridFunctionCoefficient shearLoad(&shearValues);
    mfem::LinearForm rhs(&space);
    if (innerRadius > 0)
    {
        fixed[Inlet - 1] = 1;
        if (source.vessel.empty())
            fixed[Outlet - 1] = 1;
        if (!source.branchPorts.empty())
            fixed[RightOutlet - 1] = 1;
        loaded[InnerWall - 1] = 1;
        // The solid's outward normal points into the lumen. Pressure acts against it.
        mfem::Coefficient& loadPressure = nodalPressure ? static_cast<mfem::Coefficient&>(distributed) : pressure;
        rhs.AddBoundaryIntegrator(new mfem::VectorBoundaryFluxLFIntegrator(loadPressure, -1.0), loaded);
        if (shear)
        {
            for (int i = 0; i < mesh.GetNV(); ++i)
                for (int d = 0; d < 3; ++d)
                    shearValues[space.DofToVDof(i,d)] = shear->at(i)[d];
            rhs.AddBoundaryIntegrator(new mfem::VectorBoundaryLFIntegrator(shearLoad), loaded);
        }
    }
    else
    {
        fixed[clamp - 1] = 1;
        loaded[(clamp == Inlet ? Outlet : Inlet) - 1] = 1;
        rhs.AddBoundaryIntegrator(new mfem::VectorBoundaryLFIntegrator(force), loaded);
    }
    space.GetEssentialTrueDofs(fixed, essential);
    // Backward Euler eliminates wall velocity: (K + M/dt^2) u = f + M (u_old + dt v_old)/dt^2.
    mfem::ConstantCoefficient mass(inertia ? inertia->factor : 0);
    mfem::GridFunction history(&space);
    mfem::VectorGridFunctionCoefficient previous(&history);
    if (inertia)
    {
        for (int i = 0; i < mesh.GetNV(); ++i)
            for (int d = 0; d < 3; ++d)
                history[space.DofToVDof(i,d)] = inertia->factor * inertia->predictor.at(i)[d];
        rhs.AddDomainIntegrator(new mfem::VectorDomainLFIntegrator(previous));
    }
    rhs.Assemble();
    mfem::ConstantCoefficient mu(young / (2 * (1 + poisson)));
    mfem::ConstantCoefficient lambda(young * poisson / ((1 + poisson) * (1 - 2 * poisson)));
    mfem::BilinearForm stiffness(&space);
    stiffness.AddDomainIntegrator(new mfem::ElasticityIntegrator(lambda, mu));
    if (inertia)
        stiffness.AddDomainIntegrator(new mfem::VectorMassIntegrator(mass));
    stiffness.Assemble();
    mfem::GridFunction u(&space);
    u = 0.0;
    mfem::SparseMatrix A;
    mfem::Vector X, B;
    stiffness.FormLinearSystem(essential, u, rhs, A, X, B);
    mfem::GSSmoother preconditioner(A);
    mfem::CGSolver solver;
    solver.SetPreconditioner(preconditioner);
    solver.SetOperator(A);
    solver.SetRelTol(1e-11);
    solver.SetMaxIter(2000);
    solver.Mult(B, X);
    if (!solver.GetConverged())
        throw std::runtime_error("Elasticity solve did not converge");
    stiffness.RecoverFEMSolution(X, rhs, u);

    ElasticResult result;
    result.displacement.resize(mesh.GetNV());
    for (int i = 0; i < mesh.GetNV(); ++i)
        for (int d = 0; d < 3; ++d)
            result.displacement[i][d] = u[space.DofToVDof(i, d)];

    // Linear tetrahedra have constant strain. The volumetric stress cancels
    // in von Mises, leaving only 2 mu times the deviatoric strain.
    result.vonMises.reserve(source.cells.size());
    for (const auto& c : source.cells)
    {
        Eigen::Matrix3d dx, du;
        for (int j = 0; j < 3; ++j)
        {
            dx.col(j) = source.points[c[j+1]] - source.points[c[0]];
            du.col(j) = result.displacement[c[j+1]] - result.displacement[c[0]];
        }
        const Eigen::Matrix3d gradient = du * dx.inverse();
        Eigen::Matrix3d strain = 0.5 * (gradient + gradient.transpose());
        const double mean = strain.trace() / 3;
        strain.diagonal().array() -= mean;
        result.vonMises.push_back(std::sqrt(1.5) * young / (1 + poisson) * strain.norm());
    }
    return result;
}

ElasticResult solveTension(const MeshData& source, double young, double poisson, double traction,
                           TubeBoundary clamp)
{
    return solveTube(source, young, poisson, traction, clamp, 0, nullptr);
}

ElasticResult solveWallPressure(const MeshData& source, double innerRadius, double young, double poisson,
                                const std::vector<double>& nodalPressure, const MeshData& reference,
                                const std::vector<Eigen::Vector3d>& shear, const WallInertia* inertia)
{
    if (!(innerRadius > 0) || nodalPressure.size() != source.points.size())
        throw std::invalid_argument("Invalid wall pressure field");
    return solveTube(source, young, poisson, 0, Inlet, innerRadius, &reference, &nodalPressure,
                     shear.empty() ? nullptr : &shear, inertia);
}

ElasticResult solvePressure(const MeshData& source, double innerRadius, double young,
                            double poisson, double pressure, const MeshData* reference)
{
    if (!(innerRadius > 0) || pressure < 0)
        throw std::invalid_argument("Expected a positive bore radius and nonnegative pressure");
    return solveTube(source, young, poisson, pressure, Inlet, innerRadius, reference ? reference : &source);
}
}
