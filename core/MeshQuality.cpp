#include "MeshQuality.h"
#include <algorithm>
#include <limits>
#include <numbers>

namespace bio
{
CellQuality evaluateQuality(const Tetrahedron& points)
{
    double shortest = std::numeric_limits<double>::infinity();
    double longest = 0;
    double products[4] = {1, 1, 1, 1};
    for (int i = 0; i < 4; ++i)
    {
        for (int j = i + 1; j < 4; ++j)
        {
            const double length = (points[i] - points[j]).norm();
            shortest = std::min(shortest, length);
            longest = std::max(longest, length);
            products[i] *= length;
            products[j] *= length;
        }
    }

    // The largest incident edge product gives the smallest absolute corner quality.
    const double det = jacobianDeterminant(points);
    const double scale = longest * longest * longest;
    const bool degenerate = !std::isfinite(det) || !std::isfinite(scale)
                         || std::abs(det) <= 1e-12 * scale;
    const double scaled = degenerate ? 0.0 :
        std::numbers::sqrt2 * (det / *std::max_element(products, products + 4));
    const double ratio = shortest > 0 ? longest / shortest : std::numeric_limits<double>::infinity();
    return {det, scaled, ratio, degenerate};
}
}
