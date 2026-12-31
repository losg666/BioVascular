#pragma once
#include "Workbench.h"
#include "PulseProject.h"
#include <QCoreApplication>
#include "TubeElectromagnetics.h"
#include "TubeCoupling.h"
#include <QObject>

class QTabWidget;
class vtkActor;
#include <QTimer>
class QListWidget;
class QAbstractItemDelegate;
class vtkPoints;
#include <vtkNew.h>
#include <vtkSmartPointer.h>

class QComboBox;
class QGroupBox;
class QTableWidget;
class QFormLayout;
class SolveDialog;
class CenterlineEditor;
class QLineEdit;
class QSpinBox;
class QSlider;
class QDoubleSpinBox;
class QLabel;
class QPushButton;
class vtkDataSetMapper;
class vtkPointSet;
class vtkRenderer;
class vtkScalarBarActor;

class SolidPages final : public QObject, public Workbench, public SimulationControl
{
    Q_DECLARE_TR_FUNCTIONS(SolidPages)
public:
    explicit SolidPages(const WorkbenchContext& context);
    ~SolidPages() override;
    void meshReplaced(MeshOrigin origin) override;
    void meshEdited() override;
    bool activatePage(int page) override;

private:
    void openCase();
    void loadCase(const QString& path) override;
    void selectBoundary(int row);
    void pickBoundary();
    QListWidget* boundaryList;
    QAbstractItemDelegate* defaultPortDisplay;
    QLabel* waveformPreview;
    vtkSmartPointer<vtkPoints> boundaryPoints;
    std::vector<vtkSmartPointer<vtkActor>> boundaries;
    std::vector<std::pair<double,double>> caseWave;
    std::vector<int> casePortIds;
    unsigned long pickObserver = 0;
    bool createHollowModel();
    void createCenterlineModel();
    bool createVessel(bool branch, const QJsonObject& parameters) override;
    QJsonObject simulation(const QString& operation, const QJsonObject& parameters) override;
    bool solving = false;
    const bio::SolveProgress* activeProgress = nullptr;
    QString solveError;
    void configure(double innerRadius);
    void invalidate();
    void displayResults(bool visible);
    bool isHollow() const { return initialRadius > 0; }

    void updateMode();
    bio::OutletPressures outletPressures() const;
    bio::CoupledResult solveGeometry(const bio::MeshData& mesh, const bio::MeshData& reference,
                                     const bio::MagneticField& magnet, SolveDialog& progress, const QString& title);
    void scan();
    bio::MagneticField magneticInput() const;
    void addElectricFields();
    void solve();
    static constexpr double pascalsPerMmHg = 133.322387415;
    void toDisplayUnits(bio::FlowResult& fluid) const;
    QTableWidget *portTable, *arteryTable;
    bool fluidOnly = false;
    void configurePorts();
    void createBoundaries(QFormLayout* form);
    void chooseWaveform();
    void exportPulse();
    bio::PulseSettings pulseSettings() const;
    QComboBox* inletType;
    QLineEdit* wavePath;
    QPushButton *browseWave, *exportButton;
    QGroupBox* rcr[2];
    QDoubleSpinBox *proximal[2], *distal[2], *compliance[2];
    void solvePulse();
    bio::PulseSettings configuredPulse() const;
    void manageProject();
    bool eventFilter(QObject* watched, QEvent* event) override;
    PulseProject project;
    bool projectDirty = false;
    void drawPulse();
    QWidget* pulsePanel;
    QDoubleSpinBox *heartRate, *amplitude, *maxStep;
    QSpinBox *cycles, *saveEvery;
    QSlider* timeSlider;
    QLabel* curve;
    std::vector<bio::FlowResult> frames;
    void clearElectric();
    void solveElectric();
    void showField();
    void showFrame();
    void animate(bool playing);
    void advance();

    WorkbenchHost& host;
    QStatusBar* status;
    CenterlineEditor* centerlineEditor = nullptr;
    QComboBox *modelType, *profile;
    QSpinBox* layerCount;
    QDoubleSpinBox* layerGrowth;
    QComboBox* layerDirection;
    QDoubleSpinBox *radius, *thickness, *branchRadius, *branchAngle;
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
    QGroupBox *bloodModel, *dynamicWall;
    QDoubleSpinBox *zeroViscosity, *timeConstant, *powerIndex, *shape, *wallDensity, *referencePressure;
    QComboBox* wallMaterial;
    QLabel *wallMaterialLabel, *referencePressureLabel;
    QDoubleSpinBox *outlet, *rightOutlet, *viscosity, *density;
    QLabel *outletLabel, *rightOutletLabel, *viscosityLabel, *densityLabel;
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
