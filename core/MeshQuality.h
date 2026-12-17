#pragma once
#include "TetrahedronGeometry.h"

namespace bio
{
struct CellQuality
{
    double determinant;
    double scaledJacobian;
    double edgeRatio;
    bool degenerate;
};

CellQuality evaluateQuality(const Tetrahedron& points);
}
