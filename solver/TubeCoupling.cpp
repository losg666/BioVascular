#include "TubeCoupling.h"
#include "MeshValidation.h"
#include "TubeSample.h"
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace bio
{
CoupledResult solveCoupledTube(const MeshData& source, const MeshData& reference, double radius,
                               double young, double poisson, double inlet, OutletPressures outlet,
                               double viscosity, double density, const MagneticField& magnetic,
                               SolveProgress* progress)
{
    if (!(radius > 0 && density > 0))
        throw std::invalid_argument("Invalid flow parameters");

    // Small-strain wall loads are integrated on the unloaded geometry. Only
    // the fluid domain follows the relaxed displacement, never the display scale.
    const auto width = source.vessel.empty() ? wallStride(source) : 1;
    MeshData moved = source;
    CoupledResult result;
    double rigid = 0;
    for (int step = 1; step <= 20; ++step)
    {
        if (progress)
        {
            if (progress->cancelled)
                throw std::runtime_error("Solve cancelled");
            progress->wallStep = step;
        }
        auto& flow = result.flow;
        flow = solveNavierStokes(moved, inlet, outlet, viscosity, density, magnetic, progress);
        if (step == 1)
            rigid = flow.inletFlow;
        flow.rigidFlow = rigid;
        flow.iterations = step;
        result.wall = solveWallPressure(source, radius, young, poisson, flow.wallPressure,
                                        reference, flow.wallShear);
        for (std::size_t i = 0; i < moved.points.size(); ++i)
        {
            const Eigen::Vector3d delta = source.points[i] + result.wall.displacement[i] - moved.points[i];
            if (!delta.allFinite())
                throw std::runtime_error("Wall iteration did not converge");
            if (i%width == 0)
                flow.residual = std::max(flow.residual, delta.norm()/radius);
            moved.points[i] += 0.9 * delta;
        }
        if (const auto error = checkDeformation(source, moved.points, 0); !error.empty())
            throw std::runtime_error(error);
        if (progress)
        {
            progress->wallResidual = flow.residual;
            if (progress->cancelled)
                throw std::runtime_error("Solve cancelled");
        }
        if (flow.residual < 1e-5)
            return result;
    }
    throw std::runtime_error("Wall iteration did not converge");
}
}
