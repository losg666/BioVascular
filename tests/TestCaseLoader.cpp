#include "CaseLoader.h"
#include "VesselMesh.h"
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QPluginLoader>
#include <QTemporaryDir>
#include <gtest/gtest.h>

static void writeInput(const QString& path, const QByteArray& contents)
{
    QFile file(path);
    ASSERT_TRUE(file.open(QIODevice::WriteOnly));
    ASSERT_EQ(file.write(contents),contents.size());
}

TEST(SimVascular, MapSurfaceIdsAndConvertCGS)
{
    QPluginLoader plugin(QCoreApplication::applicationDirPath()+"/loaders/SimVascular");
    auto* loader = qobject_cast<bio::CaseLoader*>(plugin.instance());
    ASSERT_TRUE(loader) << plugin.errorString().toStdString();
    QTemporaryDir folder;
    ASSERT_TRUE(folder.isValid());
    ASSERT_TRUE(QDir(folder.path()).mkdir("mesh"));
    const auto path = folder.filePath("case.json");
    QByteArray config = R"({
        "units":"cm","elements":{"points":4,"tet4":1,"tri3":4},
        "faces":{"10":"distal","2":"wall","7":"entry"},
        "solver_values":{"fluid.density":1.06,"fluid.viscosity":0.04,"general.time_step_size":0.001},
        "boundary_conditions":{
            "entry":{"type":"inflow","period_s":1,"time":[0,0.5,1],"flow_into_domain":[5,-1,5]},
            "distal":{"type":"RCR","Rp":500,"Rd":2500,"C":0.01,"Pd":20,
                      "units":"dyn s/cm^5, cm^5/dyn, dyn/cm^2"}
        }
    })";
    writeInput(path,config);
    writeInput(folder.filePath("mesh/mesh-complete.mesh.vtu"),R"(<VTKFile type="UnstructuredGrid" version="0.1" byte_order="LittleEndian">
<UnstructuredGrid><Piece NumberOfPoints="4" NumberOfCells="1">
<PointData><DataArray type="Int32" Name="GlobalNodeID" format="ascii">2 1 3 4</DataArray></PointData>
<CellData><DataArray type="Int32" Name="GlobalElementID" format="ascii">1</DataArray></CellData>
<Points><DataArray type="Float64" NumberOfComponents="3" format="ascii">1 0 0 0 0 0 0 1 0 0 0 1</DataArray></Points>
<Cells>
<DataArray type="Int32" Name="connectivity" format="ascii">0 1 2 3</DataArray>
<DataArray type="Int32" Name="offsets" format="ascii">4</DataArray>
<DataArray type="UInt8" Name="types" format="ascii">10</DataArray>
</Cells></Piece></UnstructuredGrid></VTKFile>)");
    writeInput(folder.filePath("mesh/mesh-complete.exterior.vtp"),R"(<VTKFile type="PolyData" version="0.1" byte_order="LittleEndian">
<PolyData><Piece NumberOfPoints="4" NumberOfVerts="0" NumberOfLines="0" NumberOfStrips="0" NumberOfPolys="4">
<PointData><DataArray type="Int32" Name="GlobalNodeID" format="ascii">1 2 3 4</DataArray></PointData>
<CellData>
<DataArray type="Int32" Name="GlobalElementID" format="ascii">1 1 1 1</DataArray>
<DataArray type="Int32" Name="ModelFaceID" format="ascii">7 10 2 2</DataArray>
</CellData>
<Points><DataArray type="Float64" NumberOfComponents="3" format="ascii">0 0 0 1 0 0 0 1 0 0 0 1</DataArray></Points>
<Polys>
<DataArray type="Int32" Name="connectivity" format="ascii">1 2 3 0 3 2 0 1 3 0 2 1</DataArray>
<DataArray type="Int32" Name="offsets" format="ascii">3 6 9 12</DataArray>
</Polys></Piece></PolyData></VTKFile>)");
    const auto data = loader->load(path);
    ASSERT_EQ(data.mesh.vessel.size(),1);
    EXPECT_EQ(data.mesh.vessel[0].faces,(std::array<int,4>{1,10,3,3}));
    EXPECT_GT(bio::signedVolume(data.mesh.tetrahedron(0)),0);
    EXPECT_DOUBLE_EQ(data.mesh.points[0].x(),0.01);
    EXPECT_DOUBLE_EQ(data.density,1060);
    EXPECT_DOUBLE_EQ(data.viscosity,0.004);
    EXPECT_DOUBLE_EQ(data.dt,0.001);
    EXPECT_DOUBLE_EQ(data.waveform.at(1).second,-1e-6);
    const auto outlet = data.boundaries.value(10);
    EXPECT_DOUBLE_EQ(outlet.rp,5e7);
    EXPECT_DOUBLE_EQ(outlet.rd,2.5e8);
    EXPECT_DOUBLE_EQ(outlet.compliance,1e-7);
    EXPECT_DOUBLE_EQ(outlet.pd,2);
    writeInput(path,QByteArray(config).replace("0,0.5,1","0,0,1"));
    EXPECT_THROW(loader->load(path),std::runtime_error);
    writeInput(path,QByteArray(config).replace("dyn s/cm^5","Pa s/m^3"));
    EXPECT_THROW(loader->load(path),std::runtime_error);
    writeInput(path,QByteArray(config).replace("10\":\"distal","11\":\"distal"));
    EXPECT_THROW(loader->load(path),std::runtime_error);
}

int main(int argc, char** argv)
{
    QCoreApplication app(argc,argv);
    testing::InitGoogleTest(&argc,argv);
    return RUN_ALL_TESTS();
}
