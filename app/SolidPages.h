#pragma once
#include "QtCompat.h"
#include <QCoreApplication>
#include "TubeElectromagnetics.h"
#include "TubeCoupling.h"
#include <QObject>

class QTabWidget;
class vtkActor;
#include <QTimer>
#include <vtkNew.h>
#include <vtkSmartPointer.h>

class QComboBox;
class QDoubleSpinBox;
class QLabel;
class QPushButton;
class vtkDataSetMapper;
class vtkPointSet;
class vtkRenderer;
class vtkScalarBarActor;

class SolidPages final : public QObject
{
    Q_DECLARE_TR_FUNCTIONS(SolidPages)
public:
    enum Page { Mesh, Calculation, Results };
    SolidPages(QTabWidget* tabs, vtkRenderer* renderer, const bio::MeshData& source);
    ~SolidPages() override;
    void configure(double innerRadius);
    void invalidate();
    void displayResults(bool visible);
    bool isHollow() const { return initialRadius > 0; }

private:
    void updateMode();
    bio::CoupledResult solveGeometry(const bio::MeshData& mesh, const bio::MeshData& reference);
    void solve();
    void clearElectric();
    void solveElectric();
    void showField();
    void showFrame();
    void animate(bool playing);
    void advance();

    QTabWidget* tabs;
    const bio::MeshData& source;
    bio::ElasticResult result;
    bio::MeshData original;
    bio::ElasticResult baseline;
    bio::FlowResult flow, originalFlow;
    bio::ElectromagneticResult electric, originalElectric;
    QWidget* electricPanel;
    QDoubleSpinBox *conductivity, *bx, *by, *bz;
    QLabel* electricMessage;
    QComboBox* mode;
    QDoubleSpinBox *outlet, *viscosity, *density;
    QLabel *outletLabel, *viscosityLabel, *densityLabel;
    QComboBox* geometry = nullptr;
    double initialRadius = 0;
    vtkSmartPointer<vtkPointSet> grid;
    vtkRenderer* renderer;
    vtkNew<vtkActor> actor;
    vtkNew<vtkDataSetMapper> mapper;
    vtkNew<vtkScalarBarActor> legend;
    QDoubleSpinBox *young, *poisson, *traction, *scale;
    QLabel *clampLabel, *loadLabel, *description, *message;
    QComboBox *clamp = nullptr, *field;
    QLabel* summary;
    QPushButton* play;
    QTimer timer;
    int frame = 0;
};
