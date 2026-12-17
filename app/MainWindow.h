#pragma once

#include "QtCompat.h"

#include "VtkMesh.h"
#include "MeshQuality.h"
#include "QualityHistogram.h"
#include "CageView.h"
#include <QMainWindow>
#include <vtkNew.h>

class QDoubleSpinBox;
class QLabel;
class QTableWidget;
class vtkActor;
class vtkDataSetMapper;
class vtkRenderer;
class vtkGenericOpenGLRenderWindow;

class MainWindow : public QMainWindow
{
public:
    MainWindow();
    ~MainWindow() override;
    void loadSample();
    void loadFile(const QString& path);

private:
    void openFile();
    void exportMesh();
    void installMesh(bio::VtkMesh mesh, const QString& name);
    void refreshMesh();
    void filterCells();
    void locateCell();
    void resetView();
    void applyReduction();
    void swapEdit();
    void toggleCage(bool enabled);
    void previewCage();
    void finishCage();
    void commitPoints(bio::Positions points);

    bio::VtkMesh current;
    std::vector<Eigen::Vector3d> previousPoints;
    std::vector<bio::CellQuality> quality;
    vtkNew<vtkGenericOpenGLRenderWindow> renderWindow;
    vtkNew<vtkRenderer> renderer;
    vtkNew<vtkDataSetMapper> mapper;
    vtkNew<vtkActor> model;
    vtkNew<vtkActor> highlight;
    CageView cageView;
    bio::FfdCage cage;
    bio::ControlPlane controls;

    QAction* editCage;
    class QPushButton* apply;
    QAction* save;
    QAction* undo;
    QAction* redo;
    QWidget* tools;
    QLabel* summary;
    QualityHistogram* histogram;
    QualityHistogram::Bins originalBins{};
    double originalVolume = 0;
    QLabel* count;
    QTableWidget* table;
    QDoubleSpinBox* threshold;
    QDoubleSpinBox* start;
    QDoubleSpinBox* end;
    QDoubleSpinBox* reduction;
    QDoubleSpinBox* limit;
};
