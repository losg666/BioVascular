#include "VtkMesh.h"
#include "ThinVolume.h"
#include <vtkCellData.h>
#include <vtkPointData.h>
#include <vtkDoubleArray.h>
#include <vtkDataArray.h>
#include "VesselMesh.h"
#ifdef BIOVASCULAR_BUILD_MFEM
#include "TubeCoupling.h"
#endif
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

const auto examples = std::filesystem::path(__FILE__).parent_path().parent_path() / "docs/pressure";

TEST_F(MeshIO, TaggedDomains)
{
    bio::VtkMesh input, output;
    ASSERT_EQ(bio::readMesh((examples/"coupled10.vtu").string(), input), "");
    auto& mesh = input.volume;
    ASSERT_TRUE(bio::hasSolid(mesh));
    EXPECT_EQ(bio::outletTags(mesh), (std::vector<int>{10,42,700}));
    EXPECT_NEAR(bio::inletRadius(mesh), std::sqrt(2.25/3.141592653589793), 1e-12);
    mesh.nodeIds[0] = 9007199254740993LL;
    vtkNew<vtkXMLUnstructuredGridWriter> writer;
    writer->SetFileName("roundtrip.vtu");
    writer->SetInputData(bio::makeGrid(mesh));
    ASSERT_TRUE(writer->Write());
    ASSERT_EQ(bio::readMesh("roundtrip.vtu", output), "");
    EXPECT_EQ(output.volume.vessel, mesh.vessel);
    EXPECT_EQ(output.volume.nodeIds, mesh.nodeIds);
    for (int tag : {1,2,4,10})
    {
        auto bad = mesh;
        for (auto& cell : bad.vessel)
            for (auto& face : cell.faces)
                if (face == tag)
                    face = tag == 4 ? 0 : -1;
        EXPECT_FALSE(bio::validateVessel(bad).empty());
    }
    mesh.vessel[0].region = 9;
    writer->SetInputData(bio::makeGrid(mesh));
    ASSERT_TRUE(writer->Write());
    EXPECT_FALSE(bio::readMesh("roundtrip.vtu", output).empty());
    EXPECT_NE(output.volume.vessel[0].region, 9);
}

#ifdef BIOVASCULAR_BUILD_MFEM
TEST_F(MeshIO, SeparateOutlets)
{
    bio::VtkMesh input;
    ASSERT_EQ(bio::readMesh((examples/"triple10.vtu").string(), input), "");
    auto& mesh = input.volume;
    const auto flow = bio::solveStokes(mesh, 2, 1, 1);
    ASSERT_EQ(flow.sections.size(), 4);
    double total = 0;
    for (int j = 1; j <= 3; ++j)
    {
        EXPECT_GT(flow.sections[j].flow, 0);
        total += flow.sections[j].flow;
    }
    EXPECT_NEAR(total, flow.inletFlow, 1e-6*total);
    const bio::OutletPressures pressures(std::vector<double>{1, 1, 1.2});
    const auto changed = bio::solveStokes(mesh, 2, pressures, 1);
    EXPECT_EQ(changed.sections[3].tag, 700);
    EXPECT_LT(changed.sections[3].flow, flow.sections[3].flow);
    EXPECT_GT(changed.sections[1].flow, flow.sections[1].flow);
}

TEST_F(MeshIO, TaggedFlowAndCoupling)
{
    bio::VtkMesh input;
    ASSERT_EQ(bio::readMesh((examples/"fluid10.vtu").string(), input), "");
    auto& mesh = input.volume;
    const bio::OutletPressures pressures(std::vector<double>{1,1,1.1});
    const auto flow = bio::solveStokes(mesh, 2, pressures, 1);
    ASSERT_EQ(flow.sections.size(), 4);
    EXPECT_GT(flow.inletFlow, 0);
    EXPECT_NEAR(flow.inletFlow, flow.outletFlow, 1e-7);
    EXPECT_GT(flow.sections[1].flow, flow.sections[3].flow);
    EXPECT_EQ(flow.sections[3].tag, 700);
    EXPECT_THROW(bio::solveStokes(mesh, 2, {1,2}, 1), std::invalid_argument);
    bio::PulseSettings pulse{60, 0, 0.25, 2, 2};
    pulse.rcr.resize(3);
    pulse.rcr[2] = bio::Windkessel{1,2,0.2};
    const auto frames = bio::solvePulsatile(mesh, 2, 1, 1, 1, pulse);
    EXPECT_GT(frames.back().boundaryPressure[3], 1);
    EXPECT_NEAR(frames.back().inletFlow, frames.back().outletFlow, 1e-7);
    EXPECT_GT(frames.back().cycle.tawss[flow.wettedFaces[0][0]], 0);
    ASSERT_EQ(bio::readMesh((examples/"coupled10.vtu").string(), input), "");
    const auto coupled = bio::solveCoupledTube(mesh, mesh, bio::inletRadius(mesh), 1000, 0.3, 2, 1, 1, 1);
    EXPECT_GT(coupled.wall.peaks()[0], 0);
    EXPECT_LT(coupled.flow.residual, 1e-5);
    EXPECT_GT(coupled.flow.iterations, 1);
    EXPECT_EQ(coupled.wall.displacement.size(), mesh.points.size());
    EXPECT_EQ(coupled.flow.lumen.cells.size(), flow.lumen.cells.size());

    pulse.wall = bio::DynamicWall{bio::inletRadius(mesh), 10000, 0.3, 1};
    pulse.cycles = pulse.saveEvery = 1;
    const auto moving = bio::solvePulsatile(mesh, 2, 1, 1, 1, pulse);
    ASSERT_EQ(moving.size(), 4);
    double history = 0;
    for (const auto& frame : moving)
    {
        // RCR history must advance once per physical step, even after many wall trials.
        const double q = frame.sections[3].flow;
        history = (0.2/0.25 * history + q)/(0.2/0.25 + 0.5);
        EXPECT_NEAR(frame.boundaryPressure[3], 1 + history + q, 1e-10);
        EXPECT_LE(frame.wallResidual, pulse.wall->tolerance);
    }
    EXPECT_EQ(moving.back().cycle.tawss.size(), flow.lumen.points.size());
    ASSERT_EQ(bio::readMesh((examples/"fluid10.vtu").string(), input), "");
    EXPECT_THROW(bio::solvePulsatile(mesh, 2, 1, 1, 1, pulse), std::invalid_argument);
}
#endif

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

TEST_F(MeshIO, ThinSelectionGradingAndTags)
{
    vtkNew<vtkPolyData> patch;
    vtkNew<vtkPoints> p;
    p->InsertNextPoint(0,0,0);
    p->InsertNextPoint(1,0,0);
    p->InsertNextPoint(1,0,1);
    p->InsertNextPoint(0,0,1);
    patch->SetPoints(p);
    vtkNew<vtkCellArray> triangles;
    const vtkIdType a[]{0,1,2}, b[]{0,3,2}; // Deliberately inconsistent winding.
    triangles->InsertNextCell(3,a);
    triangles->InsertNextCell(3,b);
    patch->SetPolys(triangles);
    bio::ThinOptions settings;
    settings.layers = {3,2,false};
    settings.mode = bio::ThicknessMode::LinearZ;
    settings.endThickness = 0.4;
    settings.side = bio::OffsetSide::Both;
    const auto wall = bio::extrudeSurface(patch,settings);
    ASSERT_EQ(wall.mesh.volume.cells.size(),18);
    ASSERT_EQ(wall.mesh.volume.points.size(),16);
    EXPECT_NEAR(wall.mesh.volume.points[0].y(),0.1,1e-12);
    EXPECT_NEAR(wall.mesh.volume.points[1].y(),0.1-0.2/7,1e-12);
    EXPECT_NEAR(wall.mesh.volume.points[11].y(),-0.2,1e-12);
    double volume = 0;
    for (std::size_t i = 0; i < 18; ++i)
        volume += bio::signedVolume(wall.mesh.volume.tetrahedron(i));
    EXPECT_NEAR(volume,0.3,1e-12);
    vtkNew<vtkXMLUnstructuredGridWriter> writer;
    writer->SetInputData(wall.mesh.geometryGrid());
    writer->SetFileName("roundtrip.vtu");
    ASSERT_TRUE(writer->Write());
    bio::VtkMesh read;
    ASSERT_EQ(bio::readMesh("roundtrip.vtu",read),"");
    auto grid = read.geometryGrid();
    auto* tags = grid->GetCellData()->GetArray("ThinFaceTags");
    ASSERT_NE(tags,nullptr);
    int counts[4]{};
    for (int i = 0; i < 18; ++i)
        for (int j = 0; j < 4; ++j)
            ++counts[int(tags->GetComponent(i,j))];
    EXPECT_EQ(counts[1],2);
    EXPECT_EQ(counts[2],2);
    EXPECT_EQ(counts[3],24);
    settings.side = bio::OffsetSide::Inward;
    settings.selection = {0};
    settings.mode = bio::ThicknessMode::PointData;
    EXPECT_THROW(bio::extrudeSurface(patch,settings),std::invalid_argument);
    vtkNew<vtkDoubleArray> field;
    field->SetName("Thickness");
    for (double value : {0.1,0.2,0.3,0.4}) field->InsertNextValue(value);
    patch->GetPointData()->AddArray(field);
    settings.edgeLimit = 0.25;
    const auto part = bio::extrudeSurface(patch,settings);
    EXPECT_EQ(part.limited,1);
    EXPECT_EQ(part.mesh.volume.cells.size(),9);
    EXPECT_NEAR(part.mesh.volume.points[8].y(),0.25,1e-12);
    EXPECT_NEAR(part.mesh.volume.points[11].y(),0,1e-12);
    settings.selection = {0,0};
    EXPECT_THROW(bio::extrudeSurface(patch,settings),std::invalid_argument);
}

TEST_F(MeshIO, ThinClosedSurface)
{
    vtkNew<vtkPolyData> patch;
    vtkNew<vtkPoints> points;
    for (const auto& v : bio::Positions{{1,1,1},{1,-1,-1},{-1,1,-1},{-1,-1,1}})
        points->InsertNextPoint(v.data());
    vtkNew<vtkCellArray> triangles;
    const vtkIdType faces[][3] = {{0,1,2},{0,1,3},{0,2,3},{1,2,3}};
    for (const auto& face : faces) triangles->InsertNextCell(3,face);
    patch->SetPoints(points);
    patch->SetPolys(triangles);
    bio::ThinOptions settings;
    const auto wall = bio::extrudeSurface(patch,settings);
    for (int i = 0; i < 4; ++i)
        EXPECT_NEAR(wall.mesh.volume.points[3*i+2].norm(),std::sqrt(3.)+0.2,1e-12);
    settings.side = bio::OffsetSide::Inward;
    settings.thickness = 2;
    EXPECT_THROW(bio::extrudeSurface(patch,settings),std::invalid_argument);
}

TEST_F(MeshIO, ThinCollision)
{
    vtkNew<vtkPolyData> patch;
    vtkNew<vtkPoints> points;
    vtkNew<vtkCellArray> triangles;
    for (int i = 0; i < 2; ++i)
    {
        points->InsertNextPoint(0,0,0.15*i);
        points->InsertNextPoint(1,0,0.15*i);
        points->InsertNextPoint(0,1,0.15*i);
        const vtkIdType face[]{3*i,3*i+1,3*i+2};
        triangles->InsertNextCell(3,face);
    }
    patch->SetPoints(points);
    patch->SetPolys(triangles);
    EXPECT_THROW(bio::extrudeSurface(patch,{}),std::invalid_argument);
    bio::ThinOptions settings;
    settings.thickness = 0.1;
    EXPECT_NO_THROW(bio::extrudeSurface(patch,settings));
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
        auto wall = bio::extrudeSurface(vtkPolyData::SafeDownCast(output.data), {});
        EXPECT_EQ(wall.mesh.volume.cells.size(), 6);
        EXPECT_GT(wall.minJacobian, 0);
    }
}
}
