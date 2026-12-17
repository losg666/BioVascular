#include "VtkMesh.h"
#include "MeshValidation.h"

#include <vtkCellData.h>
#include <vtkCommand.h>
#include <vtkDataArray.h>
#include <vtkIdList.h>
#include <vtkPointData.h>
#include <vtkPolyData.h>
#include <vtkSTLReader.h>
#include <vtkTypeInt64Array.h>
#include <vtkUnstructuredGrid.h>
#include <vtkXMLPolyDataReader.h>
#include <vtkXMLUnstructuredGridReader.h>

#include <algorithm>
#include <cctype>
#include <filesystem>

namespace bio
{
namespace
{
struct ReadError
{
    std::string message;
    void onError(vtkObject*, unsigned long, void* text)
    {
        message = text ? static_cast<const char*>(text) : "VTK read failed";
    }
};

bool readIds(vtkDataSetAttributes* attributes, const char* name, vtkIdType count,
             std::vector<std::int64_t>& ids)
{
    auto* array = attributes->GetGlobalIds();
    if (!array)
        array = attributes->GetArray(name);
    if (array && (array->GetNumberOfComponents() != 1 || array->GetNumberOfTuples() != count
        || array->GetDataType() == VTK_DOUBLE || array->GetDataType() == VTK_FLOAT))
        return false;

    ids.reserve(count);
    for (vtkIdType i = 0; i < count; ++i)
    {
        if (!array)
        {
            ids.push_back(i);
            continue;
        }
        // Avoid passing 64-bit IDs through double, which loses precision above 2^53.
        const auto value = array->GetVariantValue(i);
        bool valid = false;
        const auto id = value.ToLongLong(&valid);
        if (!valid || (id < 0 && value.ToString()[0] != '-'))
            return false;
        ids.push_back(id);
    }
    return true;
}

void setIds(vtkDataSetAttributes* attributes, const char* name, const std::vector<std::int64_t>& ids)
{
    vtkNew<vtkTypeInt64Array> array;
    array->SetName(name);
    for (auto id : ids)
        array->InsertNextValue(id);
    attributes->SetGlobalIds(array);
}
}

std::string readMesh(const std::string& path, VtkMesh& output)
{
    std::string ext = std::filesystem::u8path(path).extension().string();
    std::transform(ext.begin(), ext.end(), ext.begin(), ::tolower);
    ReadError error;
    vtkSmartPointer<vtkAlgorithm> reader;
    if (ext == ".vtu")
    {
        vtkNew<vtkXMLUnstructuredGridReader> xml;
        xml->SetFileName(path.c_str());
        reader = xml;
    }
    else if (ext == ".vtp")
    {
        vtkNew<vtkXMLPolyDataReader> xml;
        xml->SetFileName(path.c_str());
        reader = xml;
    }
    else if (ext == ".stl")
    {
        vtkNew<vtkSTLReader> stl;
        stl->SetFileName(path.c_str());
        reader = stl;
    }
    else
        return "Expected a VTU, VTP or STL file";

    reader->AddObserver(vtkCommand::ErrorEvent, &error, &ReadError::onError);
    reader->Update();
    if (!error.message.empty())
        return error.message;

    VtkMesh candidate;
    auto* data = vtkPointSet::SafeDownCast(reader->GetOutputDataObject(0));
    if (!data || reader->GetErrorCode() || !data->GetNumberOfPoints() || !data->GetNumberOfCells())
        return "Could not read a nonempty mesh";
    candidate.data = data;
    auto& mesh = candidate.volume;
    const bool volume = ext == ".vtu";
    if (volume)
    {
        if (!readIds(data->GetPointData(), "GlobalNodeID", data->GetNumberOfPoints(), mesh.nodeIds)
            || !readIds(data->GetCellData(), "GlobalElementID", data->GetNumberOfCells(), mesh.cellIds))
            return "Expected one integer ID per node and cell";
        mesh.points.resize(data->GetNumberOfPoints());
        mesh.cells.reserve(data->GetNumberOfCells());
    }

    for (vtkIdType i = 0; i < data->GetNumberOfPoints(); ++i)
    {
        Eigen::Vector3d point;
        data->GetPoint(i, point.data());
        if (!point.allFinite())
            return "Non-finite point at index " + std::to_string(i);
        if (volume)
            mesh.points[i] = point;
    }

    vtkNew<vtkIdList> nodes;
    for (vtkIdType i = 0; i < data->GetNumberOfCells(); ++i)
    {
        data->GetCellPoints(i, nodes);
        if (volume && (data->GetCellType(i) != VTK_TETRA || nodes->GetNumberOfIds() != 4))
            return "Expected a linear tetrahedron at cell " + std::to_string(mesh.cellIds[i]);
        for (vtkIdType j = 0; j < nodes->GetNumberOfIds(); ++j)
        {
            if (nodes->GetId(j) < 0 || nodes->GetId(j) >= data->GetNumberOfPoints())
                return "Invalid connectivity at cell index " + std::to_string(i);
        }
        if (volume)
        {
            TetCell cell;
            std::copy_n(nodes->GetPointer(0), 4, cell.begin());
            mesh.cells.push_back(cell);
        }
    }

    if (volume)
    {
        const auto problem = validateMesh(mesh);
        if (!problem.empty())
            return problem;
    }
    output = std::move(candidate);
    return {};
}

vtkSmartPointer<vtkPointSet> makeGrid(const MeshData& mesh)
{
    vtkNew<vtkPoints> points;
    points->SetDataTypeToDouble();
    for (const auto& point : mesh.points)
        points->InsertNextPoint(point.data());
    vtkNew<vtkUnstructuredGrid> grid;
    grid->SetPoints(points);
    grid->Allocate(mesh.cells.size());
    for (const auto& cell : mesh.cells)
    {
        vtkIdType ids[4];
        std::copy(cell.begin(), cell.end(), ids);
        grid->InsertNextCell(VTK_TETRA, 4, ids);
    }
    setIds(grid->GetPointData(), "GlobalNodeID", mesh.nodeIds);
    setIds(grid->GetCellData(), "GlobalElementID", mesh.cellIds);
    return grid;
}
}
