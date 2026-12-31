#pragma once
#include "MeshData.h"
#include <vtkSmartPointer.h>
#include <string>

class vtkPointSet;

namespace bio
{
struct VtkMesh
{
    vtkSmartPointer<vtkPointSet> data;
    MeshData volume;
    vtkSmartPointer<vtkPointSet> geometryGrid() const;
};

std::string readMesh(const std::string& path, VtkMesh& output);
vtkSmartPointer<vtkPointSet> makeGrid(const MeshData& mesh);
}
