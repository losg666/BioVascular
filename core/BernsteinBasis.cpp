#include "BernsteinBasis.h"
#include <stdexcept>

namespace bio
{
std::vector<double> bernsteinBasis(int degree, double u)
{
    if (degree < 0 || !(u >= 0 && u <= 1))
        throw std::invalid_argument("Expected degree >= 0 and u in [0, 1]");

    // Update from right to left to reuse the previous degree without factorials.
    std::vector<double> weights(static_cast<std::size_t>(degree) + 1);
    weights[0] = 1;
    for (int n = 1; n <= degree; ++n)
    {
        for (int i = n; i > 0; --i)
            weights[i] = (1 - u) * weights[i] + u * weights[i - 1];
        weights[0] *= 1 - u;
    }
    return weights;
}
}
