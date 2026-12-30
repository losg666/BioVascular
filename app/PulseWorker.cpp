#include "PulseProject.h"
#include <QCoreApplication>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <algorithm>
#include <iostream>

int main(int argc, char** argv)
{
    QCoreApplication app(argc, argv);
    if (app.arguments().size() != 3)
        return 2;
    try
    {
        const auto project = loadProject(app.arguments()[1]);
        if (project.size() != 1)
            return 2;
        const auto& s = project.front();
        const auto frames = bio::solvePulsatile(s.mesh,s.inlet,s.outlets,s.viscosity,s.density,s.pulse);
        const auto& f = frames.back();
        QJsonArray result{f.time, f.inletFlow, *std::max_element(f.shearMagnitude.begin(),f.shearMagnitude.end())};
        for (std::size_t j = 1; j < f.boundaryPressure.size(); ++j)
            result.append(f.boundaryPressure[j]);
        QFile output(app.arguments()[2]);
        const auto data = QJsonDocument(result).toJson(QJsonDocument::Compact);
        return output.open(QIODevice::WriteOnly) && output.write(data) == data.size() && output.flush() ? 0 : 3;
    }
    catch (const std::exception& error)
    {
        std::cerr << error.what();
        return 1;
    }
}
