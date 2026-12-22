#include "MeshValidation.h"
#include "FfdCage.h"
#include "MeshQuality.h"
#include "TubeSample.h"
#include <algorithm>
#include <charconv>
#include <chrono>
#include <iostream>
#include <string_view>

#ifdef _WIN32
#define NOMINMAX
#include <windows.h>
#include <psapi.h>
#endif

using Clock = std::chrono::steady_clock;

double elapsedMs(Clock::time_point start)
{
    return std::chrono::duration<double, std::milli>(Clock::now() - start).count();
}

int main(int argc, char** argv)
{
    unsigned nodes = 0;
    if (argc == 2)
    {
        const std::string_view arg(argv[1]);
        const auto result = std::from_chars(arg.data(), arg.data() + arg.size(), nodes);
        if (result.ec != std::errc() || result.ptr != arg.data() + arg.size())
            nodes = 0;
    }
    if (nodes < 289 || nodes > 5000000)
    {
        std::cerr << "Usage: TubeBenchmark <target node count, 289 to 5000000>\n";
        return 1;
    }

    // Use an even number of layers so the middle cross section is always sampled.
    const auto mesh = bio::makeTubeSample(2 * ((nodes - 1) / 34));
    const double height = mesh.points.back().z();
    const double startZ = height * 0.375;
    const double endZ = height * 0.625;
    bio::FfdCage cage;
    auto start = Clock::now();
    if (!cage.bind(mesh.points, startZ, endZ))
        return 1;
    const double bindMs = elapsedMs(start);
    auto controls = cage.plane(1);
    for (auto& control : controls)
        control.head<2>() *= 0.5;

    // Warm up once, then measure independent previews from the same reference state.
    const auto& candidate = cage.deform(controls);
    std::array<double, 11> samples;
    for (double& time : samples)
    {
        start = Clock::now();
        cage.deform(controls);
        time = elapsedMs(start);
    }
    std::sort(samples.begin(), samples.end());
    start = Clock::now();
    const auto error = bio::checkDeformation(mesh, candidate, 0);
    const double checkMs = elapsedMs(start);
    if (!error.empty())
    {
        std::cerr << error << '\n';
        return 1;
    }

    std::size_t moved = 0;
    double fixedDrift = 0;
    for (std::size_t i = 0; i < candidate.size(); ++i)
    {
        const auto& p = mesh.points[i];
        const double delta = (candidate[i] - p).norm();
        if (p.z() <= startZ || p.z() >= endZ)
            fixedDrift = std::max(fixedDrift, delta);
        if (delta > 0)
            ++moved;
    }

    double minQuality = 1;
    std::size_t low = 0;
    std::size_t invalid = 0;
    for (const auto& c : mesh.cells)
    {
        const auto q = bio::evaluateQuality({candidate[c[0]], candidate[c[1]], candidate[c[2]], candidate[c[3]]});
        minQuality = std::min(minQuality, q.scaledJacobian);
        low += q.scaledJacobian < 0.3;
        invalid += q.degenerate || q.determinant < 0;
    }
    std::cout << "nodes=" << mesh.points.size() << " cells=" << mesh.cells.size()
              << " moved=" << moved << " fixed_drift=" << fixedDrift
              << " min_scaled_J=" << minQuality << " below_0.3=" << low << " invalid=" << invalid
              << " bind_ms=" << bindMs << " preview_median_ms=" << samples[5]
              << " check_ms=" << checkMs;
#ifdef _WIN32
    PROCESS_MEMORY_COUNTERS memory{};
    if (GetProcessMemoryInfo(GetCurrentProcess(), &memory, sizeof(memory)))
        std::cout << " peak_MiB=" << memory.PeakWorkingSetSize / 1048576.0;
#endif
    std::cout << '\n';
    return invalid || fixedDrift != 0 || !moved;
}
