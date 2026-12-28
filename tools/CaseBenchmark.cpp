#include "CaseLoader.h"
#include "TubeFlow.h"
#include <QCoreApplication>
#include <QPluginLoader>
#include <QElapsedTimer>
#include <algorithm>
#include <iostream>
#ifdef _WIN32
#include <windows.h>
#include <psapi.h>
#endif

static void report(const char* stage, const QElapsedTimer& timer)
{
    std::cout << stage << " seconds=" << timer.elapsed()/1000.;
#ifdef _WIN32
    PROCESS_MEMORY_COUNTERS memory{};
    if (GetProcessMemoryInfo(GetCurrentProcess(),&memory,sizeof(memory)))
        std::cout << " peakMiB=" << memory.PeakWorkingSetSize/1048576;
#endif
    std::cout << std::endl;
}

int main(int argc, char** argv)
{
    QCoreApplication app(argc,argv);
    if (argc < 2 || argc > 4 || (argc == 4 && app.arguments()[3] != "--carreau"))
    {
        std::cerr << "Usage: CaseBenchmark case.json [steps [--carreau]]\n";
        return 2;
    }
    QPluginLoader plugin(app.applicationDirPath()+"/loaders/SimVascular");
    auto* loader = qobject_cast<bio::CaseLoader*>(plugin.instance());
    if (!loader)
    {
        std::cerr << plugin.errorString().toStdString();
        return 1;
    }
    try
    {
        QElapsedTimer timer;
        timer.start();
        auto data = loader->load(app.arguments()[1]);
        bio::PulseSettings pulse;
        if (argc == 4)
            pulse.blood.emplace();
        pulse.prescribeFlow = true;
        pulse.waveform = data.waveform;
        pulse.maxStep = data.dt;
        pulse.saveEvery = 10000;
        pulse.rcr.clear();
        std::vector<double> pd;
        for (const auto& face : data.boundaries)
            if (face.tag >= 10)
            {
                pulse.rcr.push_back(bio::Windkessel{face.rp, face.rd, face.compliance});
                pd.push_back(face.pd);
            }
        std::cout << "tet=" << data.mesh.cells.size() << " outlets=" << pd.size()
                  << " q0=" << pulse.waveform.front().second << " dt=" << data.dt << " ";
        report("load",timer);
        if (argc < 3)
            return 0;
        pulse.stepLimit = app.arguments()[2].toInt();
        if (pulse.stepLimit <= 0)
            return 2;
        timer.restart();
        const auto frames = bio::solvePulsatile(data.mesh,0,bio::OutletPressures(pd),data.viscosity,data.density,pulse);
        report("solve",timer);
        const auto& f = frames.back();
        std::cout.precision(12);
        std::cout << "setup=" << f.setupSeconds << " t=" << f.time << " iterations=" << f.iterations
                  << " inlet=" << f.inletFlow << " outlet=" << f.outletFlow << " Pin=" << f.boundaryPressure.front();
        if (f.inletFlow != 0)
            std::cout << " balance=" << (f.inletFlow-f.outletFlow)/f.inletFlow;
        else
            std::cout << " absoluteImbalance=" << std::abs(f.outletFlow);
        std::cout << std::endl;
        if (pulse.blood)
        {
            const auto range = std::minmax_element(f.apparentViscosity.begin(), f.apparentViscosity.end());
            std::cout << "viscosityPaS=" << *range.first << ".." << *range.second << std::endl;
        }
        for (const auto& s : f.sections)
            std::cout << s.tag << " Q=" << s.flow << " P=" << s.pressure << std::endl;
    }
    catch (const std::exception& e)
    {
        std::cerr << e.what() << std::endl;
        return 1;
    }
}
