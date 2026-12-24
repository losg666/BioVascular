#pragma once
#include "../app/QtCompat.h"
#include "MeshData.h"
#include <QMap>
#include <QtPlugin>

namespace bio
{
struct CaseBoundary
{
    QString name;
    int tag = 0; // BodySim inlet 1, wall 3, outlets 10+
    double rp = 0, rd = 0, compliance = 0, pd = 0;
    std::vector<std::array<std::size_t,3>> triangles;
};

struct VascularCase
{
    MeshData mesh; // SI, including coordinates in metres
    QMap<int, CaseBoundary> boundaries; // original ModelFaceID
    std::vector<std::pair<double,double>> waveform;
    double density = 0, viscosity = 0, dt = 0;
};

class CaseLoader
{
public:
    virtual ~CaseLoader() = default;
    virtual VascularCase load(const QString& path) const = 0;
};
}
#define CaseLoader_iid "org.biovascular.CaseLoader/1.0"
Q_DECLARE_INTERFACE(bio::CaseLoader, CaseLoader_iid)
