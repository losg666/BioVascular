#include "TubeMorph.h"
#include "SectionArea.h"
#include "BranchSample.h"
#include "MeshRegions.h"
#include "FfdCage.h"
#include "TubeSample.h"
#include "MeshValidation.h"
#include "MeshQuality.h"
#include "CenterlineVessel.h"
#include "VesselMesh.h"
#include <gtest/gtest.h>
#include <numbers>
#include <map>
#include <algorithm>

TEST(WallLayers, RejectFoldedColumn)
{
    auto tube = bio::makeHollowTube(1, 0.2, 16, 24, {4, 1.2, true});
    ASSERT_TRUE(bio::validWallLayers(tube, tube.points.size(), 5));
    std::swap(tube.points[1], tube.points[2]);
    EXPECT_FALSE(bio::validWallLayers(tube, tube.points.size(), 5));
}

TEST(Branch, HollowJunction)
{
    for (double angle : {30., 75., 150.})
    {
        const auto mesh = bio::makeHollowBranch(1, 0.7, 0.2, angle);
        ASSERT_TRUE(bio::validateMesh(mesh).empty());
        std::map<std::array<std::size_t, 3>, int> faces;
        for (std::size_t i = 0; i < mesh.cells.size(); ++i)
        {
            ASSERT_GT(bio::jacobianDeterminant(mesh.tetrahedron(i)), 0) << angle << " cell " << i;
            const auto& cell = mesh.cells[i];
            for (int j = 0; j < 4; ++j)
            {
                std::array face{cell[j], cell[(j+1)%4], cell[(j+2)%4]};
                std::sort(face.begin(), face.end());
                ASSERT_LE(++faces[face], 2);
            }
        }
        // Only the lumen, exterior and three annular ends may be exposed.
        int exposed = 0;
        for (const auto& face : faces)
            exposed += face.second == 1;
        EXPECT_EQ(exposed, 3 * 24 * 2 * (2 * 12 + 2));

        const auto lumen = bio::makeBranchLumen(mesh);
        ASSERT_TRUE(bio::validateMesh(lumen).empty());
        // Each exposed inner wall triangle must have exactly one fluid neighbour.
        for (const auto& cell : lumen.cells)
            for (int j = 0; j < 4; ++j)
            {
                std::array face{cell[j], cell[(j+1)%4], cell[(j+2)%4]};
                if (face[0] >= mesh.points.size() || face[1] >= mesh.points.size() || face[2] >= mesh.points.size()
                    || face[0]%3 != 2 || face[1]%3 != 2 || face[2]%3 != 2)
                    continue;
                for (auto& node : face)
                    node -= 2;
                std::sort(face.begin(), face.end());
                ASSERT_EQ(faces[face], 1);
                ++faces[face];
                --exposed;
            }
        EXPECT_EQ(exposed, 3 * 24 * 2 * (12 + 2));
    }
    EXPECT_THROW(bio::makeHollowBranch(1, 0, 0.2, 60), std::invalid_argument);
}

TEST(CenterlineVessel, StraightVolumeAndTaggedInterface)
{
    const auto tube = bio::makeCenterlineVessel({{0, 0, 0}, {3, 4, 0}}, 1, 0.2, {});
    EXPECT_NEAR(tube.length, 5, 1e-12);
    const double area = bio::tubeSectors*std::sin(2*std::numbers::pi/bio::tubeSectors)/2;
    EXPECT_NEAR(tube.lumenVolume, area*5, 1e-10);
    EXPECT_NEAR(bio::inletRadius(tube.mesh), std::sqrt(area/std::numbers::pi), 1e-12);
    EXPECT_EQ(bio::outletTags(tube.mesh), std::vector<int>{10});
    EXPECT_TRUE(bio::hasSolid(tube.mesh));
    EXPECT_EQ(bio::validateVessel(tube.mesh), "");
    EXPECT_GT(tube.minimumJacobian, 0);
}

TEST(CenterlineVessel, MultipleLesionsAndReproducibility)
{
    const bio::Positions path{{0, 0, 0}, {0.4, 0, 3}, {0.8, 0.4, 6}};
    const std::vector<bio::VesselLesion> lesions{{0.3, 0.24, 0.35}, {0.68, 0.22, -0.35, 0}, {0.82, 0.22, -0.2, 2}};
    const auto tube = bio::makeCenterlineVessel(path, 1, 0.2, lesions);
    const auto repeat = bio::makeCenterlineVessel(path, 1, 0.2, lesions);
    EXPECT_EQ(tube.mesh.points, repeat.mesh.points);
    EXPECT_EQ(tube.mesh.vessel, repeat.mesh.vessel);
    const double area = tube.sections.front().area;
    double dilation = 0, stenosis = 0;
    for (std::size_t k = 0; k < tube.sections.size(); ++k)
    {
        const auto& section = tube.sections[k];
        for (std::size_t j = 0; j < bio::tubeSectors; ++j)
            EXPECT_NEAR((tube.mesh.points[3*(k*bio::tubeSectors+j)]-section.center).dot(section.tangent), 0, 1e-12);
        if (std::abs(section.fraction-0.3) < 1e-12)
            dilation = section.area;
        if (std::abs(section.fraction-0.68) < 1e-12)
            stenosis = section.area;
    }
    EXPECT_NEAR(dilation/area, 1.35*1.35, 1e-12);
    EXPECT_GT(stenosis/area, 0.65*0.65);
    EXPECT_LT(stenosis/area, 1);
    EXPECT_THROW(bio::makeCenterlineVessel(path, 1, 0.2, {{0.5, 0.5, -0.6}, {0.5, 0.5, -0.6}}), std::invalid_argument);
    EXPECT_THROW(bio::makeCenterlineVessel({{0,0,0}, {0,0,0}}, 1, 0.2, {}), std::invalid_argument);
}

TEST(Tube, ConformingPrisms)
{
    const auto mesh = bio::makeTubeSample();
    EXPECT_TRUE(bio::validateMesh(mesh).empty());
    ASSERT_EQ(mesh.points.size(), 289);
    ASSERT_EQ(mesh.cells.size(), 768);
    double volume = 0;
    for (std::size_t i = 0; i < mesh.cells.size(); ++i)
    {
        const auto q = bio::evaluateQuality(mesh.tetrahedron(i));
        EXPECT_GT(q.scaledJacobian, 0);
        volume += q.determinant / 6;
    }
    EXPECT_NEAR(volume, 6 * 8 * std::sin(std::numbers::pi / 8), 1e-11);
}

TEST(FfdCage, RecomputeFromReferenceAndPinEnds)
{
    const auto mesh = bio::makeTubeSample();
    bio::FfdCage cage;
    ASSERT_TRUE(cage.bind(mesh.points, 0, 6));
    auto controls = cage.plane(1);
    EXPECT_EQ(cage.deform(controls), mesh.points);
    controls[0].x() += 0.8;
    const auto points = cage.deform(controls);
    EXPECT_EQ(points, cage.deform(controls));
    EXPECT_EQ(points.front(), mesh.points.front());
    EXPECT_EQ(points.back(), mesh.points.back());
    EXPECT_NEAR(points[8 * 17].x(), 0.1, 1e-12);
    EXPECT_EQ(cage.deform(cage.plane(1)), mesh.points);
    EXPECT_TRUE(bio::checkDeformation(mesh, points, 0).empty());
    controls[0].x() += 20;
    EXPECT_FALSE(bio::checkDeformation(mesh, cage.deform(controls), 0).empty());
}

TEST(Tube, LocalReductionKeepsOutsideFixed)
{
    const auto mesh = bio::makeTubeSample();
    bio::MeshData result;
    ASSERT_EQ(bio::narrowTube(mesh, {1.5, 4.5, 0.25, 0}, result), "");
    EXPECT_EQ(mesh.cells, result.cells);
    EXPECT_EQ(mesh.nodeIds, result.nodeIds);
    EXPECT_EQ(mesh.cellIds, result.cellIds);
    for (std::size_t i = 0; i < mesh.points.size(); ++i)
    {
        const auto& p = mesh.points[i];
        if (p.z() <= 1.5 || p.z() >= 4.5)
            EXPECT_EQ(result.points[i], p);
        if (p.z() == 3)
            EXPECT_NEAR(result.points[i].x(), 0.75 * p.x(), 1e-12);
    }
}

TEST(Tube, MidSectionAreaAndFailedEdit)
{
    const auto mesh = bio::makeTubeSample();
    bio::MeshData result;
    ASSERT_EQ(bio::narrowTube(mesh, {0,6,0.25,0}, result), "");

    const double area = bio::sectionArea(mesh, result.points, 3);
    const double originalArea = 8 * std::sin(std::numbers::pi / 8);
    for (double z : {0., 1.23, 3., 6.})
        EXPECT_NEAR(bio::sectionArea(mesh, mesh.points, z), originalArea, 1e-12);
    EXPECT_EQ(bio::sectionArea(mesh, mesh.points, 7), 0);
    EXPECT_NEAR(area / originalArea, 0.5625, 1e-12);
    const auto saved = result;
    EXPECT_FALSE(bio::narrowTube(saved, {0,6,1,0}, result).empty());
    EXPECT_EQ(saved.points, result.points);
    EXPECT_EQ(saved.cells, result.cells);
}

TEST(Branch, IsolateOneOutlet)
{
    const auto mesh = bio::makeBranchSample();
    ASSERT_TRUE(bio::validateMesh(mesh).empty());
    ASSERT_EQ(mesh.cells.size(), 10368);
    for (std::size_t i = 0; i < mesh.cells.size(); ++i)
        ASSERT_GT(bio::evaluateQuality(mesh.tetrahedron(i)).scaledJacobian, 0) << i;
    ASSERT_EQ(bio::connectedRegions(mesh, -3, 3).size(), 1);
    const auto regions = bio::connectedRegions(mesh, 0, 3);
    ASSERT_EQ(regions.size(), 2);
    ASSERT_EQ(regions[0].size(), 539);
    ASSERT_EQ(regions[1].size(), 539);
    bio::MeshData result;
    ASSERT_EQ(bio::narrowTube(mesh, {0,3,0.25,0,regions[0]}, result), "");
    const double left = bio::sectionArea(mesh, mesh.points, 1.5, regions[0]);
    ASSERT_GT(left, 0);
    EXPECT_NEAR(bio::sectionArea(mesh, result.points, 1.5, regions[0]), left * 0.5625, 1e-12);
    EXPECT_NEAR(bio::sectionArea(mesh, result.points, 1.5, regions[1]), left, 1e-12);
    EXPECT_NE(result.points, mesh.points);
    for (std::size_t i = 0; i < mesh.points.size(); ++i)
    {
        if (mesh.points[i].z() <= 0 || mesh.points[i].z() == 3 || mesh.points[i].x() > 0)
            ASSERT_EQ(mesh.points[i], result.points[i]);
    }
}

TEST(Tube, RejectInvalidChangesAtomically)
{
    const auto mesh = bio::makeTubeSample();
    auto result = mesh;
    EXPECT_FALSE(bio::narrowTube(mesh, {0,6,1,0}, result).empty());
    EXPECT_FALSE(bio::narrowTube(mesh, {0,6,0.2,0.99}, result).empty());
    EXPECT_FALSE(bio::narrowTube(mesh, {7,8,0.2,0}, result).empty());
    EXPECT_EQ(result.points, mesh.points);
}

TEST(Tube, RejectSignChangeButKeepOriginalNegativeOrientation)
{
    bio::MeshData mesh{{{1,0,0},{1,1,0},{1,0,2},{2,0,1},{-2,0,1}},
                       {{0,1,2,3}}, {1,2,3,4,5}, {77}};
    bio::MeshData result;
    EXPECT_EQ(bio::narrowTube(mesh, {0,2,0.75,0}, result), "Orientation change at cell 77");
    std::swap(mesh.cells[0][0], mesh.cells[0][1]);
    EXPECT_TRUE(bio::narrowTube(mesh, {0,2,0.1,0}, result).empty());
    EXPECT_LT(bio::signedVolume(result.tetrahedron(0)), 0);
}
