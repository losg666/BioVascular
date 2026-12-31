#include "CenterlineVessel.h"
#include "MeshQuality.h"
#include "TubeSample.h"
#include "VesselMesh.h"
#include <Eigen/Geometry>
#include <algorithm>
#include <cmath>
#include <map>
#include <numbers>
#include <stdexcept>

namespace bio
{
namespace
{
using Vector = Eigen::Vector3d;

struct CurvePoint
{
    Vector position, tangent;
};

CurvePoint evaluate(const Positions& points, const Positions& slopes, const std::vector<double>& knots, double parameter)
{
    const auto next = std::upper_bound(knots.begin()+1, knots.end()-1, parameter);
    const auto i = std::size_t(next-knots.begin()-1);
    const double step = knots[i+1]-knots[i];
    const double t = (parameter-knots[i])/step, t2 = t*t, t3 = t2*t;
    const Vector p = points[i], q = points[i+1], a = step*slopes[i], b = step*slopes[i+1];
    return {(2*t3-3*t2+1)*p + (t3-2*t2+t)*a + (-2*t3+3*t2)*q + (t3-t2)*b,
            (6*t2-6*t)*(p-q) + (3*t2-4*t+1)*a + (3*t2-2*t)*b};
}

}

MeshData makeTaggedTube(double radius, double thickness, std::size_t layers,
                        std::size_t sectors, std::size_t rings, WallLayers radial)
{
    auto wall = makeHollowTube(radius, thickness, layers, sectors, radial);
    const auto lumen = makeTubeLumen(wall, layers, sectors, rings);
    const std::size_t stride = 1 + sectors*rings;
    const auto wallCells = wall.cells.size();
    std::vector<std::size_t> map(lumen.points.size());
    for (std::size_t k = 0; k <= layers; ++k)
        for (std::size_t n = 0; n < stride; ++n)
        {
            const auto i = k*stride+n;
            if (n >= stride-sectors)
                map[i] = (radial.count+1)*(k*sectors+n-(stride-sectors));
            else
            {
                map[i] = wall.points.size();
                wall.points.push_back(lumen.points[i]);
                wall.nodeIds.push_back(wall.points.size());
            }
        }
    for (auto cell : lumen.cells)
    {
        for (auto& node : cell)
            node = map[node];
        wall.cells.push_back(cell);
        wall.cellIds.push_back(wall.cells.size());
    }

    // Identify coincident faces before bending, using shared vertices on the interface.
    wall.vessel.resize(wall.cells.size());
    std::map<Face, std::pair<std::size_t,int>> exterior;
    for (std::size_t i = 0; i < wall.cells.size(); ++i)
    {
        auto& cell = wall.vessel[i];
        cell.region = i < wallCells ? 2 : 1;
        for (int side = 0; side < 4; ++side)
        {
            auto [it, first] = exterior.emplace(oppositeFace(wall.cells[i], side), std::pair{i, side});
            if (first)
                continue;
            auto [other, otherSide] = it->second;
            if (wall.vessel[other].region != cell.region)
                cell.faces[side] = wall.vessel[other].faces[otherSide] = 4;
            exterior.erase(it);
        }
    }
    for (const auto& [face, owner] : exterior)
    {
        const auto [i, side] = owner;
        const double z = wall.points[face[0]].z();
        const bool cap = z == wall.points[face[1]].z() && z == wall.points[face[2]].z() && (z == 0 || z == 6);
        auto& cell = wall.vessel[i];
        cell.faces[side] = !cap ? 3 : cell.region == 2 ? 2 : z == 0 ? 1 : 10;
    }
    return wall;
}

CenterlineVessel makeCenterlineVessel(const Positions& control, double radius, double thickness,
                                    const std::vector<VesselLesion>& lesions, WallLayers grading)
{
    if (control.size() < 2 || control.size() > 128 || lesions.size() > 32 ||
        !(radius > 0 && thickness > 0 && std::isfinite(radius+thickness)))
        throw std::invalid_argument("Expected 2 to 128 centerline points and positive radius and thickness");
    std::vector<double> knots(control.size());
    for (std::size_t i = 1; i < control.size(); ++i)
    {
        const double distance = (control[i]-control[i-1]).norm();
        if (!(distance > 0 && std::isfinite(distance)))
            throw std::invalid_argument("Consecutive centerline points must be distinct and finite");
        knots[i] = knots[i-1]+distance;
    }
    Positions slopes(control.size());
    for (std::size_t i = 0; i < control.size(); ++i)
    {
        const auto left = i == 0 ? i : i-1;
        const auto right = std::min(i+1, control.size()-1);
        slopes[i] = (control[right]-control[left])/(knots[right]-knots[left]);
    }

    // Tabulate arc length along the interpolating spline. Lesion positions and
    // widths use physical distance along the curve, independent of control spacing.
    std::vector<double> parameters{0}, arc{0};
    Vector previous = control.front();
    constexpr int arcSamples = 48;
    for (std::size_t i = 1; i < knots.size(); ++i)
        for (int j = 1; j <= arcSamples; ++j)
        {
            const double parameter = std::lerp(knots[i-1], knots[i], double(j)/arcSamples);
            const Vector point = evaluate(control, slopes, knots, parameter).position;
            const double distance = (point-previous).norm();
            if (!(distance > 0 && std::isfinite(distance + arc.back())))
                throw std::invalid_argument("Centerline contains an unresolved turn");
            parameters.push_back(parameter);
            arc.push_back(arc.back()+distance);
            previous = point;
        }

    std::vector<double> fractions{0,1};
    for (const auto& lesion : lesions)
    {
        const double start = lesion.center-lesion.width/2, end = lesion.center+lesion.width/2;
        if (!(lesion.width > 0 && start >= 0 && end <= 1 && lesion.radiusChange > -1 &&
              std::isfinite(lesion.radiusChange)) || (lesion.azimuth && !std::isfinite(*lesion.azimuth)))
            throw std::invalid_argument("Invalid lesion interval, radius change or angle");
        for (int j = 0; j <= 4; ++j)
            fractions.push_back(std::lerp(start, end, j/4.0));
    }
    const std::size_t regular = std::clamp<std::size_t>(4*(control.size()-1), 24, 128);
    for (std::size_t i = 1; i < regular; ++i)
    {
        const double fraction = double(i)/regular;
        bool near = false;
        for (double special : fractions)
            near |= std::abs(special-fraction) < 0.2/regular;
        if (!near)
            fractions.push_back(fraction);
    }
    std::sort(fractions.begin(), fractions.end());
    auto duplicate = std::unique(fractions.begin(), fractions.end(),
        [](double a, double b) { return std::abs(a-b) < 1e-12; });
    fractions.erase(duplicate, fractions.end());
    const auto layers = fractions.size()-1;
    const auto distances = grading.offsets(thickness);
    CenterlineVessel result{makeTaggedTube(radius, thickness, layers, tubeSectors, tubeLumenRings, grading), {}, arc.back(), 0, 1};
    result.sections.reserve(fractions.size());
    Vector normal, lastTangent;
    constexpr std::size_t fluidStride = 1 + tubeSectors*tubeLumenRings;
    constexpr std::size_t interior = fluidStride-tubeSectors;
    const std::size_t wallPoints = fractions.size()*tubeSectors*distances.size();
    for (std::size_t k = 0; k <= layers; ++k)
    {
        const auto fraction = fractions[k];
        const double length = fraction*result.length;
        const auto next = std::lower_bound(arc.begin()+1, arc.end(), length);
        const auto i = std::size_t(next-arc.begin());
        const double t = (length-arc[i-1])/(arc[i]-arc[i-1]);
        const auto curve = evaluate(control, slopes, knots, std::lerp(parameters[i-1], parameters[i], t));
        if (!(curve.tangent.norm() > 1e-12 * result.length / knots.back()))
            throw std::invalid_argument("Undefined centerline tangent");
        const Vector tangent = curve.tangent.normalized();
        if (k == 0)
        {
            const Vector axis = std::abs(tangent.x()) < 0.9 ? Vector::UnitX() : Vector::UnitY();
            normal = (axis-tangent*tangent.dot(axis)).normalized();
        }
        else
        {
            if (lastTangent.dot(tangent) <= 0)
                throw std::invalid_argument("Centerline turns more than 90 degrees between sections");
            normal = Eigen::Quaterniond::FromTwoVectors(lastTangent, tangent)*normal;
        }
        lastTangent = tangent;
        const Vector binormal = tangent.cross(normal);
        std::array<Vector, tubeSectors> offsets;
        for (std::size_t sector = 0; sector < tubeSectors; ++sector)
        {
            const double angle = 2*std::numbers::pi*sector/tubeSectors;
            const Vector radial = std::cos(angle)*normal + std::sin(angle)*binormal;
            double scale = 1;
            for (const auto& lesion : lesions)
            {
                const double u = 2*(fraction-lesion.center)/lesion.width;
                if (std::abs(u) >= 1)
                    continue;
                const double axial = 0.5*(1+std::cos(std::numbers::pi*u));
                const double angular = lesion.azimuth ? 0.5*(1+std::cos(angle-*lesion.azimuth)) : 1;
                scale += lesion.radiusChange*axial*angular;
            }
            if (!(scale > 0 && std::isfinite(scale*radius+thickness)))
                throw std::invalid_argument("Overlapping lesions close the lumen");
            offsets[sector] = radius*scale*radial;
            for (std::size_t ring = 0; ring < distances.size(); ++ring)
                result.mesh.points[distances.size()*(k*tubeSectors+sector)+ring] = curve.position+offsets[sector]+distances[ring]*radial;
        }
        const auto start = wallPoints + k*interior;
        result.mesh.points[start] = curve.position;
        for (std::size_t r = 1; r < tubeLumenRings; ++r)
            for (std::size_t sector = 0; sector < tubeSectors; ++sector)
                result.mesh.points[start+1+(r-1)*tubeSectors+sector] = curve.position+double(r)/tubeLumenRings*offsets[sector];
        double area = 0;
        for (std::size_t sector = 0; sector < tubeSectors; ++sector)
            area += offsets[sector].cross(offsets[(sector+1)%tubeSectors]).dot(tangent) / 2;
        result.sections.push_back({fraction, area, curve.position, tangent});
    }
    if (!validWallLayers(result.mesh, wallPoints, distances.size()))
        throw std::invalid_argument("Centerline or lesion parameters invert or degenerate a tetrahedron");
    for (std::size_t i = 0; i < result.mesh.cells.size(); ++i)
    {
        const auto quality = evaluateQuality(result.mesh.tetrahedron(i));
        if (quality.degenerate || !(quality.scaledJacobian > 0))
            throw std::invalid_argument("Centerline or lesion parameters invert or degenerate a tetrahedron");
        result.minimumJacobian = std::min(result.minimumJacobian, quality.scaledJacobian);
        if (result.mesh.vessel[i].region == 1)
            result.lumenVolume += quality.determinant/6;
    }
    if (const auto error = validateVessel(result.mesh); !error.empty())
        throw std::invalid_argument(error);
    return result;
}
}
