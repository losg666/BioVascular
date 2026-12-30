#include "PulseProject.h"
#include "TubeSample.h"
#include <QCoreApplication>
#include <QTemporaryDir>
#include <QFile>
#include <gtest/gtest.h>

TEST(Project, RestoreAndCompareWorkers)
{
    QTemporaryDir dir;
    const auto path = dir.filePath("test.bvp");
    PulseCase a{"A",bio::makeHollowTube(1,0.2),2,1,1,1};
    a.pulse = {60,0.1,0.25,1,1};
    a.pulse.rcr[0] = bio::Windkessel{1,2,0.125};
    a.pulse.arteries = {bio::Artery{4,1,4,4}};
    a.mesh.nodeIds.back() = 9007199254740993LL;
    auto b = a;
    b.name = "B";
    b.inlet = 2.5;
    saveProject(path,{a,b});
    auto serial = loadProject(path);
    ASSERT_EQ(serial.size(),2);
    EXPECT_EQ(serial[0].mesh.nodeIds,a.mesh.nodeIds);
    EXPECT_EQ(serial[0].mesh.cells,a.mesh.cells);
    EXPECT_EQ(serial[0].pulse.arteries.at(0)->cells,4);
    bio::SolveProgress first,second;
    runProject(serial,1,first);
    ASSERT_EQ(serial[0].result.size(),4) << serial[0].error.toStdString();
    ASSERT_EQ(serial[1].result.size(),4) << serial[1].error.toStdString();
    EXPECT_GT(serial[1].result[1],serial[0].result[1]);
    auto parallel = loadProject(path);
    parallel.push_back(a);
    parallel[2].viscosity = -1;
    runProject(parallel,2,second);
    EXPECT_EQ(second.timeStep.load(),3);
    EXPECT_EQ(serial[0].result,parallel[0].result);
    EXPECT_EQ(serial[1].result,parallel[1].result);
    EXPECT_FALSE(parallel[2].error.isEmpty());
    saveProject(path,parallel);
    EXPECT_EQ(loadProject(path)[1].result,serial[1].result);
    QFile file(path);
    ASSERT_TRUE(file.open(QIODevice::ReadWrite));
    ASSERT_TRUE(file.seek(7));
    file.putChar(2);
    file.close();
    EXPECT_THROW(loadProject(path),std::runtime_error);
    saveProject(path,serial);
    ASSERT_TRUE(file.resize(file.size()-2));
    EXPECT_THROW(loadProject(path),std::runtime_error);
}

int main(int argc, char** argv)
{
    QCoreApplication app(argc,argv);
    testing::InitGoogleTest(&argc,argv);
    return RUN_ALL_TESTS();
}
