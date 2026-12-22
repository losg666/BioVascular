#include "TubeElasticity.h"
#include "TubeFlow.h"
#include "TubeElectromagnetics.h"
#include "TubeCoupling.h"
#include <numbers>
#include <mfem.hpp>
#include "TubeSample.h"
#include "TubeMorph.h"
#include <gtest/gtest.h>

TEST(Electromagnetics, InsulatedPlugFlow)
{
    auto tube = bio::makeTubeSample(4);
    for (auto& point : tube.points)
        point *= 1e-3;
    std::vector<Eigen::Vector3d> velocity(tube.points.size(), {0, 0, 0.1});
    const auto result = bio::solveElectromagnetics(tube, velocity, {3, 0, 0}, 0.7);
    for (std::size_t i = 0; i < tube.points.size(); ++i)
        EXPECT_NEAR(result.potential[i], 0.3 * tube.points[i].y(), 1e-12);
    for (std::size_t i = 0; i < tube.cells.size(); ++i)
    {
        EXPECT_NEAR(result.electricField[i].y(), -0.3, 1e-9);
        EXPECT_LT(result.currentDensity[i].norm(), 1e-9);
    }
    EXPECT_LT(result.joulePower, 1e-26);
    const auto parallel = bio::solveElectromagnetics(tube, velocity, {0,0,3}, 0.7);
    EXPECT_EQ(parallel.joulePower, 0);
    EXPECT_THROW(bio::solveElectromagnetics(tube, velocity, {1,0,0}, 0), std::invalid_argument);
}

TEST(Electromagnetics, FieldReversalAndHeating)
{
    const auto tube = bio::makeTubeSample(4);
    std::vector<Eigen::Vector3d> velocity;
    for (const auto& x : tube.points)
        velocity.emplace_back(0, 0, 1 - x.head<2>().squaredNorm());
    const auto forward = bio::solveElectromagnetics(tube, velocity, {3,0,0}, 0.7);
    const auto reverse = bio::solveElectromagnetics(tube, velocity, {-3,0,0}, 0.7);
    const auto twice = bio::solveElectromagnetics(tube, velocity, {3,0,0}, 1.4);
    EXPECT_GT(forward.joulePower, 0);
    double work = 0;
    for (std::size_t i = 0; i < velocity.size(); ++i)
        work += velocity[i].dot(forward.nodalForce[i]);
    EXPECT_NEAR(work, -forward.joulePower, 1e-9*forward.joulePower);
    EXPECT_NEAR(twice.joulePower, 2*forward.joulePower, 1e-10);
    for (std::size_t i = 0; i < tube.cells.size(); ++i)
    {
        EXPECT_LT((forward.currentDensity[i]+reverse.currentDensity[i]).norm(), 1e-10);
        EXPECT_LT((forward.lorentzForce[i]-reverse.lorentzForce[i]).norm(), 1e-10);
        EXPECT_LT((twice.lorentzForce[i]-2*forward.lorentzForce[i]).norm(), 1e-10);
    }
}

TEST(Flow, PoiseuilleAndCoupling)
{
    const auto tube = bio::makeHollowTube(1, 0.2);
    const auto flow = bio::solveStokes(tube, 2, 1, 0.5);
    const double exact = std::numbers::pi / 24;
    std::cout << "Q_in=" << flow.inletFlow << " Q_out=" << flow.outletFlow
              << " exact=" << exact << " center=" << flow.velocity[0].z() << '\n';
    EXPECT_NEAR(flow.inletFlow, exact, 0.05*exact);
    EXPECT_NEAR(flow.outletFlow, flow.inletFlow, 1e-7);
    const auto middle = flow.velocity.size() / (bio::tubeLayers + 1) * (bio::tubeLayers / 2);
    EXPECT_NEAR(flow.velocity[middle].z(), 1.0/12, 0.006);
    for (std::size_t i = 0; i < flow.velocity.size(); ++i)
        if (flow.lumen.points[i].head<2>().norm() > 0.999)
            EXPECT_LT(flow.velocity[i].norm(), 1e-10);
    for (std::size_t i = 0; i < tube.points.size(); i += 3)
        EXPECT_NEAR(flow.wallPressure[i], 2-tube.points[i].z()/6, 0.05);
    const auto coupled = bio::solveWallPressure(tube, 1, 1000, 0.3, flow.wallPressure, tube);
    EXPECT_GT(coupled.displacement[3*bio::tubeSectors*4].norm(), coupled.displacement[3*bio::tubeSectors*12].norm());

    bio::MeshData narrowed;
    ASSERT_EQ(bio::narrowTube(tube, {0, 6, 0.25, 0}, narrowed), "");
    const auto reduced = bio::solveStokes(narrowed, 2, 1, 0.5);
    std::cout << "Narrowed Q=" << reduced.inletFlow << '\n';
    EXPECT_GT(reduced.inletFlow, 0);
    EXPECT_LT(reduced.inletFlow, flow.inletFlow);
    EXPECT_NEAR(reduced.outletFlow, reduced.inletFlow, 1e-7);
    EXPECT_THROW(bio::solveStokes(tube, 2, 1, 0), std::invalid_argument);
}

TEST(Flow, MillimetreTubeInSI)
{
    auto tube = bio::makeHollowTube(1, 0.2);
    for (auto& point : tube.points)
        point *= 1e-3;
    const double drop = 0.01 * 133.322387415;
    const auto flow = bio::solveStokes(tube, 90 * 133.322387415, 89.99 * 133.322387415, 0.0035);
    const double exact = std::numbers::pi * 1e-12 * drop / (8 * 0.0035 * 0.006);
    EXPECT_NEAR(flow.inletFlow, exact, 0.05 * exact);
    EXPECT_NEAR(flow.inletFlow, flow.outletFlow, 1e-6 * exact);
    for (const auto& point : flow.lumen.points)
        if (point.z() > 0.0059)
            EXPECT_EQ(point.z(), 0.006);
}

TEST(Flow, MagneticFeedback)
{
    auto tube = bio::makeHollowTube(1, 0.2);
    for (auto& x : tube.points)
        x *= 1e-3;
    const auto off = bio::solveNavierStokes(tube, 1.33, 0, 0.0035, 1050);
    const auto on = bio::solveNavierStokes(tube, 1.33, 0, 0.0035, 1050, {{7,0,0}, 0.7});
    const auto reverse = bio::solveNavierStokes(tube, 1.33, 0, 0.0035, 1050, {{-7,0,0}, 0.7});
    EXPECT_LT(on.inletFlow, off.inletFlow);
    EXPECT_NEAR(on.inletFlow, reverse.inletFlow, off.inletFlow*1e-8);
    EXPECT_NEAR(on.inletFlow, on.outletFlow, off.inletFlow*1e-6);
    EXPECT_LE(on.forceResidual, 1e-9);
    EXPECT_LE(on.velocityResidual, 1e-6);
    bio::SolveProgress stop;
    stop.cancelled = true;
    EXPECT_THROW(bio::solveCoupledTube(tube, tube, 0.001, 1.2e6, 0.45, 1.33, 0, 0.0035, 1050,
                                         {}, &stop), std::runtime_error);
}

TEST(Flow, TwoWay)
{
    const auto tube = bio::makeHollowTube(1, 0.2);
    const auto rigid = bio::solveCoupledTube(tube, tube, 1, 1e9, 0.3, 2, 1, 1, 1);
    EXPECT_EQ(rigid.flow.iterations, 1);
    EXPECT_NEAR(rigid.flow.inletFlow, std::numbers::pi/48, 0.003);
    EXPECT_NEAR(rigid.flow.wallShear[8*72].z(), 1.0/12, 0.025);
    EXPECT_GT(rigid.flow.picardIterations, 0);
    bio::MeshData narrow;
    ASSERT_EQ(bio::narrowTube(tube, {0, 6, 0.25, 0}, narrow), "");
    const auto result = bio::solveCoupledTube(narrow, tube, 1, 1000, 0.3, 2, 1, 1, 1);
    const auto& f = result.flow;
    std::cout << "Rigid Q=" << f.rigidFlow << " coupled Q=" << f.inletFlow << " outlet=" << f.outletFlow
              << " steps=" << f.iterations << " residual=" << f.residual << " Picard=" << f.picardIterations << '\n';
    EXPECT_GT(f.inletFlow, f.rigidFlow);
    EXPECT_NEAR(f.inletFlow, f.outletFlow, 1e-7);
    EXPECT_GT(f.iterations, 1);
    EXPECT_LT(f.residual, 1e-5);
    EXPECT_LT((f.lumen.points[9*97-24] - narrow.points[8*72] - result.wall.displacement[8*72]).norm(), 1e-5);
    const auto stokes = bio::solveStokes(narrow, 2, 1, 1);
    const auto inertial = bio::solveNavierStokes(narrow, 2, 1, 1, 10);
    EXPECT_GT(std::abs(stokes.wallPressure[8*72] - inertial.wallPressure[8*72]), 1e-6);
    const auto pressureOnly = bio::solveWallPressure(narrow, 1, 1000, 0.3, f.wallPressure, tube);
    EXPECT_GT(result.wall.displacement[8*72].z(), pressureOnly.displacement[8*72].z());
}

TEST(Solid, HollowTubePressure)
{
    const auto tube = bio::makeHollowTube(1, 0.2);
    auto mesh = bio::makeTubeMesh(tube, 1);
    int counts[5]{};
    for (int i = 0; i < mesh.GetNBE(); ++i)
        ++counts[mesh.GetBdrAttribute(i)];
    EXPECT_EQ(counts[bio::Inlet], 96);
    EXPECT_EQ(counts[bio::Outlet], 96);
    EXPECT_EQ(counts[bio::InnerWall], 768);
    EXPECT_EQ(counts[bio::Wall], 768);
    for (std::size_t i = 0; i < tube.cells.size(); ++i)
        ASSERT_GT(bio::signedVolume(tube.tetrahedron(i)), 0);

    const auto a = bio::solvePressure(tube, 1, 1000, 0.3, 2);
    const auto uniform = bio::solveStokes(tube, 2, 2, 1);
    EXPECT_EQ(uniform.inletFlow, 0);
    const auto same = bio::solveWallPressure(tube, 1, 1000, 0.3, uniform.wallPressure, tube);
    EXPECT_NEAR(same.peaks()[0], a.peaks()[0], 1e-10);
    EXPECT_NEAR(same.peaks()[1], a.peaks()[1], 1e-8);
    const auto b = bio::solvePressure(tube, 1, 1000, 0.3, 4);
    for (std::size_t i = 0; i < tube.points.size(); ++i)
    {
        const auto& p = tube.points[i];
        if (p.z() == 0 || p.z() == 6)
            EXPECT_NEAR(a.displacement[i].norm(), 0, 1e-12);
        if (p.z() == 3)
            EXPECT_GT(p.head<2>().dot(a.displacement[i].head<2>()), 0);
        EXPECT_LT((b.displacement[i] - 2 * a.displacement[i]).norm(), 1e-9);
    }
    for (std::size_t i = 0; i < tube.cells.size(); ++i)
        EXPECT_NEAR(b.vonMises[i], 2 * a.vonMises[i], 1e-7);
    EXPECT_THROW(bio::solvePressure(tube, 0.8, 1000, 0.3, 2), std::invalid_argument);

    bio::MeshData narrowed;
    ASSERT_EQ(bio::narrowTube(tube, {0, 6, 0.25, 0}, narrowed), "");
    auto edited = bio::makeTubeMesh(narrowed, 1, &tube);
    ASSERT_EQ(edited.GetNBE(), mesh.GetNBE());
    for (int i = 0; i < edited.GetNBE(); ++i)
        ASSERT_EQ(edited.GetBdrAttribute(i), mesh.GetBdrAttribute(i));
    const auto c = bio::solvePressure(narrowed, 1, 1000, 0.3, 2, &tube);
    EXPECT_NE(c.vonMises, a.vonMises);
    std::swap(narrowed.nodeIds[0], narrowed.nodeIds[1]);
    EXPECT_THROW(bio::makeTubeMesh(narrowed, 1, &tube), std::invalid_argument);
}

TEST(Solid, RejectDegenerateCellsAndMissingCaps)
{
    auto tube = bio::makeTubeSample(2);
    tube.points.back().z() += 0.1;
    EXPECT_THROW(bio::makeTubeMesh(tube), std::invalid_argument);
    tube = bio::makeTubeSample(2);
    tube.points[1] = tube.points[0];
    EXPECT_THROW(bio::makeTubeMesh(tube), std::invalid_argument);
}

TEST(Solid, AxialTension)
{
    const auto tube = bio::makeTubeSample(4);
    auto mesh = bio::makeTubeMesh(tube);
    ASSERT_EQ(mesh.GetNV(), tube.points.size());
    EXPECT_EQ(mesh.GetNE(), tube.cells.size());
    int counts[4]{};
    for (int i = 0; i < mesh.GetNBE(); ++i)
        ++counts[mesh.GetBdrAttribute(i)];
    EXPECT_EQ(counts[bio::Inlet], 16);
    EXPECT_EQ(counts[bio::Outlet], 16);
    EXPECT_EQ(counts[bio::Wall], 128);

    // Zero Poisson ratio gives an exact affine solution even at the clamp.
    const auto result = bio::solveTension(tube, 1000, 0, 10);
    const auto& u = result.displacement;
    ASSERT_EQ(result.vonMises.size(), tube.cells.size());
    for (double stress : result.vonMises)
        EXPECT_NEAR(stress, 10, 1e-7);
    for (std::size_t i = 0; i < u.size(); ++i)
    {
        EXPECT_NEAR(u[i].x(), 0, 1e-9);
        EXPECT_NEAR(u[i].y(), 0, 1e-9);
        EXPECT_NEAR(u[i].z(), 0.01 * tube.points[i].z(), 1e-9);
    }
    const auto reverse = bio::solveTension(tube, 1000, 0, 10, bio::Outlet);
    for (std::size_t i = 0; i < u.size(); ++i)
        EXPECT_NEAR(reverse.displacement[i].z(), 0.01 * (tube.points[i].z() - 1.5), 1e-9);
    EXPECT_THROW(bio::solveTension(tube, 1000, 0.5, 10), std::invalid_argument);
}
