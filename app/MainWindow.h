#pragma once

#include "QtCompat.h"
#include <QCoreApplication>
#include "PluginManager.h"
class QTabWidget;

#include "VtkMesh.h"
#include "MeshQuality.h"
#include "QualityHistogram.h"
#include <QMainWindow>
#include <QUndoStack>
#include <vtkNew.h>

class QDoubleSpinBox;
class QLabel;
class QTableWidget;
class vtkActor;
class vtkDataSetMapper;
class vtkRenderer;
class vtkGenericOpenGLRenderWindow;

class MainWindow : public QMainWindow, private WorkbenchHost
{
    Q_DECLARE_TR_FUNCTIONS(MainWindow)
public:
    MainWindow();
    ~MainWindow() override;
    void loadSample() override;
    void loadFile(const QString& path);
    bool saveGeometry(const QString& path);

private:
    void closeEvent(QCloseEvent* event) override;
    bool confirmReplacement();
    void openFile();
    bool exportMesh();
    bool installMesh(bio::VtkMesh mesh, const QString& name, MeshOrigin origin = MeshOrigin::Other);
    bool replaceGeometry(bio::MeshData mesh, const QString& title, const QString& areaFormat) override;
    void createThinVolume();
    void loadBranch() override;
    bool hasUnsavedChanges() const override { return !history.isClean(); }
    void changePage(int page);
    void refreshMesh(bool initial = false);
    void filterCells();
    void locateCell();
    void resetView();
    void undoEdit();
    void redoEdit();
    void updateModified();
    void previewPoints(const bio::Positions& points, std::span<const std::size_t> nodes) override;
    void cancelPreview() override;
    void commitPoints(bio::Positions points) override;

    bio::VtkMesh current;
    QUndoStack history;
    std::vector<bio::CellQuality> quality;
    vtkNew<vtkGenericOpenGLRenderWindow> renderWindow;
    vtkNew<vtkRenderer> renderer;
    vtkNew<vtkDataSetMapper> mapper;
    vtkNew<vtkActor> model;
    vtkNew<vtkActor> highlight;

    bool eventFilter(QObject* watched, QEvent* event) override;
    class QTabBar* ribbon;
    class QToolBar* commands;
    class QStackedWidget* meshPages;
    QAction* inspect;
    QAction* thinVolume;
    QTabWidget* tabs;
    QString areaFormat;
    SimulationControl* simulation = nullptr;
    PluginManager plugins;
    QAction* save;
    class QDockWidget* dock;
    QWidget* tools;
    QLabel* summary;
    QualityHistogram* histogram;
    QualityHistogram::Bins originalBins{};
    double originalVolume = 0;
    QLabel* count;
    QTableWidget* table;
    QDoubleSpinBox* threshold;
};
