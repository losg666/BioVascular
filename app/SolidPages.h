#pragma once
#include "Workbench.h"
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
class SolveDialog;
class QLineEdit;
class QDoubleSpinBox;
class QLabel;
class QPushButton;
class vtkDataSetMapper;
class vtkPointSet;
class vtkRenderer;
class vtkScalarBarActor;

class SolidPages final : public QObject, public Workbench
{
    Q_DECLARE_TR_FUNCTIONS(SolidPages)
public:
    explicit SolidPages(const WorkbenchContext& context);
    ~SolidPages() override;
    void meshReplaced(MeshOrigin origin) override;
    void meshEdited() override { invalidate(); }
    bool activatePage(int page) override;

private:
    void createHollowTube();
    void configure(double innerRadius);
    void invalidate();
    void displayResults(bool visible);
    bool isHollow() const { return initialRadius > 0; }

    void updateMode();
    bio::CoupledResult solveGeometry(const bio::MeshData& mesh, const bio::MeshData& reference,
                                     const bio::MagneticField& magnet, SolveDialog& progress, const QString& title);
    void scan();
    bio::MagneticField magneticInput() const;
    void addElectricFields();
    void solve();
    void clearElectric();
    void solveElectric();
    void showField();
    void showFrame();
    void animate(bool playing);
    void advance();

    WorkbenchHost& host;
    QComboBox* profile;
    QDoubleSpinBox *radius, *thickness;
    bio::MeshData boundaryReference;
    int calculationPage, resultsPage;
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
    QWidget* magneticPanel;
    QDoubleSpinBox *sigma, *magneticX, *magneticY, *magneticZ;
    QPushButton* scanButton;
    QLineEdit* strengths;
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
    class QAction* animationAction;
    QTimer timer;
    int frame = 0;
};
