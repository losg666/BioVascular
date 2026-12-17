#include "TetrahedronGeometry.h"
#include <gtest/gtest.h>

namespace
{
const bio::Tetrahedron unitTet = {{
    {0, 0, 0}, {1, 0, 0}, {0, 1, 0}, {0, 0, 1}
}};

TEST(TetrahedronGeometry, StandardOrientation)
{
    EXPECT_DOUBLE_EQ(bio::jacobianDeterminant(unitTet), 1.0);
    EXPECT_DOUBLE_EQ(bio::signedVolume(unitTet), 1.0 / 6.0);
}

TEST(TetrahedronGeometry, ReversedOrientation)
{
    auto points = unitTet;
    std::swap(points[1], points[2]);
    EXPECT_DOUBLE_EQ(bio::signedVolume(points), -1.0 / 6.0);
}

TEST(TetrahedronGeometry, CubicScaling)
{
    auto points = unitTet;
    for (auto& point : points)
        point *= 2.0;
    EXPECT_DOUBLE_EQ(bio::signedVolume(points), 4.0 / 3.0);
}

TEST(TetrahedronGeometry, CoplanarPoints)
{
    auto points = unitTet;
    points[3] = {1, 1, 0};
    EXPECT_DOUBLE_EQ(bio::signedVolume(points), 0.0);
}
}
