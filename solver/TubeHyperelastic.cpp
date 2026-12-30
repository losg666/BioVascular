#include "TubeHyperelastic.h"
#include "MeshValidation.h"
#include "VesselMesh.h"
#include <Eigen/Geometry>
#include <Eigen/SparseLU>
#include <mfem.hpp>
#include <cmath>
#include <numeric>
#include <stdexcept>

namespace bio
{
namespace
{
using Matrix = Eigen::Matrix3d;
using Vector = Eigen::Vector3d;
using Entries = std::vector<Eigen::Triplet<double>>;

Matrix edges(const Positions& x, const TetCell& cell)
{
    Matrix result;
    for (int i = 0; i < 3; ++i)
        result.col(i) = x[cell[i+1]] - x[cell[0]];
    return result;
}

struct Element
{
    Matrix inverse;
    Eigen::Matrix<double, 3, 4> gradient;
    double volume;
};

void addBlock(Entries& entries, int row, int col, const Matrix& value)
{
    if (row < 0 || col < 0)
        return;
    for (int j = 0; j < 3; ++j)
        for (int i = 0; i < 3; ++i)
            entries.emplace_back(row+i, col+j, value(i,j));
}

struct WallLoad
{
    std::vector<double> pressure;
    Positions shear, predictor;
    double inertia = 0;
};
}

struct HyperelasticWall::Model
{
    VesselDomain solid;
    Positions rest;
    std::vector<Element> elements;
    std::vector<Face> lumen;
    std::vector<int> dof;
    std::size_t nodeCount, cellCount;
    int freeCount = 0;
    double mu, lambda;

    void updateRest();
    bool assemble(const Positions& positions, const WallLoad& load, Eigen::VectorXd& residual,
                  Entries* tangent) const;
    Positions equilibrate(Positions positions, const WallLoad& load) const;
};

void HyperelasticWall::Model::updateRest()
{
    elements.clear();
    elements.reserve(solid.mesh.cells.size());
    for (const auto& cell : solid.mesh.cells)
    {
        const Matrix dx = edges(rest, cell);
        const double relative = (dx * edges(solid.mesh.points, cell).inverse()).determinant();
        if (!(relative > 1e-8) || !std::isfinite(relative))
            throw std::runtime_error("Invalid unloaded wall element");
        auto& element = elements.emplace_back();
        element.inverse = dx.inverse();
        element.volume = std::abs(dx.determinant()) / 6;
        element.gradient.rightCols<3>() = element.inverse.transpose();
        element.gradient.col(0) = -element.gradient.rightCols<3>().rowwise().sum();
    }
}

bool HyperelasticWall::Model::assemble(const Positions& x, const WallLoad& load, Eigen::VectorXd& residual,
                                       Entries* tangent) const
{
    residual.setZero(freeCount);
    for (std::size_t k = 0; k < elements.size(); ++k)
    {
        const auto& cell = solid.mesh.cells[k];
        const auto& e = elements[k];
        const Matrix f = edges(x, cell) * e.inverse;
        const double j = f.determinant();
        if (!(j > 1e-8) || !std::isfinite(j))
            return false;
        // Compressible Neo-Hookean stress and its consistent material tangent.
        const double c = lambda * std::log(j) - mu;
        const Matrix inverseT = f.inverse().transpose();
        const Matrix stress = mu*f + c*inverseT;
        const double m = load.inertia * e.volume / 20;
        for (int a = 0; a < 4; ++a)
        {
            const int row = dof[cell[a]];
            if (row < 0)
                continue;
            const Vector ga = e.gradient.col(a);
            const Vector qa = inverseT * ga;
            auto force = residual.segment<3>(row);
            force += e.volume * stress * ga;
            for (int b = 0; b < 4; ++b)
            {
                const double mass = m * (1 + (a == b));
                if (mass > 0)
                    force += mass * (x[cell[b]] - load.predictor[cell[b]]);
                if (!tangent || dof[cell[b]] < 0)
                    continue;
                const Vector gb = e.gradient.col(b);
                const Vector qb = inverseT * gb;
                Matrix block = lambda * qa * qb.transpose() - c * qb * qa.transpose();
                block.diagonal().array() += mu * ga.dot(gb);
                block *= e.volume;
                block.diagonal().array() += mass;
                addBlock(*tangent, row, dof[cell[b]], block);
            }
        }
    }

    // Integrate interpolated pressure and shear on the current surface. The
    // oriented area vector points out of the solid, into the lumen.
    for (const auto& face : lumen)
    {
        const Vector u = x[face[1]] - x[face[0]];
        const Vector v = x[face[2]] - x[face[0]];
        const Vector normal = u.cross(v);
        const double area = normal.norm();
        if (!(area > 0))
            return false;
        const double pressure = load.pressure[face[0]] + load.pressure[face[1]] + load.pressure[face[2]];
        Vector shear = Vector::Zero();
        if (!load.shear.empty())
            shear = load.shear[face[0]] + load.shear[face[1]] + load.shear[face[2]];
        for (int a = 0; a < 3; ++a)
        {
            const int row = dof[face[a]];
            if (row < 0)
                continue;
            const double p = (pressure + load.pressure[face[a]]) / 24;
            Vector t = shear / 24;
            if (!load.shear.empty())
                t += load.shear[face[a]] / 24;
            residual.segment<3>(row) += p * normal - t * area;
            if (!tangent)
                continue;
            for (int b = 0; b < 3; ++b)
            {
                Matrix block;
                for (int d = 0; d < 3; ++d)
                {
                    const Vector axis = Vector::Unit(d);
                    Vector delta = Vector::Zero();
                    if (b != 2)
                        delta += (b == 0 ? -1 : 1) * axis.cross(v);
                    if (b != 1)
                        delta += (b == 0 ? -1 : 1) * u.cross(axis);
                    block.col(d) = p * delta - t * (normal.dot(delta) / area);
                }
                addBlock(*tangent, row, dof[face[b]], block);
            }
        }
    }
    return residual.allFinite();
}

Positions HyperelasticWall::Model::equilibrate(Positions x, const WallLoad& load) const
{
    Eigen::VectorXd residual, trialResidual;
    Eigen::SparseLU<Eigen::SparseMatrix<double>> solver;
    Positions trial = x;
    double tolerance = 0;
    for (int step = 0; step < 35; ++step)
    {
        Entries tangent;
        if (!assemble(x, load, residual, &tangent))
            throw std::runtime_error("Invalid deformation in hyperelastic wall");
        const double norm = residual.norm();
        if (step == 0)
        {
            double volume = 0;
            for (const auto& element : elements)
                volume += element.volume;
            const double area = std::pow(volume/elements.size(), 2.0/3);
            // Assembled forces have a roundoff floor even at zero applied load.
            const double resolution = 1e-12 * (mu+lambda) * area * std::sqrt(freeCount);
            tolerance = std::max(1e-8 * norm, resolution);
        }
        if (norm <= tolerance)
            return x;
        Eigen::SparseMatrix<double> matrix(freeCount, freeCount);
        matrix.setFromTriplets(tangent.begin(), tangent.end());
        if (step == 0)
            solver.analyzePattern(matrix);
        solver.factorize(matrix);
        if (solver.info() != Eigen::Success)
            throw std::runtime_error("Hyperelastic wall tangent is singular");
        const Eigen::VectorXd update = solver.solve(-residual);
        bool accepted = false;
        for (double scale = 1; scale >= 1.0/4096; scale *= 0.5)
        {
            for (std::size_t i = 0; i < dof.size(); ++i)
                if (dof[i] >= 0)
                    trial[i] = x[i] + scale*update.segment<3>(dof[i]);
            if (assemble(trial, load, trialResidual, nullptr) && trialResidual.norm() < norm)
            {
                x.swap(trial);
                accepted = true;
                break;
            }
        }
        if (!accepted)
            break;
    }
    throw std::runtime_error("Hyperelastic wall did not converge; residual / tolerance: " +
                             std::to_string(residual.norm()/tolerance));
}

HyperelasticWall::HyperelasticWall(const MeshData& wall, const MeshData& boundaryReference, double radius,
                                   double young, double poisson, double referencePressure)
    : model(std::make_unique<Model>())
{
    if (!(radius > 0 && young > 0 && poisson >= 0 && poisson < 0.5 && referencePressure >= 0) ||
        !std::isfinite(radius + young + referencePressure))
        throw std::invalid_argument("Invalid hyperelastic wall material or reference pressure");
    auto& m = *model;
    m.mu = young / (2 * (1 + poisson));
    m.lambda = young * poisson / ((1 + poisson) * (1 - 2 * poisson));
    m.nodeCount = wall.points.size();
    m.cellCount = wall.cells.size();
    if (wall.vessel.empty())
    {
        m.solid.mesh = wall;
        m.solid.nodes.resize(m.nodeCount);
        m.solid.cells.resize(m.cellCount);
        std::iota(m.solid.nodes.begin(), m.solid.nodes.end(), 0);
        std::iota(m.solid.cells.begin(), m.solid.cells.end(), 0);
    }
    else
    {
        if (const auto error = validateVessel(wall); !error.empty())
            throw std::invalid_argument(error);
        m.solid = extractDomain(wall, 2);
    }
    const auto& mesh = m.solid.mesh;
    auto tagged = makeTubeMesh(mesh, radius, wall.vessel.empty() ? &boundaryReference : nullptr);
    m.dof.assign(mesh.points.size(), 0);
    mfem::Array<int> vertices;
    for (int i = 0; i < tagged.GetNBE(); ++i)
    {
        tagged.GetBdrElementVertices(i, vertices);
        const int attr = tagged.GetBdrAttribute(i);
        if (attr == InnerWall)
        {
            Face face{std::size_t(vertices[0]), std::size_t(vertices[1]), std::size_t(vertices[2])};
            int cell, info;
            tagged.GetBdrElementAdjacentElement(i, cell, info);
            for (auto node : mesh.cells[cell])
            {
                if (node == face[0] || node == face[1] || node == face[2])
                    continue;
                const auto& x = mesh.points;
                if ((x[face[1]]-x[face[0]]).cross(x[face[2]]-x[face[0]]).dot(x[node]-x[face[0]]) > 0)
                    std::swap(face[1], face[2]);
                break;
            }
            m.lumen.push_back(face);
        }
        else if (attr == Inlet || (wall.vessel.empty() && (attr == Outlet || attr == RightOutlet)))
            for (int node : vertices)
                m.dof[node] = -1;
    }
    for (int& dof : m.dof)
        if (dof >= 0)
        {
            dof = m.freeCount;
            m.freeCount += 3;
        }
    if (m.lumen.empty() || !m.freeCount || m.freeCount == 3*m.dof.size())
        throw std::invalid_argument("Hyperelastic wall needs a loaded lumen and fixed and free nodes");
    m.rest = mesh.points;
    m.updateRest();
    if (referencePressure == 0)
        return;

    // Recover an unloaded mesh whose inflation reproduces the supplied geometry.
    WallLoad preload;
    preload.pressure.assign(mesh.points.size(), referencePressure);
    for (int k = 0; k < 40; ++k)
    {
        const auto inflated = m.equilibrate(mesh.points, preload);
        double error = 0;
        for (std::size_t i = 0; i < inflated.size(); ++i)
        {
            const Vector correction = mesh.points[i] - inflated[i];
            error = std::max(error, correction.norm());
        }
        if (error <= 1e-9 * radius)
            return;
        for (std::size_t i = 0; i < inflated.size(); ++i)
            m.rest[i] += 0.8 * (mesh.points[i] - inflated[i]);
        m.updateRest();
    }
    throw std::runtime_error("Wall prestress initialization did not converge");
}

HyperelasticWall::~HyperelasticWall() = default;

ElasticResult HyperelasticWall::solve(const std::vector<double>& pressure, const Positions& shear,
                                      const WallInertia* inertia, const Positions& guess) const
{
    const auto& m = *model;
    if (pressure.size() != m.nodeCount || (!shear.empty() && shear.size() != m.nodeCount) ||
        (!guess.empty() && guess.size() != m.nodeCount) ||
        (inertia && (inertia->predictor.size() != m.nodeCount || !(inertia->factor >= 0) ||
                     !std::isfinite(inertia->factor))))
        throw std::invalid_argument("Invalid hyperelastic wall load");
    Positions positions = m.solid.mesh.points;
    WallLoad load;
    if (inertia)
        load.inertia = inertia->factor;
    for (std::size_t i = 0; i < positions.size(); ++i)
    {
        const auto node = m.solid.nodes[i];
        load.pressure.push_back(pressure[node]);
        if (!shear.empty())
            load.shear.push_back(shear[node]);
        if (inertia)
            load.predictor.push_back(positions[i] + inertia->predictor[node]);
        if (!guess.empty() && m.dof[i] >= 0)
            positions[i] += guess[node];
    }
    const auto deformed = m.equilibrate(std::move(positions), load);
    ElasticResult result;
    result.displacement.assign(m.nodeCount, Vector::Zero());
    result.vonMises.resize(m.cellCount);
    for (std::size_t i = 0; i < deformed.size(); ++i)
        result.displacement[m.solid.nodes[i]] = deformed[i] - m.solid.mesh.points[i];
    for (std::size_t i = 0; i < m.elements.size(); ++i)
    {
        const Matrix f = edges(deformed, m.solid.mesh.cells[i]) * m.elements[i].inverse;
        Matrix deviator = f * f.transpose();
        deviator.diagonal().array() -= deviator.trace() / 3;
        result.vonMises[m.solid.cells[i]] = std::sqrt(1.5) * m.mu / f.determinant() * deviator.norm();
    }
    return result;
}
}
