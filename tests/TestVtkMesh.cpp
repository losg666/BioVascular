#include "VtkMesh.h"
#include "TubeSample.h"
#include <gtest/gtest.h>
#include <vtkPointSet.h>
#include <vtkUnstructuredGrid.h>
#include <vtkXMLUnstructuredGridWriter.h>
#include <vtkXMLPolyDataWriter.h>
#include <vtkPolyData.h>
#include <vtkSTLWriter.h>
#include <filesystem>

namespace
{
class MeshIO : public testing::Test
{
protected:
    void TearDown() override
    {
        std::filesystem::remove("roundtrip.vtu");
        std::filesystem::remove("triangle.vtp");
        std::filesystem::remove("triangle.stl");
    }
};

TEST_F(MeshIO, RoundTrip)
{
    auto input = bio::makeTubeSample();
    input.nodeIds[0] = 9007199254740993LL;
    input.cellIds[0] = 9007199254740995LL;
    auto grid = bio::makeGrid(input);
    vtkNew<vtkXMLUnstructuredGridWriter> writer;
    writer->SetInputData(grid);
    writer->SetFileName("roundtrip.vtu");
    ASSERT_TRUE(writer->Write());
    bio::VtkMesh output;
    ASSERT_EQ(bio::readMesh("roundtrip.vtu", output), "");
    EXPECT_EQ(output.volume.points, input.points);
    EXPECT_EQ(output.volume.cells, input.cells);
    EXPECT_EQ(output.volume.nodeIds, input.nodeIds);
    EXPECT_EQ(output.volume.cellIds, input.cellIds);
}

TEST_F(MeshIO, RejectNonTetsWithoutReplacingPreviousMesh)
{
    vtkNew<vtkUnstructuredGrid> grid;
    vtkNew<vtkPoints> points;
    points->InsertNextPoint(0,0,0);
    grid->SetPoints(points);
    grid->Allocate(1);
    const vtkIdType index = 0;
    grid->InsertNextCell(VTK_VERTEX, 1, &index);
    vtkNew<vtkXMLUnstructuredGridWriter> writer;
    writer->SetInputData(grid);
    writer->SetFileName("roundtrip.vtu");
    ASSERT_TRUE(writer->Write());
    bio::VtkMesh output;
    output.volume = bio::makeTubeSample();
    EXPECT_FALSE(bio::readMesh("roundtrip.vtu", output).empty());
    EXPECT_EQ(output.volume.cells.size(), 768);
}

TEST_F(MeshIO, SurfacesHaveNoVolume)
{
    vtkNew<vtkPolyData> surface;
    vtkNew<vtkPoints> points;
    points->InsertNextPoint(0,0,0);
    points->InsertNextPoint(1,0,0);
    points->InsertNextPoint(0,1,0);
    surface->SetPoints(points);
    vtkNew<vtkCellArray> faces;
    const vtkIdType ids[] = {0,1,2};
    faces->InsertNextCell(3, ids);
    surface->SetPolys(faces);
    vtkNew<vtkXMLPolyDataWriter> xml;
    xml->SetInputData(surface);
    xml->SetFileName("triangle.vtp");
    ASSERT_TRUE(xml->Write());
    vtkNew<vtkSTLWriter> stl;
    stl->SetInputData(surface);
    stl->SetFileName("triangle.stl");
    ASSERT_TRUE(stl->Write());
    bio::VtkMesh output;
    output.volume = bio::makeTubeSample();
    for (const auto* path : {"triangle.vtp", "triangle.stl"})
    {
        ASSERT_EQ(bio::readMesh(path, output), "");
        EXPECT_TRUE(output.volume.cells.empty());
        EXPECT_EQ(output.data->GetNumberOfPoints(), 3);
        EXPECT_EQ(output.data->GetNumberOfCells(), 1);
    }
}
}
