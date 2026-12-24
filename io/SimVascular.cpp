#include "CaseLoader.h"
#include "VesselMesh.h"
#include <QFileInfo>
#include <QFile>
#include <QJsonDocument>
#include <QJsonArray>
#include <QJsonObject>
#include <vtkXMLUnstructuredGridReader.h>
#include <vtkXMLPolyDataReader.h>
#include <vtkUnstructuredGrid.h>
#include <vtkPolyData.h>
#include <vtkPointData.h>
#include <vtkCellData.h>
#include <algorithm>
#include <stdexcept>

namespace bio
{
static double number(const QJsonObject& object, const char* key)
{
    if (!object[key].isDouble())
        throw std::runtime_error(std::string("Missing or invalid ") + key);
    return object[key].toDouble();
}

static void readSettings(const QJsonObject& root, VascularCase& data)
{
    const auto solver = root["solver_values"].toObject();
    if (root["units"].toString() != "cm" || solver["mesh.scale_factor"].toDouble(1) != 1 ||
        solver["bc.rcr_initial_pressure"].toDouble() != 0)
        throw std::runtime_error("Expected cm/CGS, unit mesh scale and zero initial RCR pressure");
    data.density = number(solver,"fluid.density") * 1000;
    data.viscosity = number(solver,"fluid.viscosity") * 0.1;
    data.dt = number(solver,"general.time_step_size");
    if (!(data.density > 0 && data.viscosity > 0 && data.dt > 0))
        throw std::runtime_error("Invalid fluid settings");

    const auto faces = root["faces"].toObject();
    auto conditions = root["boundary_conditions"].toObject();
    for (auto it = faces.begin(); it != faces.end(); ++it)
    {
        int id = it.key().toInt();
        if (id <= 0 || data.boundaries.contains(id) || it.value().toString().isEmpty())
            throw std::runtime_error("Invalid face ID or name");
        data.boundaries[id].name = it.value().toString();
    }
    // Assign solver tags in numeric face order, independent of JSON key order.
    int outlet = 10;
    bool wall = false;
    for (auto& face : data.boundaries)
    {
        const auto value = conditions.take(face.name);
        const auto bc = value.toObject();
        const auto type = bc["type"].toString();
        if (type == "inflow" && data.waveform.empty())
        {
            face.tag = 1;
            const auto t = bc["time"].toArray(), q = bc["flow_into_domain"].toArray();
            if (t.size() < 2 || t.size() != q.size() || t.first().toDouble(-1) != 0)
                throw std::runtime_error("Invalid inflow samples");
            for (int i = 0; i < t.size(); ++i)
            {
                if (!t[i].isDouble() || !q[i].isDouble() || (i && t[i].toDouble() <= t[i-1].toDouble()))
                    throw std::runtime_error("Invalid inflow time or value");
                data.waveform.emplace_back(t[i].toDouble(), q[i].toDouble()*1e-6);
            }
            if (std::abs(data.waveform.back().second-data.waveform.front().second) > 1e-14 ||
                std::abs(data.waveform.back().first-number(bc,"period_s")) > 1e-8)
                throw std::runtime_error("Inflow period mismatch");
            data.waveform.back().second = data.waveform.front().second;
        }
        else if (type == "RCR")
        {
            if (bc["units"].toString() != "dyn s/cm^5, cm^5/dyn, dyn/cm^2")
                throw std::runtime_error("Unsupported RCR units");
            face.tag = outlet++;
            face.rp = number(bc,"Rp")*1e5;
            face.rd = number(bc,"Rd")*1e5;
            face.compliance = number(bc,"C")*1e-5;
            face.pd = number(bc,"Pd")*0.1;
            if (face.rp < 0 || face.rd <= 0 || face.compliance <= 0)
                throw std::runtime_error("Invalid RCR parameters");
        }
        else if (value.isUndefined() && face.name.startsWith("wall", Qt::CaseInsensitive))
        {
            wall = true;
            face.tag = 3;
        }
        else
            throw std::runtime_error(("Unsupported boundary: "+face.name).toStdString());
    }
    if (!conditions.isEmpty() || !wall || outlet == 10 || data.waveform.empty())
        throw std::runtime_error("Expected one inlet, RCR outlets and wall");
}

// Both files use the same 1-based global IDs. Map permutations without a
// per-tetrahedron hash table, and verify each surface triangle against its owner.
static std::vector<int> indexById(vtkDataArray* ids, int count)
{
    if (!ids || ids->GetNumberOfTuples() != count || ids->GetNumberOfComponents() != 1)
        throw std::runtime_error("Missing global IDs");
    std::vector<int> index(count+1,-1);
    for (int i = 0; i < count; ++i)
    {
        double id = ids->GetTuple1(i);
        if (!(id >= 1 && id <= count) || id != int(id) || index[int(id)] >= 0)
            throw std::runtime_error("Expected unique consecutive global IDs");
        index[int(id)] = i;
    }
    return index;
}

static int surfaceId(vtkDataArray* array, vtkIdType i, int limit)
{
    if (i < 0 || i >= array->GetNumberOfTuples() || array->GetNumberOfComponents() != 1)
        throw std::runtime_error("Missing surface ID");
    const double value = array->GetTuple1(i);
    if (!(value >= 1 && value <= limit) || value != int(value))
        throw std::runtime_error("Invalid surface ID");
    return int(value);
}

class SimVascular final : public QObject, public CaseLoader
{
    Q_OBJECT
    Q_PLUGIN_METADATA(IID CaseLoader_iid)
    Q_INTERFACES(bio::CaseLoader)
public:
    VascularCase load(const QString& path) const override
    {
        QFile file(path);
        if (!file.open(QIODevice::ReadOnly))
            throw std::runtime_error(file.errorString().toStdString());
        const auto root = QJsonDocument::fromJson(file.readAll()).object();
        VascularCase data;
        readSettings(root,data);
        const auto prefix = QFileInfo(path).absolutePath()+"/mesh/mesh-complete.";
        vtkNew<vtkXMLUnstructuredGridReader> volume;
        volume->SetFileName((prefix+"mesh.vtu").toUtf8().constData());
        volume->Update();
        auto* grid = volume->GetOutput();
        auto& mesh = data.mesh;
        const auto counts = root["elements"].toObject();
        const int n = counts["points"].toInt(), m = counts["tet4"].toInt();
        if (n <= 0 || m <= 0 || n != grid->GetNumberOfPoints() || m != grid->GetNumberOfCells())
            throw std::runtime_error("Volume mesh missing or inconsistent with case.json");
        auto nodes = indexById(grid->GetPointData()->GetArray("GlobalNodeID"),n);
        auto cells = indexById(grid->GetCellData()->GetArray("GlobalElementID"),m);
        mesh.points.resize(n);
        mesh.nodeIds.resize(n);
        for (int id = 1; id <= n; ++id)
        {
            auto& point = mesh.points[nodes[id]];
            grid->GetPoint(nodes[id],point.data());
            point *= 0.01;
            mesh.nodeIds[nodes[id]] = id;
        }
        mesh.cells.resize(m);
        mesh.cellIds.resize(m);
        mesh.vessel.assign(m,VesselCell{1,{}});
        vtkIdType size;
        const vtkIdType* ids;
        for (int id = 1; id <= m; ++id)
        {
            int i = cells[id];
            grid->GetCellPoints(i,size,ids);
            if (size != 4 || grid->GetCellType(i) != VTK_TETRA)
                throw std::runtime_error("Expected linear tetrahedra");
            auto& cell = mesh.cells[i];
            std::copy_n(ids,4,cell.begin());
            mesh.cellIds[i] = id;
            double det = jacobianDeterminant(mesh.tetrahedron(i));
            if (!std::isfinite(det) || det == 0)
                throw std::runtime_error("Degenerate tetrahedron");
            if (det < 0)
                std::swap(cell[0],cell[1]);
        }
        vtkNew<vtkXMLPolyDataReader> surface;
        surface->SetFileName((prefix+"exterior.vtp").toUtf8().constData());
        surface->Update();
        auto* skin = surface->GetOutput();
        auto* faceIds = skin->GetCellData()->GetArray("ModelFaceID");
        auto* owners = skin->GetCellData()->GetArray("GlobalElementID");
        auto* points = skin->GetPointData()->GetArray("GlobalNodeID");
        if (!faceIds || !owners || !points || skin->GetNumberOfCells() != counts["tri3"].toInt())
            throw std::runtime_error("Invalid exterior mesh or missing boundary IDs");
        for (vtkIdType i = 0; i < skin->GetNumberOfCells(); ++i)
        {
            skin->GetCellPoints(i,size,ids);
            auto face = data.boundaries.find(surfaceId(faceIds,i,INT_MAX));
            if (size != 3 || face == data.boundaries.end())
                throw std::runtime_error("Unknown boundary triangle");
            Face triangle;
            for (int k = 0; k < 3; ++k)
                triangle[k] = nodes[surfaceId(points,ids[k],n)];
            const auto oriented = triangle;
            std::sort(triangle.begin(),triangle.end());
            int cell = cells[surfaceId(owners,i,m)];
            auto& tags = mesh.vessel.at(cell).faces;
            int j = 0;
            while (j < 4 && oppositeFace(mesh.cells[cell],j) != triangle)
                ++j;
            if (j == 4 || tags[j])
                throw std::runtime_error("Mismatched or duplicate boundary triangle");
            tags[j] = face->tag;
            face->triangles.push_back(oriented);
        }
        for (const auto& face : data.boundaries)
            if (face.triangles.empty())
                throw std::runtime_error("Empty boundary");
        return data;
    }
};
}
#include "SimVascular.moc"
