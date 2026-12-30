#include "PulseProject.h"
#include "MeshValidation.h"
#include "VesselMesh.h"
#include <QCoreApplication>
#include <QDataStream>
#include <QFile>
#include <QProcess>
#include <QSaveFile>
#include <QTemporaryDir>
#include <QJsonDocument>
#include <QJsonArray>
#include <map>

namespace
{
// One field order for both directions. Bound counts before allocating and
// store indices in fixed-width integers independently of the host ABI.
struct Archive
{
    QDataStream stream;
    bool reading;

    Archive(QIODevice& device, bool read) : stream(&device), reading(read)
    {
        stream.setVersion(QDataStream::Qt_5_12);
    }

    void require(bool ok)
    {
        if (!ok || stream.status() != QDataStream::Ok)
            throw std::runtime_error("Invalid or incomplete pulse project");
    }

    template<class T> void value(T& x)
    {
        if (reading)
            stream >> x;
        else
            stream << x;
        if constexpr (std::is_same_v<T,double>)
            require(std::isfinite(x));
    }

    int count(std::size_t size, int limit, int bytes = 1)
    {
        int n = int(size);
        value(n);
        require(n >= 0 && n <= limit && (!reading || qint64(n)*bytes <= stream.device()->bytesAvailable()));
        return n;
    }

    void text(QString& s)
    {
        auto data = s.toUtf8();
        const int n = count(data.size(), 65536);
        if (reading)
        {
            data.resize(n);
            require(stream.readRawData(data.data(), n) == n);
            s = QString::fromUtf8(data);
        }
        else
            require(stream.writeRawData(data.constData(),n) == n);
    }

    template<class T> bool present(std::optional<T>& item)
    {
        bool enabled = item.has_value();
        value(enabled);
        if (reading && enabled)
            item.emplace();
        return enabled;
    }

    void mesh(bio::MeshData& m)
    {
        const int nodes = count(m.points.size(), 10000000, 32);
        const int cells = count(m.cells.size(), 50000000, 24);
        bool branch = !m.branchPorts.empty(), tagged = !m.vessel.empty();
        value(branch);
        value(tagged);
        require(!(branch && tagged));
        if (reading)
        {
            m.points.resize(nodes);
            m.nodeIds.resize(nodes);
            m.cells.resize(cells);
            m.cellIds.resize(cells);
            if (branch) m.branchPorts.resize(nodes);
            if (tagged) m.vessel.resize(cells);
        }
        require(m.nodeIds.size() == nodes && m.cellIds.size() == cells &&
                (!branch || m.branchPorts.size() == nodes) && (!tagged || m.vessel.size() == cells));
        for (int i = 0; i < nodes; ++i)
        {
            value(m.nodeIds[i]);
            for (int d = 0; d < 3; ++d)
                value(m.points[i][d]);
            if (branch)
            {
                quint8 port = quint8(m.branchPorts[i]);
                value(port);
                require(port <= 3);
                if (reading) m.branchPorts[i] = bio::BranchPort(port);
            }
        }
        for (int i = 0; i < cells; ++i)
        {
            value(m.cellIds[i]);
            for (auto& index : m.cells[i])
            {
                quint32 id = quint32(index);
                value(id);
                require(id < nodes);
                if (reading) index = id;
            }
            if (tagged)
            {
                value(m.vessel[i].region);
                for (auto& face : m.vessel[i].faces)
                    value(face);
            }
        }
        if (reading && (nodes || cells))
            require(bio::validateMesh(m).empty() && (!tagged || bio::validateVessel(m).empty()));
    }

    void scenario(PulseCase& s)
    {
        text(s.name);
        mesh(s.mesh);
        require(!s.name.trimmed().isEmpty() && !s.mesh.points.empty());
        value(s.inlet);
        value(s.viscosity);
        value(s.density);
        auto& out = s.outlets.values;
        out.resize(count(out.size(),65536,8));
        require(!out.empty());
        for (double& p : out) value(p);
        auto& p = s.pulse;
        value(p.heartRate);
        value(p.amplitude);
        value(p.maxStep);
        value(p.cycles);
        value(p.saveEvery);
        value(p.prescribeFlow);
        p.waveform.resize(count(p.waveform.size(),1000000,16));
        for (auto& [t,y] : p.waveform)
        {
            value(t);
            value(y);
        }
        p.rcr.resize(count(p.rcr.size(),65536));
        for (auto& r : p.rcr)
            if (present(r))
            {
                value(r->proximal);
                value(r->distal);
                value(r->compliance);
            }
        p.arteries.resize(count(p.arteries.size(),65536));
        for (auto& a : p.arteries)
            if (present(a))
            {
                value(a->length);
                value(a->radius);
                value(a->speed);
                value(a->cells);
            }
        if (present(p.blood))
        {
            value(p.blood->zeroViscosity);
            value(p.blood->timeConstant);
            value(p.blood->exponent);
            value(p.blood->shape);
        }
        if (present(p.wall))
        {
            auto& w = *p.wall;
            value(w.radius);
            value(w.young);
            value(w.poisson);
            value(w.density);
            value(w.relaxation);
            value(w.tolerance);
            value(w.maxIterations);
            value(w.hyperelastic);
            value(w.referencePressure);
            mesh(w.reference);
            require(w.reference.points.empty() || (w.reference.cells == s.mesh.cells &&
                    w.reference.points.size() == s.mesh.points.size()));
        }
        text(s.error);
        s.result.resize(count(s.result.size(),65539,8));
        require(s.result.empty() || s.result.size() >= 4);
        for (double& x : s.result) value(x);
        require(true);
    }
};
}

void saveProject(const QString& path, const PulseProject& project)
{
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly))
        throw std::runtime_error(file.errorString().toStdString());
    Archive archive(file,false);
    archive.stream << quint32(0x42565031) << quint32(1);
    archive.count(project.size(),1024);
    for (auto& item : project)
    {
        auto copy = item;
        archive.scenario(copy);
    }
    if (!file.commit())
        throw std::runtime_error(file.errorString().toStdString());
}

PulseProject loadProject(const QString& path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        throw std::runtime_error(file.errorString().toStdString());
    Archive archive(file,true);
    quint32 magic = 0, version = 0;
    archive.stream >> magic >> version;
    if (magic != 0x42565031 || version != 1)
        throw std::runtime_error("Unsupported pulse project version");
    PulseProject project(archive.count(0,1024));
    for (auto& item : project)
        archive.scenario(item);
    archive.require(file.atEnd());
    return project;
}

void runProject(PulseProject& project, int parallelism, bio::SolveProgress& progress)
{
    QTemporaryDir dir;
    if (!dir.isValid() || parallelism < 1 || parallelism > 32)
        throw std::runtime_error("Invalid batch settings or temporary directory");
    const QString worker = QCoreApplication::applicationDirPath()+"/PulseWorker"
#ifdef Q_OS_WIN
        ".exe"
#endif
        ;
    // Only this thread owns the child processes. A failed worker never
    // advances another scenario or reuses its output.
    std::map<int,QProcess> running;
    int next = 0;
    while (next < int(project.size()) || !running.empty())
    {
        if (progress.cancelled)
        {
            for (auto& [index,process] : running)
            {
                process.kill();
                process.waitForFinished();
                project[index].error = "Cancelled";
            }
            return;
        }
        while (next < int(project.size()) && int(running.size()) < parallelism)
        {
            const int index = next++;
            auto& item = project[index];
            item.result.clear();
            item.error.clear();
            const auto path = dir.filePath(QString::number(index));
            try
            {
                saveProject(path, {item});
                auto& process = running[index];
                process.setStandardOutputFile(QProcess::nullDevice());
                process.start(worker, QStringList{path,path+".json"});
                if (!process.waitForStarted())
                    throw std::runtime_error(process.errorString().toStdString());
            }
            catch (const std::exception& e)
            {
                running.erase(index);
                item.error = QString::fromUtf8(e.what());
                ++progress.timeStep;
            }
        }
        for (auto it = running.begin(); it != running.end(); )
        {
            auto& process = it->second;
            if (process.state() != QProcess::NotRunning && !process.waitForFinished(20)
                && process.state() != QProcess::NotRunning)
            {
                ++it;
                continue;
            }
            auto& item = project[it->first];
            QFile output(dir.filePath(QString::number(it->first)+".json"));
            if (process.exitStatus() == QProcess::NormalExit && process.exitCode() == 0 &&
                output.open(QIODevice::ReadOnly))
            {
                const auto values = QJsonDocument::fromJson(output.readAll()).array();
                for (const auto& v : values)
                    if (v.isDouble()) item.result.push_back(v.toDouble());
                if (item.result.size() != values.size() || item.result.size() < 4)
                    item.result.clear();
            }
            if (item.result.empty())
            {
                item.error = QString::fromUtf8(process.readAllStandardError().left(2048)).trimmed();
                if (item.error.isEmpty()) item.error = "Pulse worker failed";
            }
            QFile::remove(dir.filePath(QString::number(it->first)));
            it = running.erase(it);
            ++progress.timeStep;
        }
    }
}
