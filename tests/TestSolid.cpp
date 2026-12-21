#include "TubeElasticity.h"
#include <mfem.hpp>
#include "TubeSample.h"
#include "TubeMorph.h"
#include <gtest/gtest.h>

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
