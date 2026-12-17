#include "MeshValidation.h"
#include "MeshQuality.h"
#include "BernsteinBasis.h"
#include <gtest/gtest.h>
#include <numeric>

namespace
{
const bio::MeshData sample{
    {{0,0,0}, {1,0,0}, {0,1,0}, {0,0,1}},
    {{0,1,2,3}}, {7, 20, 31, 42}, {123}
};

TEST(MeshValidation, ExternalIdsAreNotIndices)
{
    EXPECT_TRUE(bio::validateMesh(sample).empty());
    EXPECT_DOUBLE_EQ(bio::signedVolume(sample.tetrahedron(0)), 1.0 / 6);
}

TEST(MeshValidation, InvalidIndexReportsCell)
{
    auto mesh = sample;
    mesh.cells[0][3] = 100;
    EXPECT_EQ(bio::validateMesh(mesh), "Invalid node index in cell 123");
}

TEST(MeshValidation, InvalidTopology)
{
    auto mesh = sample;
    mesh.cells[0][3] = 0;
    EXPECT_FALSE(bio::validateMesh(mesh).empty());
    mesh = sample;
    mesh.cells.push_back({3,2,1,0});
    mesh.cellIds.push_back(456);
    EXPECT_EQ(bio::validateMesh(mesh), "Duplicate connectivity in cell 456");
    mesh = sample;
    mesh.points[0].x() = std::numeric_limits<double>::quiet_NaN();
    EXPECT_FALSE(bio::validateMesh(mesh).empty());
}

TEST(MeshValidation, InvalidIds)
{
    auto mesh = sample;
    mesh.nodeIds[2] = mesh.nodeIds[0];
    EXPECT_FALSE(bio::validateMesh(mesh).empty());
    mesh = sample;
    mesh.cellIds.clear();
    EXPECT_FALSE(bio::validateMesh(mesh).empty());
}

TEST(MeshQuality, RegularAndReversed)
{
    bio::Tetrahedron points = {{{1,1,1},{1,-1,-1},{-1,1,-1},{-1,-1,1}}};
    auto q = bio::evaluateQuality(points);
    EXPECT_NEAR(std::abs(q.scaledJacobian), 1, 1e-12);
    EXPECT_DOUBLE_EQ(q.edgeRatio, 1);
    std::swap(points[0], points[1]);
    EXPECT_NEAR(bio::evaluateQuality(points).scaledJacobian, -q.scaledJacobian, 1e-12);
}

TEST(MeshQuality, RelativeDegeneracy)
{
    auto points = sample.tetrahedron(0);
    for (auto& p : points)
        p *= 1e-8;
    EXPECT_FALSE(bio::evaluateQuality(points).degenerate);
    points[3].z() = 1e-22;
    EXPECT_TRUE(bio::evaluateQuality(points).degenerate);
    points[3] = points[0];
    EXPECT_EQ(bio::evaluateQuality(points).scaledJacobian, 0);
}

TEST(BernsteinBasis, PartitionOfUnity)
{
    const auto w = bio::bernsteinBasis(3, 0.35);
    EXPECT_NEAR(std::accumulate(w.begin(), w.end(), 0.0), 1, 1e-12);
    EXPECT_NEAR(w[1], 3 * 0.35 * 0.65 * 0.65, 1e-12);
}

TEST(BernsteinBasis, Endpoints)
{
    EXPECT_EQ(bio::bernsteinBasis(3, 0), (std::vector<double>{1,0,0,0}));
    EXPECT_EQ(bio::bernsteinBasis(3, 1), (std::vector<double>{0,0,0,1}));
    EXPECT_EQ(bio::bernsteinBasis(0, 0.5), (std::vector<double>{1}));
    EXPECT_THROW(bio::bernsteinBasis(-1, 0), std::invalid_argument);
    EXPECT_THROW(bio::bernsteinBasis(2, 1.5), std::invalid_argument);
}
}
