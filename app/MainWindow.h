#pragma once

#include "QtCompat.h"
#include <QCoreApplication>
#ifdef BIOVASCULAR_BUILD_MFEM
class SolidPages;
class QTabWidget;
#endif

#include "VtkMesh.h"
#include "MeshQuality.h"
#include "QualityHistogram.h"
#include "CageView.h"
#include "MeshRegions.h"
#include <QMainWindow>
#include <QUndoStack>
#include <vtkNew.h>

class QDoubleSpinBox;
class QComboBox;
class QLabel;
class QTableWidget;
class vtkActor;
class vtkDataSetMapper;
class vtkRenderer;
class vtkGenericOpenGLRenderWindow;

class MainWindow : public QMainWindow
{
    Q_DECLARE_TR_FUNCTIONS(MainWindow)
public:
    MainWindow();
    ~MainWindow() override;
    void loadSample();
    void loadFile(const QString& path);
    bool saveGeometry(const QString& path);

private:
    void closeEvent(QCloseEvent* event) override;
    bool confirmReplacement();
    void openFile();
    bool exportMesh();
    bool installMesh(bio::VtkMesh mesh, const QString& name);
    void loadBranch();
    void findRegions();
    void clearRegions();
    std::span<const std::size_t> selectedRegion() const;
    void refreshMesh(bool initial = false);
    void filterCells();
    void locateCell();
    void resetView();
    void useFullRange();
    void applyReduction();
    void undoEdit();
    void redoEdit();
    void updateModified();
    void toggleCage(bool enabled);
    void previewCage();
    void finishCage();
    void commitPoints(bio::Positions points);

    bio::VtkMesh current;
    QUndoStack history;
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
#ifdef BIOVASCULAR_BUILD_MFEM
    void createHollowTube();
    void changePage(int page);
    QTabWidget* tabs;
    SolidPages* solid;
    QDoubleSpinBox *radius, *thickness;
#endif
    class QPushButton* apply;
    QAction* save;
    class QDockWidget* dock;
    QWidget* tools;
    QLabel* summary;
    QLabel* section;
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
    QComboBox* region;
    QPushButton* detect;
    std::vector<bio::MeshRegion> regions;
};
