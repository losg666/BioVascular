#pragma once
#include <mfem.hpp>
#include <Eigen/Sparse>
#include <memory>

namespace bio
{
// Piecewise constant aggregation keeps coarse matrices sparse on tetrahedral
// meshes. Each level uses forward/backward Gauss-Seidel around the correction.
class PressureCycle
{
    using Matrix = Eigen::SparseMatrix<double,Eigen::RowMajor>;
    Matrix a, prolongation;
    Eigen::VectorXd diagonal;
    std::unique_ptr<PressureCycle> coarse;
    Eigen::SimplicialLDLT<Eigen::SparseMatrix<double>> direct;
public:
    explicit PressureCycle(Matrix matrix) : a(std::move(matrix)), diagonal(a.diagonal())
    {
        const int n = int(a.rows());
        if (n < 2500)
        {
            direct.compute(a);
            if (direct.info() != Eigen::Success)
                throw std::runtime_error("Pressure coarse factorization failed");
            return;
        }
        std::vector<int> group(n,-1);
        int count = 0;
        for (int i = 0; i < n; ++i)
        {
            if (group[i] >= 0)
                continue;
            double strongest = 0;
            int neighbor = -1;
            for (Matrix::InnerIterator entry(a,i); entry; ++entry)
            {
                int j = int(entry.col());
                if (j != i && -entry.value() > strongest)
                {
                    strongest = -entry.value();
                    neighbor = j;
                }
            }
            if (neighbor < 0)
                continue;
            if (group[neighbor] >= 0)
            {
                group[i] = group[neighbor];
                continue;
            }
            group[i] = count;
            for (Matrix::InnerIterator entry(a,i); entry; ++entry)
                if (group[entry.col()] < 0 && -entry.value() > 0.15*strongest)
                    group[entry.col()] = count;
            ++count;
        }
        if (count == n)
            throw std::runtime_error("Cannot coarsen pressure operator");
        prolongation.resize(n,count);
        prolongation.reserve(n);
        for (int i = 0; i < n; ++i)
        {
            prolongation.startVec(i);
            if (group[i] >= 0)
                prolongation.insertBack(i,group[i]) = 1;
        }
        prolongation.finalize();
        coarse = std::make_unique<PressureCycle>(prolongation.transpose()*(a*prolongation));
    }

    Eigen::VectorXd apply(const Eigen::Ref<const Eigen::VectorXd>& rhs) const
    {
        if (!coarse)
            return direct.solve(rhs);
        Eigen::VectorXd x = Eigen::VectorXd::Zero(rhs.size());
        for (int i = 0; i < rhs.size(); ++i)
            x[i] = (rhs[i]-a.row(i).dot(x))/diagonal[i];
        const Eigen::VectorXd residual = prolongation.transpose()*(rhs-a*x);
        x += 1.6*(prolongation*coarse->apply(residual));
        for (int i = int(rhs.size())-1; i >= 0; --i)
            x[i] += (rhs[i]-a.row(i).dot(x))/diagonal[i];
        return x;
    }
};

// For short time steps the Schur inverse also needs an inverse Laplacian.
// Pressure is anchored at open ends. No velocity or pressure BC is changed
// in the actual saddle-point system.
class TransientPressure final : public mfem::Solver
{
    mfem::GSSmoother mass;
    double scale;
    std::unique_ptr<PressureCycle> cycle;
public:
    TransientPressure(mfem::SparseMatrix& m, mfem::FiniteElementSpace& p,
                      const mfem::Array<int>& wall, double transient)
        : Solver(m.Height()), mass(m), scale(transient)
    {
        mfem::BilinearForm stiffness(&p);
        stiffness.AddDomainIntegrator(new mfem::DiffusionIntegrator);
        stiffness.Assemble();
        stiffness.Finalize(0);
        auto& a = stiffness.SpMat();
        mfem::Array<int> ports(wall.Size()), dofs;
        for (int i = 0; i < wall.Size(); ++i)
            ports[i] = !wall[i];
        p.GetEssentialTrueDofs(ports,dofs);
        for (int i : dofs)
            a.EliminateRowCol(i);
        using Matrix = Eigen::SparseMatrix<double,Eigen::RowMajor>;
        Matrix matrix = Eigen::Map<const Matrix>(height,height,a.NumNonZeroElems(),a.GetI(),a.GetJ(),a.GetData());
        matrix = Matrix(matrix.transpose());
        matrix.prune(0.0);
        cycle = std::make_unique<PressureCycle>(std::move(matrix));
    }
    void SetOperator(const mfem::Operator&) override { throw std::logic_error("Fixed pressure operator"); }
    void Mult(const mfem::Vector& x, mfem::Vector& y) const override
    {
        mass.Mult(x,y);
        Eigen::Map<Eigen::VectorXd>(y.GetData(),height) += scale*cycle->apply(
            Eigen::Map<const Eigen::VectorXd>(x.GetData(),height));
    }
};
}
