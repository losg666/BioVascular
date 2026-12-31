#include "TubeElasticity.h"
#include "TubeHyperelastic.h"
#include "CenterlineVessel.h"
#include "TubeFlow.h"
#include "TubeElectromagnetics.h"
#include "TubeCoupling.h"
#include <numbers>
#include <mfem.hpp>
#include "TubeSample.h"
#include "BranchSample.h"
#include "TubeMorph.h"
#include <gtest/gtest.h>

#include "MeshQuality.h"
#include <chrono>
#include <Eigen/LU>

TEST(WallLayers, GradingAndInterfaces)
{
    const bio::WallLayers outward{3, 2, false}, inward{3, 2, true};
    EXPECT_EQ(outward.offsets(7), (std::vector<double>{0,1,3,7}));
    EXPECT_EQ(inward.offsets(7), (std::vector<double>{0,4,6,7}));
    EXPECT_THROW((bio::WallLayers{0}.offsets(1)), std::invalid_argument);
    EXPECT_THROW((bio::WallLayers{4, 0.9}.offsets(1)), std::invalid_argument);
    const auto curve = bio::makeCenterlineVessel({{0,0,0},{0.4,0,3},{0.8,0.4,6}}, 1, 0.2, {}, inward);
    EXPECT_GT(curve.minimumJacobian, 0);
    const auto branch = bio::makeHollowBranch(1, 0.7, 0.2, 75, outward);
    const auto flow = bio::solveStokes(branch, 2, 1, 1);
    for (std::size_t i = 0; i < branch.points.size()/4; ++i)
    {
        ASSERT_EQ(flow.lumen.points[3*i+2], branch.points[4*i]);
        ASSERT_EQ(flow.wallPressure[4*i], flow.pressure[3*i+2]);
    }
    EXPECT_GT(bio::solvePressure(branch, 1, 1000, 0.3, 2).peaks()[0], 0);
    const auto tube = bio::makeHollowTube(1, 0.2, 16, 24, inward);
    EXPECT_EQ(bio::makeTubeLumen(tube).points, bio::makeTubeLumen(bio::makeHollowTube(1, 0.2)).points);
}

class WallStudy : public testing::TestWithParam<int> {};
INSTANTIATE_TEST_SUITE_P(Radial, WallStudy, testing::Values(1,2,3,4,6,8));

TEST_P(WallStudy, Pressure)
{
    const int n = GetParam();
    constexpr double E = 1200, nu = 0.45, p = 90 * 0.133322387415; // kPa, mm
    const auto tube = bio::makeHollowTube(1, 0.2, 16, 24, {n});
    ASSERT_EQ(tube.cells.size(), 2304*n);
    const auto start = std::chrono::steady_clock::now();
    const auto result = bio::solvePressure(tube, 1, E, nu, p);
    const double ms = std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();

    // Average hoop stress over the central two axial bands, away from clamped ends.
    double hoop = 0, volume = 0, minJ = 1, maxRatio = 0;
    for (std::size_t i = 0; i < tube.cells.size(); ++i)
    {
        const auto q = bio::evaluateQuality(tube.tetrahedron(i));
        ASSERT_GT(q.scaledJacobian, 0);
        minJ = std::min(minJ, q.scaledJacobian);
        maxRatio = std::max(maxRatio, q.edgeRatio);
        const auto& c = tube.cells[i];
        const auto& x = tube.points[c[0]];
        if (x.z() < 2.625 || x.z() > 3)
            continue;
        Eigen::Matrix3d dx, du;
        Eigen::Vector3d center = x;
        for (int j = 0; j < 3; ++j)
        {
            dx.col(j) = tube.points[c[j+1]] - x;
            du.col(j) = result.displacement[c[j+1]] - result.displacement[c[0]];
            center += tube.points[c[j+1]];
        }
        const Eigen::Matrix3d grad = du * dx.inverse();
        const auto tangent = Eigen::Vector3d(-center.y(), center.x(), 0).normalized();
        hoop += q.determinant * E/(1+nu) * (tangent.dot(grad*tangent) + nu/(1-2*nu)*grad.trace());
        volume += q.determinant;
    }
    const double u = result.displacement[8*24*(n+1)].x();
    EXPECT_GT(u, 0);
    EXPECT_GT(hoop/volume, 0);
    std::cout << "M1 " << n << " " << u << " " << hoop/volume << " " << minJ
              << " " << maxRatio << " " << ms << std::endl;
}

TEST(WallLayers, LongCylinder)
{
    // Midspan of a long fixed-end cylinder approximates plane strain.
    constexpr double a = 0.3, b = 0.36, E = 1200, nu = 0.3, p = 12;
    constexpr double A = p*a*a/(b*b-a*a);
    constexpr double exact = (1+nu)/E * A * ((1-2*nu)*a+b*b/a);
    for (int sectors : {24, 48})
    {
        const auto tube = bio::makeHollowTube(a, b-a, 48, sectors, {4});
        const auto result = bio::solvePressure(tube, a, E, nu, p);
        const double u = result.displacement[24*sectors*5].x();
        std::cout << "Lame " << sectors << " " << u << " " << exact << std::endl;
        EXPECT_NEAR(u, exact, 0.03*exact);
    }
}

TEST(Bifurcation, PressureAndSplit)
{
    const auto wall = bio::makeHollowBranch(1, 0.7, 0.2, 75);
    const auto elastic = bio::solvePressure(wall, 1, 1000, 0.3, 2, &wall);
    ASSERT_GT(elastic.peaks()[0], 0);
    for (std::size_t i = 0; i < wall.points.size(); ++i)
        if (wall.branchPorts[i] != bio::BranchPort::None)
            EXPECT_NEAR(elastic.displacement[i].norm(), 0, 1e-12);
    const auto flow = bio::solveStokes(wall, 2, 1, 1);
    EXPECT_GT(flow.leftFlow, 0);
    EXPECT_NEAR(flow.leftFlow, flow.rightFlow, 0.01 * flow.inletFlow);
    EXPECT_NEAR(flow.inletFlow, flow.leftFlow + flow.rightFlow, 1e-6 * flow.inletFlow);
    ASSERT_EQ(flow.wettedFaces.size(), 3 * 24 * 12 * 2);
    for (std::size_t i = 0; i < wall.points.size(); i += 3)
    {
        ASSERT_EQ(flow.lumen.points[i+2], wall.points[i]);
        ASSERT_EQ(flow.wallPressure[i], flow.pressure[i+2]);
        ASSERT_TRUE(flow.wallShear[i].allFinite());
    }
    const auto uneven = bio::solveStokes(wall, 2, {2, 1}, 1);
    EXPECT_GT(uneven.rightFlow, uneven.leftFlow);
    EXPECT_NEAR(uneven.outletFlow, uneven.inletFlow, 1e-6 * uneven.inletFlow);
    const auto loaded = bio::solveWallPressure(wall, 1, 1000, 0.3, uneven.wallPressure, wall);
    EXPECT_GT(loaded.peaks()[0], 0);

    // A translated and sheared model no longer has a common Z plane at its ports.
    auto edited = wall;
    for (auto& x : edited.points)
    {
        x.z() += 0.03 * x.x();
        x.x() += 0.4;
    }
    const auto moved = bio::solveStokes(edited, 2, {1.1, 1}, 1);
    EXPECT_NEAR(moved.outletFlow, moved.inletFlow, 1e-6 * moved.inletFlow);
    EXPECT_GT(bio::solveWallPressure(edited, 1, 1000, 0.3, moved.wallPressure, wall).peaks()[0], 0);
    for (std::size_t i = 0; i < edited.points.size(); i += 3)
    {
        ASSERT_EQ(moved.lumen.points[i+2], edited.points[i]);
        ASSERT_LT(moved.velocity[i+2].norm(), 1e-10);
    }
}

TEST(Bifurcation, CouplingAndMagnetics)
{
    auto wall = bio::makeHollowBranch(1, 0.7, 0.2, 75);
    for (auto& x : wall.points)
        x *= 1e-3;
    const auto solved = bio::solveCoupledTube(wall, wall, 0.001, 1.2e6, 0.45, 12000,
                                              {11998.7, 11998.8}, 0.0035, 1050, {{3,0,0}, 0.7});
    const auto& f = solved.flow;
    EXPECT_GT(f.iterations, 1);
    EXPECT_LT(f.residual, 1e-5);
    EXPECT_GT(f.leftFlow, f.rightFlow);
    EXPECT_NEAR(f.inletFlow, f.outletFlow, 1e-5 * f.inletFlow);
    const auto em = bio::solveElectromagnetics(f.lumen, f.velocity, {3,0,0}, 0.7);
    EXPECT_GT(em.joulePower, 0);
    double work = 0;
    for (std::size_t i = 0; i < f.velocity.size(); ++i)
        work += f.velocity[i].dot(em.nodalForce[i]);
    EXPECT_NEAR(work, -em.joulePower, 1e-7 * em.joulePower);
}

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

TEST(Flow, PoiseuilleMeshRefinement)
{
    // Refine the polygonal boundary, radial rings and axial layers together.
    // The flux error includes both geometry and finite element errors.
    constexpr double exact = std::numbers::pi / 24;
    double previous = 1;
    for (int scale : {1, 2, 4})
    {
        const auto tube = bio::makeTaggedTube(1, 0.2, 8*scale, 12*scale, 2*scale);
        const auto flow = bio::solveStokes(tube, 2, 1, 0.5);
        const double error = std::abs(flow.inletFlow/exact - 1);
        const double imbalance = std::abs(flow.inletFlow - flow.outletFlow)/exact;
        std::cout << "Spatial " << 12*scale << " " << flow.lumen.cells.size() << " "
                  << flow.inletFlow << " " << error << " " << imbalance << std::endl;
        EXPECT_LT(imbalance, 1e-6);
        EXPECT_LT(error, previous);
        previous = error;
    }
    EXPECT_LT(previous, 0.015);
}

TEST(Flow, Womersley)
{
    const auto tube = bio::makeHollowTube(1, 0.2);
    // R=1, L=6, mu=1, period=1, rho=2/pi give alpha=2. Relative to
    // Poiseuille flux, H=8/(i alpha^2) [1-2 J1(z)/(z J0(z))], z^2=-i alpha^2.
    constexpr double pi = std::numbers::pi;
    constexpr double flux = pi/48;
    double lastError = 1;
    for (int steps : {8, 16, 32})
    {
        const bio::PulseSettings pulse{60, 1, 1.0/steps, 1, 1};
        const auto frames = bio::solvePulsatile(tube, 0, 0, 1, 2/pi, pulse);
        ASSERT_EQ(frames.size(), steps);
        double error = 0, imbalance = 0;
        for (const auto& f : frames)
        {
            imbalance = std::max(imbalance, std::abs(f.inletFlow-f.outletFlow)/flux);
            EXPECT_NEAR(f.inletFlow, f.outletFlow, 1e-6 * flux);
            // Compare only the late half-cycle to suppress the startup transient.
            if (f.time > 0.5)
            {
                const double angle = 2*pi*f.time;
                const double exact = 0.68979101845*std::sin(angle) - 0.45244606180*std::cos(angle);
                error += std::pow(f.inletFlow/flux - exact, 2);
            }
        }
        error = std::sqrt(2*error/steps);
        std::cout << "Temporal " << steps << " " << error << " " << imbalance << std::endl;
        EXPECT_LT(error, lastError);
        lastError = error;
    }
    EXPECT_LT(lastError, 0.08);
}

TEST(Flow, WaveformCycleAndSampling)
{
    const auto wall = bio::makeHollowTube(1, 0.2);
    bio::PulseSettings pulse{60, 0, 0.25, 2, 1};
    pulse.waveform = {{0, 1}, {0.5, 3}, {1, 1}};
    const auto full = bio::solvePulsatile(wall, 0, 1, 1, 1, pulse);
    ASSERT_EQ(full.size(), 8);
    EXPECT_EQ(full[0].boundaryPressure[0], 2);
    EXPECT_EQ(full[1].boundaryPressure[0], 3);
    EXPECT_NEAR(full[0].sections[0].area, std::numbers::pi, 0.1);
    EXPECT_GT(full[1].sections[0].pressure, full[1].sections[1].pressure);
    pulse.saveEvery = 7;
    const auto sparse = bio::solvePulsatile(wall, 0, 1, 1, 1, pulse);
    ASSERT_EQ(sparse.size(), 2);
    const auto& cycle = sparse.back().cycle;
    ASSERT_TRUE(cycle.relativeFlowError);
    EXPECT_DOUBLE_EQ(*cycle.relativePressureError, 0);
    EXPECT_EQ(cycle.tawss, full.back().cycle.tawss);
    const auto node = full.back().wettedFaces.front()[0];
    double mean = 0;
    for (int i = 4; i < 8; ++i)
        mean += full[i].shearMagnitude[node]/4;
    EXPECT_NEAR(cycle.tawss[node], mean, 1e-12);
    EXPECT_GE(cycle.osi[node], 0);
    EXPECT_LE(cycle.osi[node], 0.5);
    EXPECT_NEAR(cycle.rrt[node]*(1-2*cycle.osi[node])*mean, 1, 1e-10);
    pulse.waveform[1].first = 1;
    EXPECT_THROW(bio::solvePulsatile(wall, 0, 1, 1, 1, pulse), std::invalid_argument);
}

TEST(Flow, FlowDrivenWindkessel)
{
    const auto wall = bio::makeHollowBranch(1, 0.7, 0.2, 75);
    bio::PulseSettings pulse{60, 0, 0.25, 1, 1};
    pulse.prescribeFlow = true;
    pulse.waveform = {{0, 0.01}, {0.5, 0.03}, {1, 0.01}};
    pulse.rcr[0] = bio::Windkessel{1, 2, 0.125};
    pulse.rcr[1] = bio::Windkessel{20, 2, 0.125};
    const auto frames = bio::solvePulsatile(wall, 0, 1, 1, 1, pulse);
    ASSERT_EQ(frames.size(), 4);
    double left = 0, right = 0;
    const double target[] = {0.02, 0.03, 0.02, 0.01};
    for (int i = 0; i < 4; ++i)
    {
        const auto& f = frames[i];
        EXPECT_NEAR(f.inletFlow, target[i], 1e-8);
        EXPECT_NEAR(f.leftFlow + f.rightFlow, target[i], 1e-7);
        left = left/2 + f.leftFlow;
        right = right/2 + f.rightFlow;
        EXPECT_NEAR(f.boundaryPressure[1], 1+left+f.leftFlow, 1e-9);
        EXPECT_NEAR(f.boundaryPressure[2], 1+right+20*f.rightFlow, 1e-9);
        EXPECT_GT(f.leftFlow, f.rightFlow);
    }
    pulse.stepLimit = 2;
    pulse.saveEvery = 100;
    const auto prefix = bio::solvePulsatile(wall, 0, 1, 1, 1, pulse);
    ASSERT_EQ(prefix.size(),1);
    EXPECT_DOUBLE_EQ(prefix.back().time,frames[1].time);
    EXPECT_NEAR(prefix.back().boundaryPressure[1],frames[1].boundaryPressure[1],1e-9);
    EXPECT_TRUE(prefix.back().cycle.tawss.empty());
    pulse.rcr[0]->compliance = 0;
    EXPECT_THROW(bio::solvePulsatile(wall, 0, 1, 1, 1, pulse), std::invalid_argument);
}

TEST(Flow, MultiscaleOutlet)
{
    const auto wall = bio::makeHollowBranch(1, 0.7, 0.2, 75);
    bio::PulseSettings pulse{60, 0, 0.25, 1, 1};
    pulse.prescribeFlow = true;
    pulse.waveform = {{0, 0.01}, {0.5, 0.03}, {1, 0.01}};
    pulse.rcr[0] = bio::Windkessel{1, 2, 0.125};
    pulse.rcr[1] = bio::Windkessel{20, 2, 0.125};
    const auto baseline = bio::solvePulsatile(wall, 0, 1, 1, 1, pulse);
    const double area = std::acos(-1.0);
    pulse.arteries = {bio::Artery{4,1,4,4}};
    const auto frames = bio::solvePulsatile(wall, 0, 1, 1, 1, pulse);
    ASSERT_EQ(frames.size(), 4);
    EXPECT_LT(frames.front().leftFlow, baseline.front().leftFlow);
    bio::ArteryState old{std::vector<double>(5), std::vector<double>(4)};
    for (const auto& f : frames)
    {
        const auto& s = f.arteries.at(0);
        ASSERT_EQ(s.flow.size(), 5);
        ASSERT_EQ(s.pressure.size(), 4);
        EXPECT_NEAR(s.flow.front(), f.leftFlow, 1e-10);
        EXPECT_NEAR(f.leftFlow + f.rightFlow, f.inletFlow, 1e-7);
        for (int i = 0; i < 4; ++i)
        {
            const double p = i ? s.pressure[i-1] : f.boundaryPressure[1]-1;
            EXPECT_NEAR(p-s.pressure[i], (8*s.flow[i]+4*(s.flow[i]-old.flow[i]))/area, 1e-9);
            EXPECT_NEAR(s.flow[i]-s.flow[i+1], area/4*(s.pressure[i]-old.pressure[i]), 1e-9);
        }
        EXPECT_NEAR(s.pressure.back(), s.flow.back()+s.capacitor, 1e-9);
        EXPECT_NEAR(s.capacitor, 0.5*old.capacitor+s.flow.back(), 1e-9);
        old = s;
    }
    pulse.arteries[0]->cells = 0;
    EXPECT_THROW(bio::solvePulsatile(wall, 0, 1, 1, 1, pulse), std::invalid_argument);
}

TEST(Flow, PulseSampling)
{
    const auto tube = bio::makeHollowTube(1, 0.2);
    bio::PulseSettings pulse{60, 0.5, 0.26, 2, 3};
    const auto frames = bio::solvePulsatile(tube, 2, 1, 1, 1, pulse);
    ASSERT_EQ(frames.size(), 3);
    EXPECT_DOUBLE_EQ(frames.front().time, 0.75);
    EXPECT_DOUBLE_EQ(frames.back().time, 2);
    EXPECT_GT(frames.back().inletFlow, 0);
    bio::SolveProgress state;
    state.cancelled = true;
    EXPECT_THROW(bio::solvePulsatile(tube, 2, 1, 1, 1, pulse, &state), std::runtime_error);
    pulse.amplitude = 0;
    pulse.cycles = 1;
    pulse.saveEvery = 4;
    const auto still = bio::solvePulsatile(tube, 2, 2, 1, 1, pulse);
    ASSERT_EQ(still.size(), 1);
    EXPECT_DOUBLE_EQ(still.front().inletFlow, 0);
    EXPECT_DOUBLE_EQ(still.front().pressure.front(), 2);
    const auto node = still.front().wettedFaces.front()[0];
    EXPECT_TRUE(std::isnan(still.front().cycle.osi[node]));
    EXPECT_TRUE(std::isnan(still.front().cycle.rrt[node]));
    pulse.saveEvery = 0;
    EXPECT_THROW(bio::solvePulsatile(tube, 2, 1, 1, 1, pulse), std::invalid_argument);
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

TEST(PulseMaterial, ShearThinning)
{
    bio::CarreauYasuda blood;
    EXPECT_DOUBLE_EQ(blood.viscosity(0, 0.0035), blood.zeroViscosity);
    EXPECT_GT(blood.viscosity(1, 0.0035), blood.viscosity(100, 0.0035));
    EXPECT_NEAR(blood.viscosity(1e16, 0.0035), 0.0035, 1e-10);
    EXPECT_THROW(blood.viscosity(1, 1), std::invalid_argument);
    bio::PulseSettings pulse;
    pulse.blood = blood;
    pulse.maxStep = 0.2;
    auto tube = bio::makeHollowTube(1, 0.2);
    const auto frames = bio::solvePulsatile(tube, 0.01, 0, 0.0035, 1, pulse);
    ASSERT_EQ(frames.size(), 4);
    const auto& f = frames.back();
    ASSERT_EQ(f.apparentViscosity.size(), f.lumen.cells.size());
    ASSERT_EQ(f.shearRate.size(), f.lumen.cells.size());
    EXPECT_LT(*std::min_element(f.apparentViscosity.begin(), f.apparentViscosity.end()), blood.zeroViscosity);
    EXPECT_GE(*std::min_element(f.apparentViscosity.begin(), f.apparentViscosity.end()), 0.0035);
}

TEST(PulseMaterial, MovingWall)
{
    bio::PulseSettings pulse;
    pulse.wall = bio::DynamicWall{1, 10000, 0.3, 1};
    pulse.maxStep = 0.2;
    pulse.stepLimit = 2;
    auto tube = bio::makeHollowTube(1, 0.2);
    const auto frames = bio::solvePulsatile(tube, 2, 1, 1, 1, pulse);
    ASSERT_EQ(frames.size(), 2);
    const auto& f = frames.back();
    EXPECT_GT(f.wallIterations, 1);
    EXPECT_LE(f.wallResidual, pulse.wall->tolerance);
    double peak = 0;
    for (std::size_t i = 0; i < tube.points.size(); i += 3)
    {
        const auto j = (i/3/bio::tubeSectors+1)*(1+4*bio::tubeSectors)-bio::tubeSectors+i/3%bio::tubeSectors;
        EXPECT_NEAR((f.lumen.points[j]-tube.points[i]-f.wallDisplacement[i]).norm(), 0, 1e-12);
        EXPECT_NEAR((f.velocity[j]-f.wallVelocity[i]).norm(), 0, 1e-7);
        peak = std::max(peak, f.wallDisplacement[i].norm());
    }
    EXPECT_GT(peak, 0);
    pulse.wall->maxIterations = 1;
    EXPECT_THROW(bio::solvePulsatile(tube, 2, 1, 1, 1, pulse), std::runtime_error);
}

TEST(HyperelasticWall, SmallLoadAndPrestress)
{
    const auto tube = bio::makeHollowTube(1, 0.2);
    std::vector<double> pressure(tube.points.size(), 0.1);
    bio::HyperelasticWall unloaded(tube, tube, 1, 1000, 0.3);
    const auto linear = bio::solvePressure(tube, 1, 1000, 0.3, 0.1);
    const auto small = unloaded.solve(pressure);
    EXPECT_NEAR(small.peaks()[0], linear.peaks()[0], 0.002*linear.peaks()[0]);
    EXPECT_NEAR(small.peaks()[1], linear.peaks()[1], 0.002*linear.peaks()[1]);

    pressure.assign(pressure.size(), 20);
    const auto inflated = unloaded.solve(pressure);
    EXPECT_GT(inflated.peaks()[0], 0.05);
    bio::HyperelasticWall loaded(tube, tube, 1, 1000, 0.3, 20);
    const auto balanced = loaded.solve(pressure);
    EXPECT_LT(balanced.peaks()[0], 1e-8);
    EXPECT_GT(balanced.peaks()[1], 20);
    pressure.assign(pressure.size(), 0);
    const auto relaxed = loaded.solve(pressure);
    EXPECT_GT(relaxed.peaks()[0], 0.05);
    EXPECT_LT(relaxed.peaks()[1], 1e-6);
}

TEST(HyperelasticWall, CoupledTimeRefinement)
{
    const auto tube = bio::makeHollowTube(1, 0.2);
    bio::PulseSettings pulse;
    pulse.wall = bio::DynamicWall{1, 10000, 0.3, 100};
    pulse.wall->hyperelastic = true;
    pulse.wall->referencePressure = 1;
    pulse.wall->tolerance = 1e-8;
    pulse.wall->maxIterations = 35;
    pulse.amplitude = 0.1;
    std::array<double, 3> radial{};
    for (int i = 0; i < 3; ++i)
    {
        pulse.maxStep = 0.05 / (1 << i);
        pulse.stepLimit = 1 << i;
        const auto frames = bio::solvePulsatile(tube, 1, 1, 1, 1, pulse);
        const auto& frame = frames.back();
        EXPECT_NEAR(frame.time, 0.05, 1e-12);
        EXPECT_LE(frame.wallResidual, pulse.wall->tolerance);
        const auto wallNode = 8 * 3 * bio::tubeSectors;
        const auto fluidNode = 9 * (1 + 4 * bio::tubeSectors) - bio::tubeSectors;
        EXPECT_NEAR((frame.lumen.points[fluidNode] - tube.points[wallNode] - frame.wallDisplacement[wallNode]).norm(), 0, 1e-12);
        EXPECT_NEAR((frame.velocity[fluidNode] - frame.wallVelocity[wallNode]).norm(), 0, 1e-7);
        radial[i] = frame.wallDisplacement[wallNode].x();
    }
    EXPECT_LT(std::abs(radial[2]-radial[1]), std::abs(radial[1]-radial[0]))
        << radial[0] << ", " << radial[1] << ", " << radial[2];
}

TEST(Flow, CenterlineStenosisReducesSteadyFlow)
{
    const bio::Positions path{{0, 0, 0}, {0.4e-3, 0, 3e-3}, {0.8e-3, 0.4e-3, 6e-3}};
    std::vector<bio::VesselLesion> lesions{{0.3, 0.24, 0.35}, {0.68, 0.22, 0, 0}, {0.82, 0.22, -0.2, 2}};
    const auto wide = bio::makeCenterlineVessel(path, 1e-3, 0.2e-3, lesions);
    const auto first = bio::solveStokes(wide.mesh, 133.322387415, 0, 0.0035);
    lesions[1].radiusChange = -0.35;
    const auto narrow = bio::makeCenterlineVessel(path, 1e-3, 0.2e-3, lesions);
    const auto second = bio::solveStokes(narrow.mesh, 133.322387415, 0, 0.0035);
    EXPECT_GT(first.inletFlow, second.inletFlow);
    EXPECT_GT(second.inletFlow, 0);
    EXPECT_NEAR(second.outletFlow, second.inletFlow, 1e-5*second.inletFlow);
}
