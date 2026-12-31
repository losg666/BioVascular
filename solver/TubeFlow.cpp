#include "TubeFlow.h"
#include "TubeHyperelastic.h"
#include "MeshValidation.h"
#include "VesselMesh.h"
#include "TubeElectromagnetics.h"
#include "TubeElasticity.h"
#include "TubeSample.h"
#include "BranchSample.h"
#include <mfem.hpp>
#include "PressureCycle.h"
#include <Eigen/Geometry>
#include <Eigen/LU>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <numbers>
#include <stdexcept>

namespace bio
{
namespace
{
constexpr std::size_t stride = 1 + tubeLumenRings * tubeSectors;

// Static condensation of the MINI velocity bubble b = L0 L1 L2 L3.
// On a tetrahedron mean(b)=1/840 and mean(|grad b|^2)=24 sum(|grad Li|^2)/9!.
class BubbleWeight final : public mfem::Coefficient
{
public:
    double Eval(mfem::ElementTransformation& transform, const mfem::IntegrationPoint&) override
    {
        const auto& inv = transform.InverseJacobian();
        double sum = 0;
        for (int j = 0; j < 3; ++j)
        {
            double column = 0;
            for (int i = 0; i < 3; ++i)
            {
                column += inv(i,j);
                sum += inv(i,j)*inv(i,j);
            }
            sum += column*column;
        }
        return 362880.0 / (840.0 * 840 * 24 * sum);
    }
};
}

FlowResult solveStokes(const MeshData& wall, double inlet, OutletPressures outlet, double viscosity)
{
    return solveNavierStokes(wall, inlet, outlet, viscosity, 0);
}

double CarreauYasuda::viscosity(double rate, double highShear) const
{
    if (!(highShear > 0 && zeroViscosity >= highShear && timeConstant > 0 && shape > 0 &&
          exponent > 0 && exponent <= 1 && rate >= 0 &&
          std::isfinite(zeroViscosity + timeConstant + shape + rate)))
        throw std::invalid_argument("Invalid Carreau-Yasuda parameters");
    return highShear + (zeroViscosity-highShear) *
        std::pow(1 + std::pow(timeConstant*rate, shape), (exponent-1)/shape);
}

static Eigen::Matrix3d velocityGradient(const MeshData& mesh, const Positions& u, int element)
{
    const auto& cell = mesh.cells[element];
    Eigen::Matrix3d dx, du;
    for (int j = 0; j < 3; ++j)
    {
        dx.col(j) = mesh.points[cell[j+1]] - mesh.points[cell[0]];
        du.col(j) = u[cell[j+1]] - u[cell[0]];
    }
    return du * dx.inverse();
}

static void updateBlood(FlowResult& result, const CarreauYasuda& blood, double viscosity)
{
    const auto count = result.lumen.cells.size();
    result.shearRate.resize(count);
    result.apparentViscosity.resize(count);
    for (std::size_t i = 0; i < count; ++i)
    {
        const auto grad = velocityGradient(result.lumen, result.velocity, int(i));
        result.shearRate[i] = std::sqrt(0.5) * (grad + grad.transpose()).norm();
        result.apparentViscosity[i] = blood.viscosity(result.shearRate[i], viscosity);
    }
}

class RelativeViscosity final : public mfem::Coefficient
{
public:
    RelativeViscosity(const std::vector<double>& values, double base) : values(values), base(base) {}
    double Eval(mfem::ElementTransformation& element, const mfem::IntegrationPoint&) override
    {
        return values.empty() ? 1 : values[element.ElementNo]/base;
    }
private:
    const std::vector<double>& values;
    double base;
};

static void recoverFlow(FlowResult& result, const MeshData& wall, const std::vector<std::size_t>& wallNodes, mfem::Mesh& mesh,
                        mfem::FiniteElementSpace& v, mfem::BlockVector& solution,
                        double pressureScale, double outlet, double length, double viscosity, const CarreauYasuda* blood)
{
    result.velocity.resize(mesh.GetNV());
    result.pressure.resize(mesh.GetNV());
    for (int i = 0; i < mesh.GetNV(); ++i)
    {
        for (int d = 0; d < 3; ++d)
            result.velocity[i][d] = solution.GetBlock(0)[v.DofToVDof(i,d)] * pressureScale*length/viscosity;
        result.pressure[i] = outlet + pressureScale*solution.GetBlock(1)[i];
    }
    if (blood)
        updateBlood(result, *blood, viscosity);
    result.wallPressure.resize(wall.points.size());
    result.wettedFaces.clear();
    for (auto& section : result.sections)
        section.area = section.pressure = section.flow = 0;

    // The bubble vanishes on faces, so vertex quadrature integrates cap flux exactly.
    result.wallShear.assign(wall.points.size(), Eigen::Vector3d::Zero());
    result.shearMagnitude.resize(mesh.GetNV());
    std::vector<double> area(wall.points.size());
    mfem::Array<int> face;
    for (int i = 0; i < mesh.GetNBE(); ++i)
    {
        const int attr = mesh.GetBdrAttribute(i);
        mesh.GetBdrElementVertices(i, face);
        const auto& x = result.lumen.points;
        const auto& u = result.velocity;
        const Eigen::Vector3d normal = (x[face[1]]-x[face[0]]).cross(x[face[2]]-x[face[0]]);
        if (attr == Wall)
        {
            result.wettedFaces.push_back({face[0], face[1], face[2]});
            // Fluid outward normal. The force on the wall is the negative
            // tangential viscous traction. Average adjacent faces by area.
            int element, info;
            mesh.GetBdrElementAdjacentElement(i, element, info);
            const auto grad = velocityGradient(result.lumen, u, element);
            const double mu = result.apparentViscosity.empty() ? viscosity : result.apparentViscosity[element];
            const Eigen::Vector3d viscous = -mu * (grad + grad.transpose()) * normal;
            const Eigen::Vector3d tangent = viscous - normal * (normal.dot(viscous)/normal.squaredNorm());
            for (int node : face)
            {
                const auto index = wallNodes.at(node);
                result.wallPressure.at(index) = result.pressure[node];
                result.wallShear.at(index) += tangent;
                area.at(index) += normal.norm();
            }
            continue;
        }
        auto& section = result.sections.at(attr == Inlet ? 0 : attr == Outlet ? 1 : attr-RightOutlet+2);
        section.area += normal.norm()/2;
        section.pressure += normal.norm()*(result.pressure[face[0]] + result.pressure[face[1]] +
                                           result.pressure[face[2]])/6;
        const double flux = normal.dot(u[face[0]]+u[face[1]]+u[face[2]])/6;
        section.flow += attr == Inlet ? -flux : flux;
        if (attr == Inlet)
            result.inletFlow -= flux;
        else
        {
            result.outletFlow += flux;
            if (!wall.branchPorts.empty() && attr == RightOutlet)
                result.rightFlow += flux;
            else if (!wall.branchPorts.empty())
                result.leftFlow += flux;
        }
    }
    for (auto& section : result.sections)
        if (section.area > 0)
            section.pressure /= section.area;
    for (std::size_t node = 0; node < wallNodes.size(); ++node)
    {
        const auto i = wallNodes[node];
        if (i == wall.points.size() || (!wall.vessel.empty() && !area[i]))
            continue;
        if (!(area[i] > 0))
            throw std::invalid_argument("Incomplete lumen interface");
        result.wallShear[i] /= area[i];
        result.shearMagnitude[node] = result.wallShear[i].norm();
    }
}

// Backward Euler gives P = Pref + decay * history + impedance * Q.
// Apply the implicit traction without forming dense boundary blocks.
struct PortLoad
{
    std::vector<std::pair<int,double>> entries;
    void add(mfem::Vector& y, double coefficient) const
    {
        for (const auto& [i,value] : entries)
            y[i] += coefficient*value;
    }
    double flux(const mfem::Vector& x) const
    {
        double sum = 0;
        for (const auto& [i,value] : entries)
            sum += value*x[i];
        return sum;
    }
    double history = 0, decay = 0, gain = 0, impedance = 0;
    double terminal = 0, storage = 0, inertia = 0, resistance = 0, offset = 0;
    std::vector<double> slope, intercept;

    // Eliminate staggered continuity and momentum equations from RCR to 3D.
    // At each face the downstream load is p = offset + impedance * q.
    void prepare(const ArteryState& state)
    {
        impedance = terminal;
        offset = decay * history;
        for (int i = int(slope.size())-1; i >= 0; --i)
        {
            const double divisor = 1 + storage*impedance;
            slope[i] = impedance/divisor;
            intercept[i] = offset/divisor + slope[i]*storage*state.pressure[i];
            impedance = slope[i] + resistance + inertia;
            offset = intercept[i] - inertia*state.flow[i];
        }
    }

    void advance(ArteryState& state, double q)
    {
        for (std::size_t i = 0; i < slope.size(); ++i)
        {
            const double p = intercept[i] + slope[i]*q;
            state.flow[i] = q;
            q -= storage*(p - state.pressure[i]);
            state.pressure[i] = p;
        }
        history = decay*history + gain*q;
        if (!slope.empty())
        {
            state.flow.back() = q;
            state.capacitor = history;
        }
    }
};

// Each RCR adds one rank-one term. Apply the Sherman-Morrison correction
// to the velocity smoother, retaining the local response around each cap.
class PortSmoother final : public mfem::Solver
{
    mfem::Solver& base;
    const std::vector<PortLoad>& ports;
    std::vector<PortLoad> response;
public:
    PortSmoother(mfem::Solver& base, const std::vector<PortLoad>& ports, double scale)
        : Solver(base.Height()), base(base), ports(ports), response(ports.size())
    {
        mfem::Vector load(height), u(height);
        for (size_t j = 0; j < ports.size(); ++j)
        {
            if (!ports[j].impedance)
                continue;
            load = 0.0;
            ports[j].add(load,1);
            base.Mult(load,u);
            const double denominator = 1/(scale*ports[j].impedance)+ports[j].flux(u);
            const double cutoff = 1e-12*u.Normlinf();
            for (int i = 0; i < height; ++i)
                if (std::abs(u[i]) > cutoff)
                    response[j].entries.emplace_back(i,u[i]/denominator);
        }
    }
    void SetOperator(const mfem::Operator&) override { throw std::logic_error("Fixed outlet smoother"); }
    void Mult(const mfem::Vector& x, mfem::Vector& y) const override
    {
        base.Mult(x,y);
        for (size_t j = 0; j < ports.size(); ++j)
            response[j].add(y,-ports[j].flux(y));
    }
};

class OutletOperator final : public mfem::Operator
{
public:
    OutletOperator(const mfem::Operator& base, const std::vector<PortLoad>& ports, double scale)
        : Operator(base.Height()), base(base), ports(ports), scale(scale) {}

    void Mult(const mfem::Vector& x, mfem::Vector& y) const override
    {
        base.Mult(x, y);
        for (const auto& port : ports)
            if (port.impedance > 0)
                port.add(y,scale * port.impedance * port.flux(x));
    }
private:
    const mfem::Operator& base;
    const std::vector<PortLoad>& ports;
    double scale;
};

static double inletValue(const PulseSettings& pulse, double mean, double time, double period)
{
    const auto& wave = pulse.waveform;
    if (wave.empty())
        return mean + pulse.amplitude * std::sin(2 * std::numbers::pi * time / period);
    const auto next = std::lower_bound(wave.begin(), wave.end(), std::pair{time, -HUGE_VAL});
    if (next == wave.end())
        return wave.back().second;
    if (next == wave.begin())
        return next->second;
    const auto& prev = *(next-1);
    return std::lerp(prev.second, next->second, (time-prev.first)/(next->first-prev.first));
}

struct MovingStep
{
    int step;
    const FlowResult& old;
    std::vector<double> history;
    const HyperelasticWall* hyperelastic = nullptr;
};

static FlowResult advanceWall(const MeshData& wall, double inlet, const OutletPressures& outlets,
                              double viscosity, double density, SolveProgress* progress,
                              const PulseSettings& pulse, MovingStep& motion, double dt);

static std::vector<FlowResult> solveFlow(const MeshData& wall, double inlet, OutletPressures outlets,
                                         double viscosity, double density, const MagneticField& magnetic,
                                         SolveProgress* progress, const PulseSettings* pulse, MovingStep* motion = nullptr)
{
    if (progress && progress->cancelled)
        throw std::runtime_error("Solve cancelled");
    if (!magnetic.tesla.allFinite() || !(magnetic.conductivity > 0) || !std::isfinite(magnetic.conductivity))
        throw std::invalid_argument("Invalid electromagnetic inputs");
    if (!(density >= 0) || !std::isfinite(density))
        throw std::invalid_argument("Invalid flow parameters");
    const bool tagged = !wall.vessel.empty();
    if (tagged)
    {
        if (const auto error = validateVessel(wall); !error.empty())
            throw std::invalid_argument(error);
    }
    auto tags = outletTags(wall);
    if (!tagged)
    {
        tags.push_back(1);
        if (!wall.branchPorts.empty())
            tags.push_back(2);
    }
    auto& pressures = outlets.values;
    if (pressures.size() == 1)
        pressures.resize(tags.size(), pressures.front());
    if (pressures.size() != tags.size() || pressures.empty() ||
        !(viscosity > 0) || !std::isfinite(viscosity) || !std::isfinite(inlet-pressures.front()))
        throw std::invalid_argument("Invalid flow parameters");
    const double outlet = pressures.front();
    double outletScale = 0;
    for (double pressure : pressures)
    {
        if (!std::isfinite(pressure-outlet))
            throw std::invalid_argument("Invalid flow parameters");
        outletScale = std::max(outletScale, std::abs(pressure-outlet));
    }
    int steps = 1, cycleSteps = 1;
    double period = 0;
    double dt = 0;
    double pressureScale = std::max(std::abs(inlet-outlet), outletScale);
    if (pulse)
    {
        const auto& wave = pulse->waveform;
        for (std::size_t j = tags.size(); j < pulse->rcr.size(); ++j)
            if (pulse->rcr[j])
                throw std::invalid_argument("Invalid pulse boundary");
        if (pulse->prescribeFlow && wave.empty())
            throw std::invalid_argument("Invalid pulse boundary");
        period = 60 / pulse->heartRate;
        if (!wave.empty())
        {
            if (wave.size() < 2 || wave.front().first != 0 || wave.front().second != wave.back().second)
                throw std::invalid_argument("Expected a closed waveform starting at zero seconds");
            double last = -1;
            pressureScale = outletScale;
            for (const auto& [time, value] : wave)
            {
                if (!(time > last) || !std::isfinite(value))
                    throw std::invalid_argument("Invalid waveform samples");
                last = time;
                if (!pulse->prescribeFlow)
                    pressureScale = std::max(pressureScale, std::abs(value-outlet));
            }
            period = last;
        }
        const double perCycle = std::ceil(period / pulse->maxStep);
        if (!(density > 0 && period > 0 && std::isfinite(period) && perCycle >= 4 &&
              pulse->cycles > 0 && perCycle * pulse->cycles <= 10000 && pulse->saveEvery > 0 &&
              std::ceil(perCycle * pulse->cycles / pulse->saveEvery) <= 120 &&
              pulse->amplitude >= 0 && std::isfinite(pulse->amplitude)))
            throw std::invalid_argument("Invalid pulse settings");
        cycleSteps = int(perCycle);
        steps = cycleSteps * pulse->cycles;
        dt = period / perCycle;
        // Use one scale throughout, including zero crossings and reversed flow.
        if (wave.empty())
            pressureScale = std::max(pressureScale, pulse->amplitude);
        if (pressureScale == 0)
            pressureScale = 1;
    }
    std::vector<FlowResult> frames;
    FlowResult result;
    const auto setupStart = std::chrono::steady_clock::now();
    result.sections.push_back({tagged ? 1 : 0});
    for (int tag : tags)
        result.sections.push_back({tag});
    result.boundaryPressure.push_back(inlet);
    result.boundaryPressure.insert(result.boundaryPressure.end(), pressures.begin(), pressures.end());
    // Map lumen vertices to the source once, independently of sampling frequency.
    std::vector<std::size_t> wallNodes;
    if (tagged)
    {
        auto fluid = extractDomain(wall, 1);
        result.lumen = std::move(fluid.mesh);
        wallNodes = std::move(fluid.nodes);
    }
    else
    {
        result.lumen = wall.branchPorts.empty() ? makeTubeLumen(wall) : makeBranchLumen(wall);
        const auto width = wallStride(wall);
        wallNodes.assign(result.lumen.points.size(), wall.points.size());
        for (std::size_t i = 0; i < wall.points.size()/width; ++i)
        {
            const auto node = wall.branchPorts.empty() ? (i/tubeSectors+1)*stride-tubeSectors + i%tubeSectors : 3*i+2;
            wallNodes.at(node) = width*i;
        }
    }
    // Scale the linear system by the inlet radius so velocity and pressure
    // blocks remain comparable even for millimetre vessels expressed in metres.
    const double length = tagged ? inletRadius(wall) : wall.branchPorts.empty()
        ? (result.lumen.points[stride-tubeSectors] - result.lumen.points[0]).norm()
        : (wall.points[0] - wall.points[wallStride(wall) * branchHalfSectors]).norm() / 2;
    if (!(length > 0) || !std::isfinite(length))
        throw std::invalid_argument("Invalid flow parameters");
    std::vector<Eigen::Vector3d> shearSum;
    std::vector<double> magnitudeSum;
    // Compare matching phases. Subtract the fixed reference pressure so a large
    // baseline cannot conceal a changing Windkessel state under prescribed flow.
    struct PortSample { double flow, pressure; };
    std::vector<PortSample> previousCycle(pulse && pulse->cycles > 1 ? cycleSteps*result.sections.size() : 0);
    double pressureChange = 0, pressureNorm = 0;
    double flowChange = 0, flowNorm = 0;
    auto recordCycle = [&](int t)
    {
        if (!previousCycle.empty() && t > steps-2*cycleSteps)
        {
            for (std::size_t j = 0; j < result.sections.size(); ++j)
            {
                auto& previous = previousCycle[((t-1)%cycleSteps)*result.sections.size()+j];
                const double flux = result.sections[j].flow;
                const double drop = result.boundaryPressure[j] - (j ? pressures[j-1] : outlet);
                if (t > steps-cycleSteps)
                {
                    const double change = flux-previous.flow;
                    const double dp = drop-previous.pressure;
                    pressureChange += dp*dp;
                    pressureNorm += drop*drop;
                    flowChange += change*change;
                    flowNorm += flux*flux;
                }
                previous = {flux, drop};
            }
        }
        if (t > steps-cycleSteps)
        {
            // Integrate every physical step, independent of animation sampling.
            if (shearSum.empty())
            {
                shearSum.assign(result.lumen.points.size(), Eigen::Vector3d::Zero());
                magnitudeSum.resize(shearSum.size());
            }
            for (std::size_t node = 0; node < wallNodes.size(); ++node)
            {
                if (wallNodes[node] == wall.points.size())
                    continue;
                shearSum[node] += result.wallShear[wallNodes[node]];
                magnitudeSum[node] += result.shearMagnitude[node];
            }
        }
        if (t == steps)
        {
            auto& cycle = result.cycle;
            if (pulse->cycles > 1)
            {
                cycle.relativeFlowError = std::sqrt(flowChange/std::max(flowNorm, 1e-60));
                cycle.relativePressureError = std::sqrt(pressureChange/std::max(pressureNorm, 1e-60));
            }
            for (std::size_t i = 0; i < shearSum.size(); ++i)
            {
                const double net = shearSum[i].norm()/cycleSteps;
                const double mean = magnitudeSum[i]/cycleSteps;
                cycle.tawss.push_back(mean);
                cycle.osi.push_back(mean > 1e-12 ? 0.5*(1-std::min(1.0, net/mean)) : NAN);
                cycle.rrt.push_back(net > 1e-12 ? 1/net : NAN);
            }
        }
    };

    if (pulse && pulse->wall && !motion)
    {
        const auto& material = *pulse->wall;
        if ((tagged && !hasSolid(wall)) || !(material.radius > 0 && material.density > 0 &&
            material.relaxation > 0 && material.relaxation <= 1 && material.tolerance > 0 &&
            material.maxIterations > 0 && std::isfinite(material.radius + material.density + material.tolerance)))
            throw std::invalid_argument("Dynamic coupling requires a solid wall and valid parameters");
        result.velocity.assign(result.lumen.points.size(), Eigen::Vector3d::Zero());
        result.wallDisplacement.assign(wall.points.size(), Eigen::Vector3d::Zero());
        result.wallVelocity = result.wallDisplacement;
        std::unique_ptr<HyperelasticWall> hyperelastic;
        if (material.hyperelastic)
        {
            const auto& reference = material.reference.points.empty() ? wall : material.reference;
            hyperelastic = std::make_unique<HyperelasticWall>(wall, reference, material.radius,
                material.young, material.poisson, material.referencePressure);
        }
        MovingStep state{1, result, std::vector<double>(tags.size()), hyperelastic.get()};
        for (int t = 1; t <= steps; ++t)
        {
            state.step = t;
            result = advanceWall(wall, inlet, outlets, viscosity, density, progress, *pulse, state, dt);
            if (pulse->stepLimit == t && t < steps)
            {
                frames.push_back(std::move(result));
                break;
            }
            recordCycle(t);
            if (t == steps)
                frames.push_back(std::move(result));
            else if (t % pulse->saveEvery == 0)
                frames.push_back(result);
        }
        return frames;
    }
    auto scaled = result.lumen;
    for (auto& point : scaled.points)
        point /= length;
    auto mesh = makeTubeMesh(scaled);
    scaled = {};
    mfem::H1_FECollection linear(1, 3);
    mfem::FiniteElementSpace v(&mesh, &linear, 3), p(&mesh, &linear);
    const int groups = mesh.bdr_attributes.Max();
    mfem::Array<int> fixed(groups), entry(groups), essential, marker;
    fixed = 0;
    entry = 0;
    fixed[Wall-1] = entry[Inlet-1] = 1;
    v.GetEssentialTrueDofs(fixed, essential);
    v.GetEssentialVDofs(fixed, marker);

    // Assemble the unit pressure load once. Transient steps scale it by the instantaneous drop.
    // Natural end condition: du/dn - p n = -p_end n. Wall velocity is zero.
    mfem::ConstantCoefficient one(1);
    mfem::LinearForm force(&v);
    force.AddBoundaryIntegrator(new mfem::VectorBoundaryFluxLFIntegrator(one, -1), entry);
    force.Assemble();
    std::vector<PortLoad> ports(tags.size());
    result.arteries.resize(tags.size());
    if (pulse)
        for (std::size_t j = 0; j < pulse->arteries.size(); ++j)
            if (pulse->arteries[j] && (j >= tags.size() || j >= pulse->rcr.size() || !pulse->rcr[j]))
                throw std::invalid_argument("1D artery requires a matching RCR outlet");
    const double conductance = length*length*length/viscosity;
    mfem::Vector prescribed(v.GetVSize());
    prescribed = 0.0;
    for (std::size_t j = 0; j < ports.size(); ++j)
    {
        const bool dynamic = pulse && j < pulse->rcr.size() && pulse->rcr[j];
        if (!dynamic && pressures[j] == outlet)
            continue;
        mfem::Array<int> cap(groups);
        cap = 0;
        cap[j == 0 ? Outlet-1 : RightOutlet+int(j)-2] = 1;
        mfem::LinearForm load(&v);
        load.AddBoundaryIntegrator(new mfem::VectorBoundaryFluxLFIntegrator(one, -1), cap);
        load.Assemble();
        for (int i : essential)
            load[i] = 0;
        prescribed.Add((pressures[j]-outlet)/pressureScale, load);
        if (dynamic)
        {
            const auto [r1, r2, c] = *pulse->rcr[j];
            if (!(r1 >= 0 && r2 > 0 && c > 0 && std::isfinite(r1+r2+c)))
                throw std::invalid_argument("Invalid Windkessel parameters");
            auto& port = ports[j];
            if (motion)
                port.history = motion->history[j];
            port.gain = 1 / (c/dt + 1/r2);
            port.decay = port.gain * (c/dt);
            port.terminal = r1 + port.gain;
            if (j < pulse->arteries.size() && pulse->arteries[j])
            {
                const auto [l,r,c0,n] = *pulse->arteries[j];
                if (!(l > 0 && r > 0 && c0 > 0 && std::isfinite(l+r+c0) && n >= 1 && n <= 1024))
                    throw std::invalid_argument("Invalid 1D artery");
                const double area = std::acos(-1.0)*r*r, dx = l/n;
                port.storage = area*dx/(density*c0*c0*dt);
                port.inertia = density*dx/(area*dt);
                port.resistance = 8*viscosity*dx/(area*r*r);
                if (!(port.storage > 0 && port.inertia > 0 && std::isfinite(port.storage+port.inertia+port.resistance)))
                    throw std::invalid_argument("Invalid 1D coefficients");
                port.slope.resize(n);
                port.intercept.resize(n);
                auto& state = result.arteries[j];
                if (motion && motion->step > 1)
                    state = motion->old.arteries.at(j);
                state.reference = pressures[j];
                state.pressure.resize(n);
                state.flow.resize(n+1);
            }
            port.prepare(result.arteries[j]);
            for (int i = 0; i < load.Size(); ++i)
                if (load[i] != 0)
                    port.entries.emplace_back(i,load[i]);
        }
    }
    BubbleWeight weight;
    const double transient = pulse ? density * length * length / (viscosity * dt) : 0;
    mfem::ConstantCoefficient timeWeight(transient);
    // The three velocity components share the same scalar Helmholtz matrix.
    mfem::BilinearForm diffusion(&p), stabilization(&p), mass(&p);
    diffusion.AddDomainIntegrator(new mfem::DiffusionIntegrator);
    if (pulse)
        diffusion.AddDomainIntegrator(new mfem::MassIntegrator(timeWeight));
    stabilization.AddDomainIntegrator(new mfem::DiffusionIntegrator(weight));
    mass.AddDomainIntegrator(new mfem::MassIntegrator);
    for (auto* form : {&diffusion, &stabilization, &mass})
    {
        form->Assemble();
        form->Finalize(0);
    }
    mfem::MixedBilinearForm divergence(&v, &p);
    divergence.AddDomainIntegrator(new mfem::VectorDivergenceIntegrator);
    divergence.Assemble();
    divergence.Finalize();
    const int nv = mesh.GetNV();
    mfem::Array<int> components({0, nv, 2*nv, 3*nv}), wallDofs;
    p.GetEssentialTrueDofs(fixed, wallDofs);
    for (int i : wallDofs)
        diffusion.SpMat().EliminateRowCol(i);
    for (int i : essential)
        force[i] = 0;


    mfem::Array<int> offsets({0, v.GetVSize(), v.GetVSize()+p.GetVSize()});
    mfem::TransposeOperator gradient(&divergence.SpMat());
    mfem::BlockOperator system(offsets);
    mfem::BlockOperator helmholtz(components);
    mfem::GSSmoother scalarInverse(diffusion.SpMat()), pressureInverse(mass.SpMat());
    mfem::BlockDiagonalPreconditioner velocityInverse(components);
    for (int d = 0; d < 3; ++d)
    {
        helmholtz.SetDiagonalBlock(d,&diffusion.SpMat());
        velocityInverse.SetDiagonalBlock(d,&scalarInverse);
    }
    system.SetBlock(0, 0, &helmholtz);
    system.SetBlock(0, 1, &gradient, -1);
    system.SetBlock(1, 0, &divergence.SpMat(), -1);
    system.SetBlock(1, 1, &stabilization.SpMat(), -1);
    mfem::BlockDiagonalPreconditioner preconditioner(offsets);
    preconditioner.SetDiagonalBlock(0, &velocityInverse);
    std::unique_ptr<TransientPressure> transientPressure;
    if (pulse && (p.GetVSize() > 10000 || pulse->blood || motion))
        transientPressure = std::make_unique<TransientPressure>(mass.SpMat(),p,fixed,transient);
    preconditioner.SetDiagonalBlock(1, &pressureInverse);
    mfem::BlockLowerTriangularPreconditioner triangular(offsets);
    mfem::ScaledOperator negativeDivergence(&divergence.SpMat(),-1);
    mfem::ScaledOperator negativeSchur(transientPressure ? static_cast<mfem::Operator*>(transientPressure.get()) : &pressureInverse,-1);
    PortSmoother portInverse(velocityInverse,ports,conductance);
    triangular.SetDiagonalBlock(0,&portInverse);
    triangular.SetBlock(1,0,&negativeDivergence);
    triangular.SetDiagonalBlock(1,&negativeSchur);
    result.setupSeconds = std::chrono::duration<double>(std::chrono::steady_clock::now()-setupStart).count();
    mfem::BlockVector rhs(offsets), solution(offsets);
    rhs = 0.0;
    solution = 0.0;
    const auto* blood = pulse && pulse->blood ? &*pulse->blood : nullptr;
    mfem::Vector gridVelocity(motion ? v.GetVSize() : 0), lifting(gridVelocity.Size());
    if (motion)
    {
        const double scale = viscosity/(pressureScale*length);
        result.velocity = motion->old.velocity;
        for (int i = 0; i < nv; ++i)
            for (int d = 0; d < 3; ++d)
            {
                const int k = v.DofToVDof(i,d);
                solution.GetBlock(0)[k] = result.velocity[i][d]*scale;
                gridVelocity[k] = (result.lumen.points[i][d]-motion->old.lumen.points[i][d])*scale/dt;
                lifting[k] = marker[k] ? gridVelocity[k] : 0;
            }
        // The continuity block is -D. Move the known wall columns to the right.
        divergence.SpMat().Mult(lifting, rhs.GetBlock(1));
    }
    divergence.SpMat().EliminateCols(marker);
    if (blood)
    {
        result.velocity.resize(nv, Eigen::Vector3d::Zero());
        updateBlood(result, *blood, viscosity);
    }
    if (!pulse && pressureScale != 0)
    {
        force *= (inlet - outlet) / pressureScale;
        force += prescribed;
        rhs.GetBlock(0) = force;
        mfem::MINRESSolver solver;
        solver.SetOperator(system);
        solver.SetPreconditioner(preconditioner);
        solver.SetRelTol(1e-9);
        solver.SetMaxIter(1500);
        solver.Mult(rhs, solution);
        if (!solver.GetConverged())
            throw std::runtime_error("Stokes solve did not converge");
    }

    // Picard linearization in scaled variables. Freeze the advecting P1 field
    // and retain the Stokes pressure stabilization. Convection breaks symmetry.
    const double inertia = density * pressureScale * length * length / (viscosity*viscosity);
    const bool feedback = !magnetic.tesla.isZero(0) && pressureScale != 0;
    for (int t = motion ? motion->step : 1; t <= steps; ++t)
    {
        double target = 0;
        if (pulse)
        {
            if (progress)
                progress->timeStep = t;
            target = inletValue(*pulse, inlet, (t % cycleSteps)*dt, period);
            const double drop = pulse->prescribeFlow ? 0 : target - outlet;
            result.boundaryPressure[0] = outlet+drop;
            auto& load = rhs.GetBlock(0);
            load.Set(drop / pressureScale, force);
            load += prescribed;
            for (std::size_t j = 0; j < ports.size(); ++j)
            {
                auto& port = ports[j];
                if (port.impedance > 0)
                {
                    port.prepare(result.arteries[j]);
                    port.add(load,port.offset / pressureScale);
                }
            }
            // Backward Euler on P1 velocity. Reuse the scalar mass matrix for
            // each component of the previous time level, with no slip at walls.
            const int n = mesh.GetNV();
            for (int d = 0; d < 3; ++d)
            {
                mfem::Vector oldVelocity(solution.GetBlock(0), d*n, n), history(load, d*n, n);
                mass.SpMat().AddMult(oldVelocity, history, transient);
            }
            for (int i : essential)
                load[i] = 0;
        }
        if (pulse || inertia != 0 || feedback)
        {
            const int n = mesh.GetNV();
            mfem::GridFunction previous(&v);
            mfem::VectorGridFunctionCoefficient wind(&previous);
            mfem::Vector applied(feedback ? v.GetVSize() : 0), change(applied.Size());
            applied = 0.0;
            for (int step = 1; step <= 20; ++step)
            {
                if (progress && progress->cancelled)
                    throw std::runtime_error("Solve cancelled");
                previous = solution.GetBlock(0);
                if (feedback)
                {
                    // Recover SI velocity from the current Picard iterate. The force
                    // is integrated in N, so divide by the pressure force scale.
                    result.velocity.resize(n);
                    for (int i = 0; i < n; ++i)
                        for (int d = 0; d < 3; ++d)
                            result.velocity[i][d] = previous[v.DofToVDof(i,d)] * pressureScale*length/viscosity;
                    const auto em = solveElectromagnetics(result.lumen, result.velocity,
                                                           magnetic.tesla, magnetic.conductivity);
                    const double scale = pressureScale*length*length;
                    for (int i = 0; i < n; ++i)
                        for (int d = 0; d < 3; ++d)
                        {
                            const int j = v.DofToVDof(i,d);
                            change[j] = marker[j] ? 0 : em.nodalForce[i][d]/scale - applied[j];
                        }
                    result.forceResidual = change.Norml2()/force.Norml2();
                    applied.Add(step == 1 ? 1.0 : 0.95, change);
                    rhs.GetBlock(0) = force;
                    rhs.GetBlock(0) += applied;
                }
                mfem::BilinearForm advection(&p);
                mfem::BlockOperator transport(components);
                // The pulsatile initial condition is rest, hence no convection.
                if (!pulse || t > 1 || motion)
                {
                    if (motion)
                        previous -= gridVelocity;
                    advection.AddDomainIntegrator(new mfem::ConvectionIntegrator(wind, inertia));
                    advection.Assemble();
                    advection.Finalize(0);
                    if (motion)
                        for (int d = 0; d < 3; ++d)
                        {
                            mfem::Vector known(lifting, d*n, n), load(rhs.GetBlock(0), d*n, n);
                            advection.SpMat().AddMult(known, load, -1);
                        }
                    for (int i : wallDofs)
                        advection.SpMat().EliminateRowCol(i, mfem::Operator::DIAG_ZERO);
                    for (int d = 0; d < 3; ++d)
                        transport.SetBlock(d, d, &advection.SpMat());
                }
                // Freeze viscosity at the previous time level, like the Oseen wind.
                // Symmetric stress couples velocity components. Keep the scalar preconditioner.
                RelativeViscosity ratio(result.apparentViscosity, viscosity);
                mfem::ConstantCoefficient zero(0);
                mfem::BilinearForm stress(&v);
                mfem::Operator* viscous = &helmholtz;
                if (blood || motion)
                {
                    stress.AddDomainIntegrator(new mfem::ElasticityIntegrator(zero, ratio));
                    stress.AddDomainIntegrator(new mfem::VectorMassIntegrator(timeWeight));
                    stress.Assemble();
                    stress.Finalize(0);
                    if (motion)
                        stress.SpMat().AddMult(lifting, rhs.GetBlock(0), -1);
                    for (int i : essential)
                    {
                        stress.SpMat().EliminateRowCol(i);
                        rhs.GetBlock(0)[i] = motion ? lifting[i] : 0;
                    }
                    viscous = &stress.SpMat();
                }
                mfem::SumOperator momentum(viscous, 1, &transport, 1, false, false);
                OutletOperator coupled(momentum, ports, conductance);
                system.SetBlock(0, 0, &coupled);
                mfem::GMRESSolver linearSolver;
                linearSolver.SetOperator(system);
                if (transientPressure)
                    linearSolver.SetPreconditioner(triangular);
                else
                    linearSolver.SetPreconditioner(preconditioner);
                linearSolver.iterative_mode = true;
                linearSolver.SetKDim(60);
                linearSolver.SetMaxIter(1200);
                linearSolver.SetRelTol(transientPressure ? 1e-10 : 1e-7);
                linearSolver.SetAbsTol(1e-10);
                linearSolver.Mult(rhs, solution);
                result.iterations += linearSolver.GetNumIterations();
                if (!linearSolver.GetConverged())
                    throw std::runtime_error("Navier-Stokes linear solve did not converge");
                // Frozen convection makes flux linear in the inlet traction.
                // A second solve supplies its slope for the integral constraint.
                if (pulse && pulse->prescribeFlow)
                {
                    mfem::BlockVector unit(offsets), response(offsets);
                    unit = 0.0;
                    unit.GetBlock(0) = force;
                    linearSolver.iterative_mode = false;
                    linearSolver.Mult(unit, response);
                    result.iterations += linearSolver.GetNumIterations();
                    const double slope = force * response.GetBlock(0);
                    if (!linearSolver.GetConverged() || !(slope > 0))
                        throw std::runtime_error("Inlet flow constraint failed, relative residual " +
                            std::to_string(linearSolver.GetFinalNorm()/linearSolver.GetInitialNorm()));
                    const double correction = (target/(pressureScale*conductance) -
                                               force * solution.GetBlock(0)) / slope;
                    solution.Add(correction, response);
                    result.boundaryPressure[0] += correction * pressureScale;
                }
                // One Oseen solve per time step, with the wind frozen at u(n-1).
                if (pulse)
                    break;
                previous -= solution.GetBlock(0);
                result.picardIterations = step;
                result.velocityResidual = previous.Norml2()/std::max(1e-30, solution.GetBlock(0).Norml2());
                if (progress)
                {
                    progress->flowStep = step;
                    progress->velocityResidual = result.velocityResidual;
                    progress->forceResidual = result.forceResidual;
                }
                if (result.velocityResidual <= 1e-6 && result.forceResidual <= 1e-9)
                    break;
                if (step == 20)
                    throw std::runtime_error("Picard iteration did not converge");
            }
        }
        result.time = t * dt;
        result.inletFlow = result.outletFlow = 0;
        result.leftFlow = result.rightFlow = 0;
        recoverFlow(result, wall, wallNodes, mesh, v, solution, pressureScale, outlet, length, viscosity, blood);
        if (pulse)
        {
            for (std::size_t j = 0; j < ports.size(); ++j)
            {
                auto& port = ports[j];
                const double flux = result.sections[j+1].flow;
                result.boundaryPressure[j+1] = pressures[j] + port.offset + port.impedance*flux;
                port.advance(result.arteries[j], flux);
                if (motion)
                    motion->history[j] = port.history;
            }
            if (motion || (pulse->stepLimit == t && t < steps))
            {
                frames.push_back(std::move(result));
                break;
            }
            recordCycle(t);
            if (t % pulse->saveEvery && t != steps)
                continue;
        }
        if (t == steps)
            frames.push_back(std::move(result));
        else
            frames.push_back(result);
    }
    return frames;
}

// Imported meshes share interface vertices. Extend their displacement into
// the lumen by graph smoothing, keeping the caps and solid nodes prescribed.
static MeshData displacedMesh(const MeshData& wall, Positions offset)
{
    MeshData moved = wall;
    if (!wall.vessel.empty())
    {
        std::vector<bool> fixed(offset.size());
        for (std::size_t i = 0; i < wall.cells.size(); ++i)
        {
            if (wall.vessel[i].region == 2)
                for (auto node : wall.cells[i])
                    fixed[node] = true;
            for (int j = 0; j < 4; ++j)
                if (wall.vessel[i].faces[j] != 0)
                    for (auto node : oppositeFace(wall.cells[i], j))
                        fixed[node] = true;
        }
        std::vector<std::vector<std::size_t>> neighbors(offset.size());
        for (const auto& cell : wall.cells)
            for (auto node : cell)
                if (!fixed[node])
                    for (auto other : cell)
                        if (other != node)
                            neighbors[node].push_back(other);
        for (int k = 0; k < 30; ++k)
            for (std::size_t i = 0; i < offset.size(); ++i)
                if (!neighbors[i].empty())
                {
                    offset[i].setZero();
                    for (auto j : neighbors[i])
                        offset[i] += offset[j];
                    offset[i] /= double(neighbors[i].size());
                }
    }
    for (std::size_t i = 0; i < offset.size(); ++i)
        moved.points[i] += offset[i];
    if (auto error = checkDeformation(wall, moved.points, 0); !error.empty())
        throw std::runtime_error(error);
    return moved;
}

static FlowResult advanceWall(const MeshData& wall, double inlet, const OutletPressures& outlets,
                              double viscosity, double density, SolveProgress* progress,
                              const PulseSettings& pulse, MovingStep& motion, double dt)
{
    const auto& m = *pulse.wall;
    const auto& reference = m.reference.points.empty() ? wall : m.reference;
    const auto& old = motion.old;
    Positions guess = old.wallDisplacement;
    WallInertia mass{m.density/(dt*dt), guess};
    for (std::size_t i = 0; i < guess.size(); ++i)
        mass.predictor[i] += dt * old.wallVelocity[i];
    int iterations = 0;
    for (int k = 1; k <= m.maxIterations; ++k)
    {
        // Roll back velocity and Windkessel history for every interface trial.
        MovingStep trial = motion;
        auto moved = displacedMesh(wall, guess);
        auto frames = solveFlow(moved, inlet, outlets, viscosity, density, {}, progress, &pulse, &trial);
        auto& flow = frames.front();
        iterations += flow.iterations;
        const auto solid = motion.hyperelastic ? motion.hyperelastic->solve(flow.wallPressure, flow.wallShear, &mass, guess)
            : solveWallPressure(wall, m.radius, m.young, m.poisson, flow.wallPressure, reference, flow.wallShear, &mass);
        double residual = 0;
        for (std::size_t i = 0; i < guess.size(); ++i)
        {
            const double delta = (solid.displacement[i]-guess[i]).norm()/m.radius;
            if (!std::isfinite(delta))
                throw std::runtime_error("Invalid wall displacement");
            residual = std::max(residual, delta);
        }
        if (progress)
        {
            progress->wallStep = k;
            progress->wallResidual = residual;
        }
        if (residual <= m.tolerance)
        {
            motion.history = std::move(trial.history);
            flow.wallIterations = k;
            flow.iterations = iterations;
            flow.wallResidual = residual;
            flow.wallDisplacement = guess;
            flow.wallVelocity.resize(guess.size());
            for (std::size_t i = 0; i < guess.size(); ++i)
                flow.wallVelocity[i] = (guess[i]-old.wallDisplacement[i])/dt;
            return std::move(flow);
        }
        for (std::size_t i = 0; i < guess.size(); ++i)
            guess[i] += m.relaxation * (solid.displacement[i]-guess[i]);
    }
    throw std::runtime_error("Dynamic wall did not converge at step " + std::to_string(motion.step));
}

FlowResult solveNavierStokes(const MeshData& wall, double inlet, OutletPressures outlet, double viscosity, double density,
                             const MagneticField& magnetic, SolveProgress* progress)
{
    auto frames = solveFlow(wall, inlet, outlet, viscosity, density, magnetic, progress, nullptr);
    return std::move(frames.front());
}

std::vector<FlowResult> solvePulsatile(const MeshData& wall, double meanInlet, OutletPressures outlet,
                                       double viscosity, double density, const PulseSettings& pulse,
                                       SolveProgress* progress)
{
    return solveFlow(wall, meanInlet, outlet, viscosity, density, {}, progress, &pulse);
}
}
