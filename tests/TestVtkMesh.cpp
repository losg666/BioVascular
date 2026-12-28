#include "VtkMesh.h"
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
