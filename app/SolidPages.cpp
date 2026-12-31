#include "SolidPages.h"
#include <QScopedValueRollback>
#include "Translation.h"
#include "TubeSample.h"
#include "VesselMesh.h"
#include <Eigen/Geometry>
#include <QTableWidget>
#include <QListWidget>
#include <vtkRenderWindowInteractor.h>
#include <QStandardItemModel>
#include <QHeaderView>
#include "BranchSample.h"
#include "TubeCoupling.h"
#include <vtkCellArray.h>
#include <vtkPolyData.h>
#include <algorithm>
#include <cmath>
#include <numbers>
#include "VtkMesh.h"
#include <QComboBox>
#include <QAction>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QSpinBox>
#include <QSlider>
#include <QPainter>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include "MagneticScan.h"
#include "TubeHyperelastic.h"
#include "CenterlineEditor.h"
#include <QDialog>
#include <QCloseEvent>
#include <QInputDialog>
#include <QFileDialog>
#include <QMessageBox>
#include <limits>
#include <QLineEdit>
#include <QScrollArea>
#include <QStatusBar>
#include <future>
#include <QVBoxLayout>
#include <QTabWidget>
#include <vtkActor.h>
#include <vtkCellData.h>
#include <vtkColorTransferFunction.h>
#include <vtkDataSetMapper.h>
#include <vtkDoubleArray.h>
#include <vtkRenderWindow.h>
#include <vtkPointData.h>
#include <vtkPointSet.h>
#include <vtkPoints.h>
#include <vtkProperty.h>
#include <vtkRenderer.h>
#include <vtkScalarBarActor.h>
#include <vtkTextProperty.h>
static constexpr int pulseMode = 4;

SolidPages::SolidPages(const WorkbenchContext& context)
    : host(context.host), status(context.status), tabs(context.tabs), source(context.mesh), renderer(context.renderer)
{
    modelType = context.modelType;
    modelType->addItems({tr("Hollow straight tube"), tr("Hollow bifurcation")});
    auto* parameters = new QWidget;
    auto* tube = new QFormLayout(parameters);
    tube->setContentsMargins(0, 0, 0, 0);
    profile = new QComboBox;
    profile->setObjectName("vesselProfile");
    profile->addItems({tr("Straight"), tr("Tapered"), tr("Focal stenosis"),
                       tr("Fusiform dilation"), tr("Curved")});
    tube->addRow(tr("Vessel profile"), profile);
    radius = new QDoubleSpinBox;
    thickness = new QDoubleSpinBox;
    radius->setObjectName("innerRadius");
    thickness->setObjectName("wallThickness");
    radius->setRange(0.1, 5);
    thickness->setRange(0.01, 2);
    radius->setSuffix(" mm");
    thickness->setSuffix(" mm");
    radius->setValue(1);
    thickness->setValue(0.2);
    radius->setSingleStep(0.05);
    thickness->setSingleStep(0.05);
    auto* radiusLabel = new QLabel;
    tube->addRow(radiusLabel, radius);
    branchRadius = new QDoubleSpinBox;
    branchRadius->setObjectName("branchRadius");
    branchRadius->setRange(0.1, 5);
    branchRadius->setSingleStep(0.05);
    branchRadius->setSuffix(" mm");
    branchRadius->setValue(0.7);
    tube->addRow(tr("Branch inner radius"), branchRadius);
    tube->addRow(QCoreApplication::translate("MainWindow", "Wall thickness"), thickness);
    branchAngle = new QDoubleSpinBox;
    layerCount = new QSpinBox;
    layerCount->setObjectName("wallLayers");
    layerCount->setRange(1, 16);
    layerCount->setValue(2);
    layerGrowth = new QDoubleSpinBox;
    layerGrowth->setObjectName("wallGrowth");
    layerGrowth->setRange(1, 2);
    layerGrowth->setSingleStep(0.05);
    layerDirection = new QComboBox;
    layerDirection->setObjectName("wallDirection");
    layerDirection->addItems({tr("Inside out"), tr("Outside in")});
    tube->addRow(tr("Wall layers"), layerCount);
    tube->addRow(tr("Growth factor"), layerGrowth);
    tube->addRow(tr("Growth direction"), layerDirection);
    branchAngle->setObjectName("branchAngle");
    branchAngle->setRange(30, 150);
    branchAngle->setDecimals(0);
    branchAngle->setSuffix("°");
    branchAngle->setValue(75);
    tube->addRow(tr("Angle between branches"), branchAngle);
    auto* centerline = new QPushButton(tr("Centerline vessel..."));
    centerline->setObjectName("openCenterline");
    tube->addRow(centerline);
    connect(centerline, &QPushButton::clicked, this, &SolidPages::createCenterlineModel);
    context.meshTools->addWidget(parameters);
    connect(modelType, qOverload<int>(&QComboBox::currentIndexChanged), this,
            [this, parameters, tube, radiusLabel, centerline](int index) {
        const bool branch = index == 3;
        parameters->setVisible(index == 2 || branch);
        radiusLabel->setText(branch ? tr("Trunk inner radius") : tr("Inner radius"));
        profile->setVisible(!branch);
        centerline->setVisible(!branch);
        tube->labelForField(profile)->setVisible(!branch);
        for (auto* field : {branchRadius, branchAngle})
        {
            field->setVisible(branch);
            tube->labelForField(field)->setVisible(branch);
        }
    });
    modelType->setCurrentIndex(2);
    connect(context.createModel, &QPushButton::clicked, this, &SolidPages::createHollowModel);

    // Only the result actor owns a deformed display copy. The camera and renderer stay shared.
    actor->VisibilityOff();
    actor->SetMapper(mapper);
    actor->GetProperty()->SetColor(0.2, 0.76, 0.73);
    actor->GetProperty()->SetAmbient(0.8);
    actor->GetProperty()->SetDiffuse(0.2);
    renderer->AddActor(actor);
    legend->SetPosition(0.79, 0.12);
    legend->SetWidth(0.19);
    legend->SetHeight(0.76);
    legend->SetNumberOfLabels(6);
    legend->UnconstrainedFontSizeOn();
    legend->GetLabelTextProperty()->SetFontSize(15);
    legend->GetTitleTextProperty()->SetFontSize(16);
    legend->SetLabelFormat("%.3g");
    legend->VisibilityOff();
    renderer->AddActor2D(legend);
    auto* calculation = new QWidget;
    auto* scroll = new QScrollArea;
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setWidget(calculation);
    calculationPage = tabs->addTab(scroll, tr("Calculation"));
    auto* panel = new QVBoxLayout(calculation);
    auto* importCase = new QAction(tr("Import SimVascular"), this);
    importCase->setObjectName("importSimVascular");
    tabs->widget(0)->addAction(importCase);
    connect(importCase, &QAction::triggered, this, &SolidPages::openCase);
    boundaryList = new QListWidget;
    boundaryList->setObjectName("caseBoundaries");
    boundaryList->setMaximumHeight(150);
    boundaryList->hide();
    panel->addWidget(boundaryList);
    waveformPreview = new QLabel;
    waveformPreview->hide();
    panel->addWidget(waveformPreview);
    connect(boundaryList, &QListWidget::currentRowChanged, this, &SolidPages::selectBoundary);
    panel->addWidget(new QLabel(tr("<b>Material and loading</b>")));
    mode = new QComboBox;
    mode->setObjectName("solveMode");
    mode->addItems({tr("Uniform pressure"), tr("Stokes + wall elasticity"), tr("Two-way Navier-Stokes"),
                    tr("Magnetohydrodynamics and wall elasticity"), tr("Pulsatile flow")});
    panel->addWidget(mode);
    portTable = new QTableWidget(0, 5);
    defaultPortDisplay = portTable->itemDelegate();
    portTable->setObjectName("vesselPorts");
    portTable->setHorizontalHeaderLabels({"mmHg", "RCR", "R1", "R2", "C"});
    portTable->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    portTable->setMinimumHeight(145);
    portTable->setToolTip(tr("Outlet ID / pressure (mmHg), R1 and R2 (mmHg s/mL), C (mL/mmHg)"));
    portTable->hide();
    panel->addWidget(portTable);
    connect(portTable, &QTableWidget::cellChanged, this, &SolidPages::invalidate);
    auto* inputs = new QFormLayout;
    panel->addLayout(inputs);
    young = new QDoubleSpinBox;
    young->setDecimals(3);
    young->setRange(0.001, 1e9);
    young->setObjectName("young");
    young->setValue(1000);
    poisson = new QDoubleSpinBox;
    poisson->setDecimals(3);
    poisson->setRange(-0.99, 0.49);
    poisson->setSingleStep(0.01);
    poisson->setObjectName("poisson");
    poisson->setValue(0.3);
    traction = new QDoubleSpinBox;
    traction->setObjectName("traction");
    traction->setDecimals(3);
    inputs->addRow(tr("Young's modulus"), young);
    inputs->addRow(tr("Poisson ratio"), poisson);
    wallMaterial = new QComboBox;
    wallMaterial->setObjectName("wallMaterial");
    wallMaterial->addItems({tr("Linear elastic"), tr("Neo-Hookean")});
    wallMaterialLabel = new QLabel(tr("Wall material"));
    inputs->addRow(wallMaterialLabel, wallMaterial);
    referencePressure = new QDoubleSpinBox;
    referencePressure->setObjectName("wallReferencePressure");
    referencePressure->setRange(0, 1e6);
    referencePressure->setSuffix(" mmHg");
    referencePressureLabel = new QLabel(tr("Wall reference pressure"));
    inputs->addRow(referencePressureLabel, referencePressure);
    clamp = new QComboBox;
    clamp->addItems({tr("Inlet (min Z)"), tr("Outlet (max Z)")});
    clampLabel = new QLabel(tr("Fixed XYZ"));
    loadLabel = new QLabel;
    inputs->addRow(clampLabel, clamp);
    inputs->addRow(loadLabel, traction);
    outlet = new QDoubleSpinBox;
    rightOutlet = new QDoubleSpinBox;
    outlet->setObjectName("outletPressure");
    rightOutlet->setObjectName("rightOutletPressure");
    for (auto* pressure : {outlet, rightOutlet})
    {
        pressure->setDecimals(3);
        pressure->setRange(0, 1e6);
        pressure->setValue(89.99);
        pressure->setSingleStep(0.01);
        pressure->setSuffix(" mmHg");
    }
    viscosity = new QDoubleSpinBox;
    viscosity->setObjectName("viscosity");
    viscosity->setDecimals(6);
    viscosity->setRange(1e-6, 1e6);
    viscosity->setValue(0.0035);
    viscosity->setSingleStep(0.0001);
    viscosity->setSuffix(QStringLiteral(" Pa\u00b7s"));
    outletLabel = new QLabel(tr("Outlet pressure"));
    viscosityLabel = new QLabel(tr("Dynamic viscosity"));
    inputs->addRow(outletLabel, outlet);
    rightOutletLabel = new QLabel(tr("Right outlet pressure"));
    inputs->addRow(rightOutletLabel, rightOutlet);
    inputs->addRow(viscosityLabel, viscosity);
    density = new QDoubleSpinBox;
    density->setObjectName("density");
    density->setDecimals(6);
    density->setRange(1e-6, 1e6);
    density->setValue(1050);
    density->setSuffix(QStringLiteral(" kg/m\u00b3"));
    densityLabel = new QLabel(tr("Density"));
    inputs->addRow(densityLabel, density);
    pulsePanel = new QWidget;
    auto* pulseInputs = new QFormLayout(pulsePanel);
    pulseInputs->setContentsMargins(0, 0, 0, 0);
    heartRate = new QDoubleSpinBox;
    heartRate->setObjectName("heartRate");
    heartRate->setRange(1, 300);
    heartRate->setValue(75);
    amplitude = new QDoubleSpinBox;
    amplitude->setObjectName("pulseAmplitude");
    amplitude->setDecimals(4);
    amplitude->setSingleStep(0.001);
    amplitude->setRange(0, 1000);
    amplitude->setValue(0.005);
    maxStep = new QDoubleSpinBox;
    maxStep->setObjectName("maxStep");
    maxStep->setDecimals(4);
    maxStep->setRange(0.0001, 1);
    maxStep->setSingleStep(0.005);
    maxStep->setValue(0.05);
    cycles = new QSpinBox;
    cycles->setObjectName("pulseCycles");
    cycles->setRange(1, 100);
    saveEvery = new QSpinBox;
    saveEvery->setObjectName("saveEvery");
    saveEvery->setRange(1, 10000);
    pulseInputs->addRow(tr("Heart rate (bpm)"), heartRate);
    pulseInputs->addRow(tr("Amplitude (mmHg)"), amplitude);
    pulseInputs->addRow(tr("Max step (s)"), maxStep);
    pulseInputs->addRow(tr("Cycles"), cycles);
    pulseInputs->addRow(tr("Save every N steps"), saveEvery);
    bloodModel = new QGroupBox("Carreau-Yasuda");
    bloodModel->setObjectName("carreauYasuda");
    dynamicWall = new QGroupBox(tr("Dynamic wall"));
    dynamicWall->setObjectName("dynamicWall");
    for (auto* group : {bloodModel, dynamicWall})
    {
        group->setCheckable(true);
        group->setChecked(false);
        pulseInputs->addRow(group);
    }
    auto* bloodInputs = new QFormLayout(bloodModel);
    zeroViscosity = new QDoubleSpinBox;
    timeConstant = new QDoubleSpinBox;
    powerIndex = new QDoubleSpinBox;
    shape = new QDoubleSpinBox;
    for (auto* box : {zeroViscosity, timeConstant, powerIndex, shape})
    {
        box->setDecimals(6);
        box->setRange(0.000001, 10000);
        box->setSingleStep(0.001);
    }
    const bio::CarreauYasuda defaults;
    zeroViscosity->setValue(defaults.zeroViscosity);
    timeConstant->setValue(defaults.timeConstant);
    powerIndex->setMaximum(1);
    powerIndex->setValue(defaults.exponent);
    shape->setValue(defaults.shape);
    bloodInputs->addRow(tr("Zero shear (Pa s)"), zeroViscosity);
    bloodInputs->addRow(tr("Time constant (s)"), timeConstant);
    bloodInputs->addRow("n", powerIndex);
    bloodInputs->addRow("a", shape);
    wallDensity = new QDoubleSpinBox;
    wallDensity->setRange(1, 100000);
    wallDensity->setValue(1100);
    auto* wallInputs = new QFormLayout(dynamicWall);
    wallInputs->addRow(tr("Wall density (kg/m3)"), wallDensity);
    createBoundaries(pulseInputs);
    tabs->window()->installEventFilter(this);
    auto* projects = new QPushButton(tr("Pulse project"));
    projects->setObjectName("pulseProject");
    pulseInputs->addRow(projects);
    connect(projects,&QPushButton::clicked,this,&SolidPages::manageProject);
    panel->addWidget(pulsePanel);
    magneticPanel = new QWidget;
    auto* magneticInputs = new QFormLayout(magneticPanel);
    magneticInputs->setContentsMargins(0, 0, 0, 0);
    sigma = new QDoubleSpinBox;
    sigma->setObjectName("coupledConductivity");
    sigma->setDecimals(4);
    sigma->setRange(0.0001, 1000);
    sigma->setValue(0.7);
    sigma->setSingleStep(0.1);
    sigma->setSuffix(" S/m");
    magneticInputs->addRow(tr("Conductivity"), sigma);
    auto* components = new QHBoxLayout;
    magneticX = new QDoubleSpinBox;
    magneticY = new QDoubleSpinBox;
    magneticZ = new QDoubleSpinBox;
    magneticX->setObjectName("coupledX");
    magneticY->setObjectName("coupledY");
    magneticZ->setObjectName("coupledZ");
    for (auto* component : {magneticX, magneticY, magneticZ})
    {
        component->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
        component->setMinimumWidth(100);
        component->setDecimals(3);
        component->setRange(-100, 100);
        component->setSingleStep(0.5);
        components->addWidget(component);
    }
    magneticX->setValue(3);
    magneticInputs->addRow(tr("B (T)  X / Y / Z"), components);
    strengths = new QLineEdit("0, 1.5, 3, 7");
    strengths->setObjectName("scanStrengths");
    magneticInputs->addRow(tr("Scan (T)"), strengths);
    panel->addWidget(magneticPanel);
    description = new QLabel;
    description->setWordWrap(true);
    panel->addWidget(description);
    connect(clamp, qOverload<int>(&QComboBox::currentIndexChanged), this, &SolidPages::invalidate);
    auto* run = new QPushButton(tr("Solve"));
    run->setObjectName("runSolid");
    panel->addWidget(run);
    auto* solveAction = new QAction(run->text(), scroll);
    scroll->addAction(solveAction);
    connect(solveAction, &QAction::triggered, run, &QPushButton::click);
    scanButton = new QPushButton(tr("Scan field strength (current geometry)"));
    scanButton->setObjectName("scanField");
    panel->addWidget(scanButton);
    connect(scanButton, &QPushButton::clicked, this, &SolidPages::scan);
    message = new QLabel;
    message->setObjectName("solveMessage");
    message->setWordWrap(true);
    panel->addWidget(message);
    panel->addStretch();

    auto* resultScroll = new QScrollArea;
    resultScroll->setWidgetResizable(true);
    auto* results = new QWidget;
    resultScroll->setWidget(results);
    resultsPage = tabs->addTab(resultScroll, tr("Results"));
    panel = new QVBoxLayout(results);
    panel->addWidget(new QLabel(tr("<b>Results</b>")));
    geometry = new QComboBox;
    geometry->setObjectName("resultGeometry");
    geometry->addItems({tr("Current geometry"), tr("Original geometry")});
    panel->addWidget(geometry);
    connect(geometry, qOverload<int>(&QComboBox::currentIndexChanged), this, &SolidPages::showField);
    field = new QComboBox;
    field->setObjectName("solidField");
    field->addItems({tr("Displacement magnitude"), tr("von Mises stress")});
    panel->addWidget(field);
    summary = new QLabel;
    summary->setObjectName("solidSummary");
    summary->setWordWrap(true);
    summary->setMinimumHeight(3 * results->fontMetrics().lineSpacing());
    summary->setMinimumWidth(260);
    panel->addWidget(summary);
    curve = new QLabel;
    curve->setAlignment(Qt::AlignCenter);
    panel->addWidget(curve);
    timeSlider = new QSlider(Qt::Horizontal);
    timeSlider->setObjectName("pulseTime");
    panel->addWidget(timeSlider);
    exportButton = new QPushButton(tr("Export sections and wall indices (CSV)"));
    exportButton->setObjectName("exportPulse");
    panel->addWidget(exportButton);
    connect(exportButton, &QPushButton::clicked, this, &SolidPages::exportPulse);
    connect(timeSlider, &QSlider::valueChanged, this, &SolidPages::showField);
    scale = new QDoubleSpinBox;
    scale->setRange(0, 1000);
    scale->setValue(5);
    scale->setPrefix(tr("Deformation scale   "));
    scale->setSuffix(" x");
    panel->addWidget(scale);
    play = new QPushButton(tr("Animate deformation"));
    play->setObjectName("playSolid");
    play->setCheckable(true);
    panel->addWidget(play);
    animationAction = new QAction(play->text(), resultScroll);
    resultScroll->addAction(animationAction);
    animationAction->setCheckable(true);
    connect(play, &QPushButton::toggled, animationAction, &QAction::setChecked);
    connect(animationAction, &QAction::triggered, play, &QPushButton::click);

    electricPanel = new QGroupBox(tr("Electromagnetics (fixed flow)"));
    electricPanel->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    auto* settings = new QFormLayout(electricPanel);
    conductivity = new QDoubleSpinBox;
    conductivity->setObjectName("conductivity");
    conductivity->setDecimals(4);
    conductivity->setRange(0.0001, 1000);
    conductivity->setSingleStep(0.1);
    conductivity->setValue(0.7);
    conductivity->setSuffix(" S/m");
    settings->addRow(tr("Conductivity"), conductivity);
    auto* magnetic = new QHBoxLayout;
    bx = new QDoubleSpinBox;
    by = new QDoubleSpinBox;
    bz = new QDoubleSpinBox;
    bx->setObjectName("magneticX");
    by->setObjectName("magneticY");
    bz->setObjectName("magneticZ");
    for (auto* component : {bx, by, bz})
    {
        component->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
        component->setMinimumWidth(100);
        component->setRange(-100, 100);
        component->setDecimals(3);
        component->setSingleStep(0.5);
        magnetic->addWidget(component);
    }
    bx->setValue(3);
    settings->addRow(tr("B (T)  X / Y / Z"), magnetic);
    auto* compute = new QPushButton(tr("Solve electric potential"));
    compute->setObjectName("solveElectric");
    settings->addRow(compute);
    electricMessage = new QLabel;
    electricMessage->setObjectName("electricSummary");
    electricMessage->setWordWrap(true);
    settings->addRow(electricMessage);
    electricPanel->hide();
    panel->addWidget(electricPanel);
    connect(compute, &QPushButton::clicked, this, &SolidPages::solveElectric);
    for (auto* input : {conductivity, bx, by, bz})
        connect(input, qOverload<double>(&QDoubleSpinBox::valueChanged), this, &SolidPages::clearElectric);
    panel->addStretch();
    connect(run, &QPushButton::clicked, this, &SolidPages::solve);
    context.simulation = this;
    connect(play, &QPushButton::toggled, this, &SolidPages::animate);
    connect(&timer, &QTimer::timeout, this, &SolidPages::advance);
    connect(field, qOverload<int>(&QComboBox::currentIndexChanged), this, &SolidPages::showField);
    connect(scale, qOverload<double>(&QDoubleSpinBox::valueChanged), this, &SolidPages::showFrame);
    connect(mode, qOverload<int>(&QComboBox::currentIndexChanged), this, &SolidPages::updateMode);
    for (auto* input : {cycles, saveEvery})
        connect(input, qOverload<int>(&QSpinBox::valueChanged), this, &SolidPages::invalidate);
    connect(dynamicWall, &QGroupBox::toggled, this, &SolidPages::updateMode);
    connect(wallMaterial, qOverload<int>(&QComboBox::currentIndexChanged), this, &SolidPages::updateMode);
    connect(bloodModel, &QGroupBox::toggled, this, &SolidPages::updateMode);
    for (auto* input : {zeroViscosity, timeConstant, powerIndex, shape, wallDensity, referencePressure,
                        young, poisson, heartRate, amplitude, maxStep, traction, outlet, rightOutlet, viscosity, density, sigma, magneticX, magneticY, magneticZ})
        connect(input, qOverload<double>(&QDoubleSpinBox::valueChanged), this, &SolidPages::invalidate);
    invalidate();
    tabs->setTabEnabled(calculationPage, false);
}

SolidPages::~SolidPages()
{
    if (pickObserver)
        renderer->GetRenderWindow()->GetInteractor()->RemoveObserver(pickObserver);
    for (auto& boundary : boundaries)
        renderer->RemoveActor(boundary);
    renderer->RemoveActor(actor);
    renderer->RemoveActor2D(legend);
}

bool SolidPages::createHollowModel()
{
    const double r = radius->value();
    const bio::WallLayers grading{layerCount->value(), layerGrowth->value(), layerDirection->currentIndex() == 1};
    if (modelType->currentIndex() == 3)
    {
        auto branch = bio::makeHollowBranch(r, branchRadius->value(), thickness->value(), branchAngle->value(), grading);
        if (!bio::validWallLayers(branch, branch.points.size(), grading.count+1))
        {
            status->showMessage(tr("Invalid wall layers. Check thickness and growth."));
            return false;
        }
        if (host.replaceGeometry(std::move(branch), modelType->currentText(),
                                 QCoreApplication::translate("MainWindow", "Wall %1")))
        {
            boundaryReference = source;
            configure(r);
            return true;
        }
        return false;
    }
    if (modelType->currentIndex() != 2)
        return false;
    auto straight = bio::makeHollowTube(r, thickness->value(), bio::tubeLayers, bio::tubeSectors, grading);
    auto vessel = straight;
    // Move each cross-section as a unit in Z planes. A radial offset preserves
    // wall thickness and keeps the lumen and wall node numbering aligned.
    for (auto& point : vessel.points)
    {
        const double t = point.z() / 6.0;
        const double wave = std::sin(std::numbers::pi * t);
        double offset = 0;
        switch (profile->currentIndex())
        {
        case 1: offset = -0.25 * r * t; break;
        case 2: offset = -0.4 * r * std::pow(wave, 8); break;
        case 3: offset = 0.5 * r * std::pow(wave, 4); break;
        case 4: point.x() += 0.8 * wave * wave; break;
        }
        if (offset != 0)
            point.head<2>() *= 1 + offset / point.head<2>().norm();
    }
    if (!bio::validWallLayers(vessel, vessel.points.size(), grading.count+1))
    {
        status->showMessage(tr("Invalid wall layers. Check thickness and growth."));
        return false;
    }
    if (!host.replaceGeometry(std::move(vessel), profile->currentText(),
                              QCoreApplication::translate("MainWindow", "Wall %1")))
        return false;

    // MFEM tags the inner boundary by radius on the straight template only.
    // The original comparison and all integrations use the selected profile.
    boundaryReference = std::move(straight);
    configure(r);
    return true;
}

void SolidPages::createCenterlineModel()
{
    if (!centerlineEditor)
        centerlineEditor = new CenterlineEditor(tabs);
    centerlineEditor->setDimensions(radius->value(), thickness->value(), viscosity->value(),
                                    {layerCount->value(), layerGrowth->value(), layerDirection->currentIndex() == 1});
    if (centerlineEditor->exec() != QDialog::Accepted)
        return;
    auto vessel = centerlineEditor->takeVessel();
    if (host.replaceGeometry(std::move(vessel.mesh), tr("Centerline vessel"), QStringLiteral("%1 mm²")))
    {
        const auto min = std::ranges::min_element(vessel.sections, {}, &bio::VesselSection::area);
        status->showMessage(tr("Centerline %1 mm   Minimum lumen area %2 mm²")
            .arg(vessel.length, 0, 'g', 5).arg(min->area, 0, 'g', 5));
    }
}

void SolidPages::meshReplaced(MeshOrigin origin)
{
    for (auto& boundary : boundaries)
        renderer->RemoveActor(boundary);
    boundaries.clear();
    boundaryPoints = nullptr;
    boundaryList->clear();
    boundaryList->hide();
    waveformPreview->hide();
    if (!caseWave.empty())
    {
        caseWave.clear();
        casePortIds.clear();
        maxStep->setDecimals(4);
        portTable->itemDelegate()->deleteLater();
        portTable->setItemDelegate(defaultPortDisplay);
        portTable->setFont(QFont());
        portTable->horizontalHeader()->setFont(QFont());
        portTable->verticalHeader()->setFont(QFont());
        inletType->removeItem(3);
        inletType->setCurrentIndex(0);
        wavePath->clear();
    }
    invalidate();
    tabs->setTabEnabled(calculationPage, false);
    if (!source.vessel.empty())
    {
        configure(bio::inletRadius(source));
        boundaryReference = fluidOnly ? bio::MeshData{} : source;
    }
    else if (origin == MeshOrigin::Tube)
        configure(0);
}

bool SolidPages::activatePage(int page)
{
    for (auto& boundary : boundaries)
        boundary->SetVisibility(page == calculationPage);
    displayResults(page == resultsPage);
    return page == resultsPage || (page == calculationPage && !boundaries.empty());
}

void SolidPages::configurePorts()
{
    const auto tags = bio::outletTags(source);
    fluidOnly = !tags.empty() && !bio::hasSolid(source);
    auto* items = static_cast<QStandardItemModel*>(mode->model());
    items->item(0)->setEnabled(!fluidOnly);
    items->item(3)->setEnabled(!fluidOnly);
    mode->setItemText(1, fluidOnly ? tr("Rigid Stokes") : tr("Stokes + wall elasticity"));
    mode->setItemText(2, fluidOnly ? tr("Rigid Navier-Stokes") : tr("Two-way Navier-Stokes"));
    QSignalBlocker lineBlocker(arteryTable);
    arteryTable->setRowCount(tags.empty() ? (source.branchPorts.empty() ? 1 : 2) : int(tags.size()));
    for (int i = 0; i < arteryTable->rowCount(); ++i)
    {
        arteryTable->setVerticalHeaderItem(i, new QTableWidgetItem(QString::number(tags.empty() ? i+1 : tags[i])));
        const QString defaults[] = {"", "100", "2", "5", "16"};
        for (int j = 0; j < 5; ++j)
            arteryTable->setItem(i,j,new QTableWidgetItem(defaults[j]));
        arteryTable->item(i,0)->setCheckState(Qt::Unchecked);
        arteryTable->item(i,0)->setFlags(Qt::ItemIsEnabled | Qt::ItemIsUserCheckable);
    }
    QSignalBlocker blocker(portTable);
    portTable->setRowCount(int(tags.size()));
    for (int i = 0; i < int(tags.size()); ++i)
    {
        portTable->setVerticalHeaderItem(i, new QTableWidgetItem(QString::number(tags[i])));
        const QString defaults[] = {"89.99", "", "0.05", "0.25", "0.4"};
        for (int j = 0; j < 5; ++j)
        {
            auto* item = new QTableWidgetItem(defaults[j]);
            if (j == 1)
            {
                item->setCheckState(Qt::Unchecked);
                item->setFlags(Qt::ItemIsEnabled | Qt::ItemIsUserCheckable);
            }
            portTable->setItem(i, j, item);
        }
    }
}

void SolidPages::configure(double innerRadius)
{
    if (isHollow() != (innerRadius > 0))
    {
        young->setValue(innerRadius > 0 ? 1.2 : 1000);
        poisson->setValue(innerRadius > 0 ? 0.45 : 0.3);
    }
    initialRadius = innerRadius;
    wallMaterial->setCurrentIndex(0);
    referencePressure->setValue(0);
    dynamicWall->setChecked(false);
    bloodModel->setChecked(false);
    configurePorts();
    original = isHollow() && !fluidOnly ? source : bio::MeshData{};
    geometry->setVisible(isHollow());
    geometry->setCurrentIndex(0);
    clamp->setVisible(!isHollow());
    clampLabel->setVisible(!isHollow());
    mode->setVisible(isHollow());
    mode->setCurrentIndex(fluidOnly ? pulseMode : 0);
    traction->setRange(isHollow() ? 0 : -1e6, 1e6);
    young->setSuffix(isHollow() ? " MPa" : "");
    young->setSingleStep(isHollow() ? 0.1 : 1);
    traction->setSuffix(isHollow() ? " mmHg" : "");
    traction->setSingleStep(isHollow() ? 0.01 : 1);
    traction->setValue(isHollow() ? 90 : 10);
    updateMode();
    tabs->setTabEnabled(calculationPage, true);
}

void SolidPages::updateMode()
{
    invalidate();
    const bool hasFlow = mode->currentIndex() > 0;
    const bool hasInertia = mode->currentIndex() >= 2;
    magneticPanel->setVisible(mode->currentIndex() == 3);
    scanButton->setVisible(mode->currentIndex() == 3);
    density->setVisible(hasInertia);
    densityLabel->setVisible(hasInertia);
    const bool pulse = mode->currentIndex() == pulseMode;
    pulsePanel->setVisible(pulse);
    timeSlider->setVisible(pulse);
    curve->setVisible(pulse);
    exportButton->setVisible(pulse);
    const bool csv = pulse && inletType->currentIndex() != 0;
    wavePath->setEnabled(csv && inletType->currentIndex() != 3);
    browseWave->setEnabled(csv && inletType->currentIndex() != 3);
    traction->setEnabled(!csv);
    amplitude->setEnabled(!csv);
    heartRate->setEnabled(!csv);
    geometry->setVisible(isHollow() && !pulse && !fluidOnly);
    dynamicWall->setEnabled(!fluidOnly);
    const bool elastic = !fluidOnly && (!pulse || dynamicWall->isChecked());
    const bool materialAvailable = isHollow() && elastic && (pulse || mode->currentIndex() <= 1);
    const bool nonlinear = materialAvailable && wallMaterial->currentIndex() == 1;
    poisson->setMinimum(nonlinear ? 0 : -0.99);
    wallMaterial->setVisible(materialAvailable);
    wallMaterialLabel->setVisible(materialAvailable);
    referencePressure->setVisible(nonlinear);
    referencePressureLabel->setVisible(nonlinear);
    young->setEnabled(elastic);
    poisson->setEnabled(elastic);
    viscosityLabel->setText(pulse && bloodModel->isChecked() ? tr("High-shear viscosity") : tr("Dynamic viscosity"));
    play->setText(pulse ? tr("Play time steps") : tr("Animate deformation"));
    animationAction->setText(play->text());
    field->clear();
    if (!pulse && !fluidOnly)
        field->addItems({tr("Displacement magnitude"), tr("von Mises stress")});
    const bool tagged = !source.vessel.empty();
    portTable->setVisible(tagged && hasFlow);
    for (int j = 1; j < portTable->columnCount(); ++j)
        portTable->setColumnHidden(j, !pulse);
    rcr[0]->setVisible(!tagged);
    outlet->setVisible(hasFlow && !tagged);
    outletLabel->setVisible(hasFlow && !tagged);
    const bool branch = !source.branchPorts.empty();
    rcr[1]->setVisible(branch);
    outletLabel->setText(branch ? tr("Left outlet pressure") : tr("Outlet pressure"));
    rightOutletLabel->setText(pulse && rcr[1]->isChecked() ? tr("Right reference pressure") : tr("Right outlet pressure"));
    rightOutlet->setVisible(hasFlow && branch);
    rightOutletLabel->setVisible(hasFlow && branch);
    viscosity->setVisible(hasFlow);
    viscosityLabel->setVisible(hasFlow);
    if (hasFlow)
    {
        loadLabel->setText(tr("Inlet pressure"));
        description->setText(tr("Steady flow, no slip. Only pressure loads the wall. All ends fixed."));
        field->addItems({tr("Flow speed (section)"), tr("Fluid pressure")});
        if (tagged)
            field->setItemText(fluidOnly || pulse ? 0 : 2, tr("Flow speed (cut)"));
        if (hasInertia)
        {
            description->setText(tr("Steady two-way coupling. Pressure and shear load the fixed-end wall."));
            field->addItem(tr("Wall shear stress"));
            if (pulse)
            {
                loadLabel->setText(tr("Mean inlet pressure"));
                field->addItems({"TAWSS (Pa)", "OSI", "RRT (1/Pa)"});
                if (bloodModel->isChecked())
                    field->addItems({tr("Shear rate (1/s)"), tr("Apparent viscosity (Pa s)")});
                if (elastic)
                    field->addItem(tr("Wall displacement (mm)"));
                if (rcr[0]->isChecked())
                    outletLabel->setText(branch ? tr("Left reference pressure") : tr("Reference pressure"));
                description->setText(elastic ? tr("Moving mesh and elastic wall, initially at rest.") : tr("Rigid wall, initially at rest. With RCR, outlet pressure is the distal reference."));
            }
            if (mode->currentIndex() == 3)
                description->setText(tr("Lorentz feedback enabled. Insulated wall and ends."));
        }
        if (tagged)
            description->setText(pulse ? portTable->toolTip() :
                tr("Set pressure in mmHg for each outlet ID. Geometry in mm."));
        return;
    }
    loadLabel->setText(isHollow() ? tr("Internal pressure") : tr("Axial traction"));
    description->setText(isHollow()
        ? tr("All ends fixed XYZ. Pressure on the inner wall only. The outer wall is free.")
        : tr("Opposite end loaded, wall free. Positive pulls, negative compresses."));
}

void SolidPages::invalidate()
{
    solveError.clear();
    if (tabs->currentIndex() == resultsPage)
        tabs->setCurrentIndex(calculationPage);
    tabs->setTabEnabled(resultsPage, false);
    frames.clear();
    result = {};
    baseline = {};
    flow = {};
    originalFlow = {};
    clearElectric();
    mapper->SetInputData(nullptr);
    grid = nullptr;
    message->setText(isHollow() ? tr("Inputs are converted to SI units for solving.")
                                : tr("Use the same stress unit for E and the applied load."));
}

void SolidPages::displayResults(bool visible)
{
    if (!visible)
        play->setChecked(false);
    actor->SetVisibility(visible);
    if (visible)
        showField();
    else
        legend->VisibilityOff();
}

// Keep the editable mesh in mm. The three hollow-tube models share one SI boundary.
static bio::MeshData inMetres(bio::MeshData mesh)
{
    for (auto& point : mesh.points)
        point *= 1e-3;
    return mesh;
}

// Cancellation leaves the modal dialog open until the worker actually stops.
class SolveDialog final : public QDialog
{
public:
    explicit SolveDialog(QWidget* parent) : QDialog(parent)
    {
        setWindowModality(Qt::ApplicationModal);
        auto* layout = new QVBoxLayout(this);
        label = new QLabel;
        layout->addWidget(label);
        cancel = new QPushButton(QCoreApplication::translate("SolidPages", "Cancel solve"));
        cancel->setObjectName("cancelSolve");
        layout->addWidget(cancel);
        connect(cancel, &QPushButton::clicked, this, &SolveDialog::reject);
    }
    void reject() override
    {
        cancelled = true;
        cancel->setEnabled(false);
    }
    QLabel* label;
    QPushButton* cancel;
    bool cancelled = false;
};

bio::MagneticField SolidPages::magneticInput() const
{
    if (mode->currentIndex() != 3)
        return {};
    return {{magneticX->value(), magneticY->value(), magneticZ->value()}, sigma->value()};
}

bio::OutletPressures SolidPages::outletPressures() const
{
    if (source.vessel.empty())
    {
        const double left = outlet->value() * pascalsPerMmHg;
        if (source.branchPorts.empty())
            return left;
        return {left, rightOutlet->value() * pascalsPerMmHg};
    }
    std::vector<double> values;
    for (int i = 0; i < portTable->rowCount(); ++i)
    {
        bool ok = false;
        const double value = portTable->item(i, 0)->text().toDouble(&ok);
        if (!ok || !std::isfinite(value))
            throw std::invalid_argument("Invalid outlet pressure");
        values.push_back(value*pascalsPerMmHg);
    }
    return bio::OutletPressures(std::move(values));
}

void SolidPages::toDisplayUnits(bio::FlowResult& fluid) const
{
    // Result labels and exported section rows use the same IDs as case.json.
    for (size_t i = 0; i < casePortIds.size(); ++i)
        fluid.sections.at(i).tag = casePortIds[i];
    for (auto& point : fluid.lumen.points)
        point *= 1000;
    for (auto& u : fluid.wallDisplacement)
        u *= 1000;
    for (auto& v : fluid.velocity)
        v *= 100;
    for (auto& pressure : fluid.pressure)
        pressure /= pascalsPerMmHg;
    for (auto& pressure : fluid.wallPressure)
        pressure /= pascalsPerMmHg;
    constexpr double mlPerMinute = 60e6;
    for (auto& section : fluid.sections)
    {
        section.pressure /= pascalsPerMmHg;
        section.area *= 1e6;
        section.flow *= mlPerMinute;
    }
    for (auto& pressure : fluid.boundaryPressure)
        pressure /= pascalsPerMmHg;
    fluid.inletFlow *= mlPerMinute;
    fluid.outletFlow *= mlPerMinute;
    fluid.leftFlow *= mlPerMinute;
    fluid.rightFlow *= mlPerMinute;
    fluid.rigidFlow *= mlPerMinute;
}

bio::CoupledResult SolidPages::solveGeometry(const bio::MeshData& mesh, const bio::MeshData& reference,
                                            const bio::MagneticField& magnet, SolveDialog& progress,
                                            const QString& title)
{
    const double radius = initialRadius * 1e-3;
    const double modulus = young->value() * 1e6;
    const double inletPa = traction->value() * pascalsPerMmHg;
    const auto outletPa = outletPressures();
    bio::CoupledResult solved;
    if (mode->currentIndex() == 2 || mode->currentIndex() == 3)
    {
        bio::SolveProgress state;
        QScopedValueRollback<const bio::SolveProgress*> progressGuard(activeProgress, &state);
        progress.label->setText(title);
        progress.show();
        auto task = std::async(std::launch::async, bio::solveCoupledTube, mesh, reference, radius,
                               modulus, poisson->value(), inletPa, outletPa, viscosity->value(), density->value(),
                               magnet, &state);
        while (task.wait_for(std::chrono::milliseconds(50)) != std::future_status::ready)
        {
            QCoreApplication::processEvents();
            state.cancelled = progress.cancelled;
            progress.label->setText(title + tr("\nWall %1   Picard %2\nLast residuals: wall %3   velocity %4   force %5")
                .arg(state.wallStep.load()).arg(state.flowStep.load())
                .arg(state.wallResidual.load(), 0, 'g', 3).arg(state.velocityResidual.load(), 0, 'g', 3)
                .arg(state.forceResidual.load(), 0, 'g', 3));
            progress.adjustSize();
        }
        solved = task.get();
        if (progress.cancelled)
            throw std::runtime_error("Solve cancelled");
        if (mode->currentIndex() == 3)
            solved.electric = bio::solveElectromagnetics(solved.flow.lumen, solved.flow.velocity,
                                                        magnet.tesla, magnet.conductivity);
    }
    else if (mode->currentIndex() == 1)
    {
        solved.flow = bio::solveStokes(mesh, inletPa, outletPa, viscosity->value());
        if (wallMaterial->currentIndex() == 1)
            solved.wall = bio::HyperelasticWall(mesh, reference, radius, modulus, poisson->value(),
                referencePressure->value()*pascalsPerMmHg).solve(solved.flow.wallPressure);
        else
            solved.wall = bio::solveWallPressure(mesh, radius, modulus, poisson->value(),
                                                 solved.flow.wallPressure, reference);
    }
    else if (wallMaterial->currentIndex() == 1)
        solved.wall = bio::HyperelasticWall(mesh, reference, radius, modulus, poisson->value(),
            referencePressure->value()*pascalsPerMmHg).solve(std::vector<double>(mesh.points.size(), inletPa));
    else
        solved.wall = bio::solvePressure(mesh, radius, modulus, poisson->value(), inletPa, &reference);

    // Convert only after convergence so display units never enter the feedback loop.
    for (auto& u : solved.wall.displacement)
        u *= 1000;
    for (auto& stress : solved.wall.vonMises)
        stress /= 1000;
    toDisplayUnits(solved.flow);
    return solved;
}


void SolidPages::scan()
{
    auto magnet = magneticInput();
    if (magnet.tesla.isZero(0))
    {
        message->setText(tr("Specify a nonzero field direction for the scan."));
        return;
    }
    const Eigen::Vector3d direction = magnet.tesla.normalized();
    std::vector<double> fields{0};
    for (const auto& token : strengths->text().split(','))
    {
        bool valid = false;
        const double value = token.trimmed().toDouble(&valid);
        if (!valid || !std::isfinite(value) || value < 0 || value > 100)
        {
            message->setText(tr("Enter comma-separated strengths from 0 to 100 T."));
            return;
        }
        fields.push_back(value);
    }
    std::sort(fields.begin(), fields.end());
    fields.erase(std::unique(fields.begin(), fields.end()), fields.end());
    if (fields.size() < 2)
    {
        message->setText(tr("Include at least one positive strength."));
        return;
    }

    // Restart from the same unloaded wall for each field, leaving the single solve intact.
    const auto reference = inMetres(boundaryReference);
    const auto mesh = inMetres(source);
    std::vector<MagneticScan::Row> rows;
    try
    {
        SolveDialog progress(tabs);
        for (double strength : fields)
        {
            magnet.tesla = direction * strength;
            const auto title = tr("Scan %1 / %2   %3 T").arg(int(rows.size()+1)).arg(int(fields.size())).arg(strength);
            const auto solved = solveGeometry(mesh, reference, magnet, progress, title);
            const auto& f = solved.flow;
            const auto& volts = solved.electric.potential;
            const auto limits = std::minmax_element(volts.begin(), volts.end());
            const double base = rows.empty() ? f.inletFlow : rows.front()[1];
            const double change = base == 0 ? std::numeric_limits<double>::quiet_NaN()
                                             : 100*(f.inletFlow-base)/base;
            const auto peaks = solved.wall.peaks();
            rows.push_back({strength, f.inletFlow, change, peaks[0], peaks[1],
                            (*limits.second-*limits.first)*1e6, solved.electric.joulePower,
                            f.residual, f.forceResidual});
        }
    }
    catch (const std::exception& error)
    {
        message->setText(translatedError(error.what()));
        return;
    }
    message->clear();
    auto* results = new MagneticScan(rows, tabs);
    results->setAttribute(Qt::WA_DeleteOnClose);
    results->open();
}

bool SolidPages::eventFilter(QObject* watched, QEvent* event)
{
    if (event->type() == QEvent::Close && projectDirty &&
        QMessageBox::question(tabs,tr("Pulse project"),tr("Discard unsaved scenarios?"),
                              QMessageBox::Yes | QMessageBox::No,QMessageBox::No) != QMessageBox::Yes)
    {
        event->ignore();
        return true;
    }
    return QObject::eventFilter(watched,event);
}

void SolidPages::manageProject()
{
    QDialog dialog(tabs);
    dialog.setWindowTitle(tr("Pulse project"));
    dialog.resize(890,420);
    auto* layout = new QVBoxLayout(&dialog);
    auto* bar = new QHBoxLayout;
    layout->addLayout(bar);
    auto* table = new QTableWidget(0,7);
    table->setObjectName("scenarios");
    table->setHorizontalHeaderLabels({tr("Scenario"), tr("Nodes"), "μ (Pa s)", "t (s)",
        "Q (mL/min)", "WSS (Pa)", tr("Outlet pressure (mmHg) / error")});
    table->setSelectionBehavior(QAbstractItemView::SelectRows);
    table->setSelectionMode(QAbstractItemView::SingleSelection);
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    layout->addWidget(table);
    auto* batch = new QHBoxLayout;
    layout->addLayout(batch);
    batch->addWidget(new QLabel(tr("Concurrent workers")));
    auto* workers = new QSpinBox;
    workers->setRange(1,32);
    workers->setValue(2);
    batch->addWidget(workers);
    batch->addStretch();
    enum Action { Open, Save, Add, Copy, Rename, Remove, Run };
    const QStringList actions{tr("Open project"),tr("Save as"),tr("Add current"),tr("Copy and edit viscosity"),
                              tr("Rename"),tr("Remove"),tr("Run all")};
    for (int i = 0; i < actions.size(); ++i)
    {
        auto* button = new QPushButton(actions[i]);
        button->setObjectName(QString("projectAction%1").arg(i));
        (i == Run ? batch : bar)->addWidget(button);
        connect(button,&QPushButton::clicked,&dialog,[&dialog,i] { dialog.done(i+1); });
    }
    int row = 0;
    for (;;)
    {
        table->setRowCount(int(project.size()));
        for (int i = 0; i < int(project.size()); ++i)
        {
            const auto& item = project[i];
            QStringList cells{item.name,QString::number(item.mesh.points.size()),QString::number(item.viscosity),
                               {},{},{},translatedError(item.error.toStdString())};
            if (!item.result.empty())
            {
                cells[3] = QString::number(item.result[0]);
                cells[4] = QString::number(item.result[1]*60e6);
                cells[5] = QString::number(item.result[2]);
                QStringList values;
                for (std::size_t j = 3; j < item.result.size(); ++j)
                    values << QString::number(item.result[j]/pascalsPerMmHg,'g',9);
                cells[6] = values.join(", ");
            }
            for (int j = 0; j < cells.size(); ++j)
                table->setItem(i,j,new QTableWidgetItem(cells[j]));
        }
        if (!project.empty())
            table->selectRow(std::min(row,int(project.size())-1));
        const int action = dialog.exec()-1;
        if (action < 0)
            return;
        row = table->currentRow();
        try
        {
            if (action == Open)
            {
                const auto path = QFileDialog::getOpenFileName(tabs,actions[Open],{},"BioVascular (*.bvp)");
                if (path.isEmpty()) continue;
                if (projectDirty && QMessageBox::question(tabs,actions[Open],tr("Discard unsaved scenarios?")) != QMessageBox::Yes)
                    continue;
                project = loadProject(path);
                row = 0;
                projectDirty = false;
                continue;
            }
            if (action == Save)
            {
                const auto path = QFileDialog::getSaveFileName(tabs,actions[Save],"pulse.bvp","BioVascular (*.bvp)");
                if (!path.isEmpty())
                {
                    saveProject(path,project);
                    projectDirty = false;
                }
                continue;
            }
            if ((action == Add || action == Copy) && project.size() >= 1024)
                throw std::runtime_error("Project scenario limit reached");
            if (action == Add)
            {
                if (source.points.empty()) throw std::invalid_argument("Empty tetrahedral mesh");
                row = int(project.size());
                project.push_back({tr("Scenario %1").arg(row+1),inMetres(source),traction->value()*pascalsPerMmHg,
                                   viscosity->value(),density->value(),outletPressures(),configuredPulse()});
            }
            else if (row < 0 || row >= int(project.size()))
                continue;
            else if (action == Remove)
                project.erase(project.begin()+row);
            else if (action == Rename)
            {
                const auto name = QInputDialog::getText(tabs,actions[Rename],tr("Scenario"),QLineEdit::Normal,
                                                       project[row].name).trimmed();
                if (name.isEmpty()) continue;
                project[row].name = name;
            }
            else if (action == Copy)
            {
                bool ok = false;
                const double mu = QInputDialog::getDouble(tabs,actions[Copy],"μ (Pa s)",project[row].viscosity,
                                                         1e-9,1e6,9,&ok);
                if (!ok) continue;
                auto copy = project[row];
                copy.name += tr(" (copy)");
                copy.viscosity = mu;
                copy.result.clear();
                copy.error.clear();
                row = int(project.size());
                project.push_back(std::move(copy));
            }
            else if (action == Run)
            {
                QScopedValueRollback<bool> guard(solving,true);
                SolveDialog progress(tabs);
                bio::SolveProgress state;
                progress.show();
                auto task = std::async(std::launch::async,runProject,std::ref(project),workers->value(),std::ref(state));
                while (task.wait_for(std::chrono::milliseconds(50)) != std::future_status::ready)
                {
                    QCoreApplication::processEvents();
                    state.cancelled = progress.cancelled;
                    progress.label->setText(tr("Completed %1 / %2").arg(state.timeStep.load()).arg(project.size()));
                }
                task.get();
            }
            projectDirty = true;
        }
        catch (const std::exception& e)
        {
            QMessageBox::warning(tabs,dialog.windowTitle(),translatedError(e.what()));
        }
    }
}

bio::PulseSettings SolidPages::configuredPulse() const
{
    auto pulse = pulseSettings();
    if (bloodModel->isChecked())
        pulse.blood = bio::CarreauYasuda{zeroViscosity->value(), timeConstant->value(),
                                         powerIndex->value(), shape->value()};
    if (!fluidOnly && dynamicWall->isChecked())
    {
        pulse.wall = bio::DynamicWall{initialRadius*1e-3, young->value()*1e6, poisson->value(), wallDensity->value()};
        pulse.wall->reference = inMetres(boundaryReference);
        pulse.wall->hyperelastic = wallMaterial->currentIndex() == 1;
        pulse.wall->referencePressure = referencePressure->value()*pascalsPerMmHg;
    }
    return pulse;
}

void SolidPages::solvePulse()
{
    const auto pulse = configuredPulse();
    SolveDialog progress(tabs);
    bio::SolveProgress state;
    progress.show();
    auto task = std::async(std::launch::async, bio::solvePulsatile, inMetres(source),
                           traction->value()*pascalsPerMmHg, outletPressures(),
                           viscosity->value(), density->value(), pulse, &state);
    while (task.wait_for(std::chrono::milliseconds(50)) != std::future_status::ready)
    {
        QCoreApplication::processEvents();
        state.cancelled = progress.cancelled;
        if (pulse.wall)
            progress.label->setText(tr("Step %1, wall iteration %2, residual %3")
                .arg(state.timeStep.load()).arg(state.wallStep.load()).arg(state.wallResidual.load(), 0, 'g', 3));
        else
            progress.label->setText(tr("Pulsatile flow, step %1").arg(state.timeStep.load()));
        progress.adjustSize();
    }
    auto samples = task.get();
    if (progress.cancelled)
        throw std::runtime_error("Solve cancelled");
    for (auto& sample : samples)
        toDisplayUnits(sample);
    timeSlider->setRange(0, int(samples.size())-1);
    timeSlider->setValue(0);
    frames = std::move(samples);
}

void SolidPages::drawPulse()
{
    const auto& selected = frames[timeSlider->value()];
    const auto pressure = std::minmax_element(selected.pressure.begin(), selected.pressure.end());
    summary->setText(tr("Time %1 s   (%2/%3)\nFlow (mL/min)  %4\nPressure (mmHg)  %5 to %6\nPeak WSS (Pa)  %7")
        .arg(selected.time, 0, 'g', 6).arg(timeSlider->value()+1).arg(int(frames.size()))
        .arg(selected.inletFlow).arg(*pressure.first, 0, 'f', 5).arg(*pressure.second, 0, 'f', 5)
        .arg(*std::max_element(selected.shearMagnitude.begin(), selected.shearMagnitude.end())));

    for (std::size_t j = 0; j < selected.arteries.size(); ++j)
    {
        const auto& line = selected.arteries[j];
        if (!line.pressure.empty())
            summary->setText(summary->text() + tr("\n1D %1: %2 mmHg, %3 mL/min")
                .arg(arteryTable->verticalHeaderItem(int(j))->text())
                .arg((line.reference+line.pressure.back())/pascalsPerMmHg,0,'g',5)
                .arg(line.flow.back()*60e6,0,'g',5));
    }
    if (selected.wallIterations)
    {
        double peak = 0;
        for (const auto& u : selected.wallDisplacement)
            peak = std::max(peak, u.norm());
        summary->setText(summary->text() + tr("\nWall %1 mm, iterations %2, residual %3")
            .arg(peak, 0, 'g', 4).arg(selected.wallIterations).arg(selected.wallResidual, 0, 'g', 3));
    }
    const auto& cycle = frames.back().cycle;
    QString status = tr("One cycle only, periodicity unknown");
    if (cycle.relativeFlowError)
    {
        const double flowError = *cycle.relativeFlowError;
        const double pressureError = *cycle.relativePressureError;
        status = std::max(flowError, pressureError) <= 0.01 ? tr("Port cycles converged") : tr("Port cycles not converged");
        status += tr("\nFlow %1%   Pressure %2%").arg(100*flowError, 0, 'g', 3).arg(100*pressureError, 0, 'g', 3);
    }
    summary->setText(summary->text() + "\n" + status + tr("\nLast cycle indices: TAWSS, OSI, RRT"));
    for (std::size_t i = 0; i < selected.sections.size(); ++i)
    {
        const auto& section = selected.sections[i];
        if (section.area > 0)
            summary->setText(summary->text() + tr("\n%1: %2 mm², %3 mmHg")
                .arg(i == 0 ? tr("Inlet") : tr("Outlet %1").arg(section.tag))
                .arg(section.area, 0, 'g', 4).arg(section.pressure, 0, 'f', 5));
    }

    // Plot saved samples at physical times. The last interval may be shorter.
    double low = 0, high = 0;
    for (const auto& sample : frames)
    {
        low = std::min(low, sample.inletFlow);
        high = std::max(high, sample.inletFlow);
    }
    if (high == low)
        high = 1;
    QPixmap chart(260, 142);
    chart.fill(Qt::transparent);
    QPainter painter(&chart);
    auto font = curve->font();
    font.setPixelSize(14);
    painter.setFont(font);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(curve->palette().text().color());
    painter.drawText(4, 16, tr("Flow (mL/min)"));
    painter.drawText(0, 38, QString::number(high, 'g', 3));
    painter.drawText(0, 115, QString::number(low, 'g', 3));
    painter.drawText(50, 136, "0");
    painter.drawText(100, 116, 154, 24, Qt::AlignRight | Qt::AlignVCenter,
                     QString::number(frames.back().time, 'g', 5) + " s");
    painter.setPen(curve->palette().mid().color());
    painter.drawLine(54, 32, 54, 110);
    const double zero = 110 + 78*low/(high-low);
    painter.drawLine(QPointF(54, zero), QPointF(251, zero));
    QPolygonF line;
    for (const auto& sample : frames)
        line << QPointF(54 + 197*sample.time/frames.back().time, zero - 78*sample.inletFlow/(high-low));
    painter.setPen(QPen(QColor("#197ec7"), 2));
    painter.drawPolyline(line);
    painter.setBrush(QColor("#ed7624"));
    painter.setPen(Qt::NoPen);
    painter.drawEllipse(line[timeSlider->value()], 4, 4);
    painter.end();
    curve->setPixmap(chart);
}

void SolidPages::solve()
{
    QScopedValueRollback<bool> guard(solving, true);
    invalidate();
    try
    {
        if (mode->currentIndex() == pulseMode)
            solvePulse();
        else if (fluidOnly)
        {
            const auto mesh = inMetres(source);
            const auto inlet = traction->value()*pascalsPerMmHg;
            auto steady = mode->currentIndex() == 1 ?
                bio::solveStokes(mesh, inlet, outletPressures(), viscosity->value()) :
                bio::solveNavierStokes(mesh, inlet, outletPressures(), viscosity->value(), density->value());
            toDisplayUnits(steady);
            timeSlider->setRange(0, 0);
            frames.push_back(std::move(steady));
        }
        else if (isHollow())
        {
            SolveDialog progress(tabs);
            const auto magnet = magneticInput();
            const auto reference = inMetres(boundaryReference);
            auto first = solveGeometry(inMetres(original), reference, magnet, progress, tr("Solving original geometry..."));
            originalElectric = std::move(first.electric);
            originalFlow = std::move(first.flow);
            baseline = std::move(first.wall);
            if (source.points == original.points)
            {
                electric = originalElectric;
                flow = originalFlow;
                result = baseline;
            }
            else
            {
                auto current = solveGeometry(inMetres(source), reference, magnet, progress,
                                             tr("Solving current geometry..."));
                electric = std::move(current.electric);
                flow = std::move(current.flow);
                result = std::move(current.wall);
            }
        }
        else
            result = bio::solveTension(source, young->value(), poisson->value(), traction->value(),
                                       clamp->currentIndex() == 0 ? bio::Inlet : bio::Outlet);
    }
    catch (const std::exception& error)
    {
        solveError = QString::fromUtf8(error.what());
        message->setText(translatedError(error.what()));
        return;
    }

    if (mode->currentIndex() == 3)
        addElectricFields();
    electricPanel->setVisible(!flow.velocity.empty() && mode->currentIndex() != 3);
    tabs->setTabEnabled(resultsPage, true);
    tabs->setCurrentIndex(resultsPage);
}

enum ElectricFieldId { Potential = 1, Electric, Current, Lorentz, Heat };

void SolidPages::clearElectric()
{
    if (field->currentData().isValid())
        field->setCurrentIndex(2);
    while (field->count() && field->itemData(field->count()-1).isValid())
        field->removeItem(field->count()-1);
    electric = {};
    originalElectric = {};
    electricMessage->setText(tr("Insulated wall and ends. Inlet centre = 0 V."));
}

static bio::ElectromagneticResult electricForFlow(const bio::FlowResult& displayed,
                                                 const Eigen::Vector3d& magnetic, double sigma)
{
    // The results page stores mesh coordinates in mm and velocities in cm/s.
    auto velocity = displayed.velocity;
    for (auto& v : velocity)
        v *= 0.01;
    return bio::solveElectromagnetics(inMetres(displayed.lumen), velocity, magnetic, sigma);
}

void SolidPages::solveElectric()
{
    clearElectric();
    const Eigen::Vector3d magnetic(bx->value(), by->value(), bz->value());
    try
    {
        originalElectric = electricForFlow(originalFlow, magnetic, conductivity->value());
        electric = source.points == original.points ? originalElectric :
                   electricForFlow(flow, magnetic, conductivity->value());
    }
    catch (const std::exception& error)
    {
        electricMessage->setText(translatedError(error.what()));
        return;
    }
    addElectricFields();
}

void SolidPages::addElectricFields()
{
    field->addItem(tr("Potential (uV)"), Potential);
    field->addItem(tr("Electric field (V/m)"), Electric);
    field->addItem(tr("Current density (A/m2)"), Current);
    field->addItem(tr("Lorentz force density (N/m3)"), Lorentz);
    field->addItem(tr("Joule heating (W/m3)"), Heat);
    field->setCurrentIndex(field->findData(Potential));
}

static double cellValue(const bio::ElectromagneticResult& em, int id, std::size_t i)
{
    switch (id)
    {
    case Electric: return em.electricField[i].norm();
    case Current: return em.currentDensity[i].norm();
    case Lorentz: return em.lorentzForce[i].norm();
    default: return em.jouleDensity[i];
    }
}

void SolidPages::showField()
{
    const bool pulse = !frames.empty();
    if (!pulse && result.displacement.empty())
        return;
    const int index = field->currentIndex() + (pulse ? 2 : 0);
    const bool stress = index == 1;
    const bool initial = !pulse && isHollow() && geometry->currentIndex() == 1;
    const auto& active = initial ? baseline : result;
    const bool fluid = index >= 2;
    const bool speed = index == 2;
    const int emId = field->currentData().toInt();
    const bool averaged = pulse && index >= 5 && index <= 7;
    const bool bloodCells = pulse && index >= 8 && index <= 9 && !frames.front().shearRate.empty();
    const bool wallField = pulse && index >= 8 && !bloodCells;
    if (averaged)
        play->setChecked(false);
    const bool shear = !emId && (index == 4 || averaged);
    const bool emCells = emId >= Electric;
    const auto& em = initial ? originalElectric : electric;
    const auto& selected = pulse ? frames[timeSlider->value()] : initial ? originalFlow : flow;
    play->setVisible(mode->currentIndex() == pulseMode || !fluid);
    animationAction->setVisible(mode->currentIndex() == pulseMode || !fluid);
    animationAction->setEnabled(!pulse || (!averaged && frames.size() > 1));
    scale->setVisible(!fluid);
    play->setEnabled(pulse ? !averaged && frames.size() > 1 : !fluid);
    scale->setEnabled(!fluid);
    vtkNew<vtkDoubleArray> data;
    if (fluid)
    {
        if (!pulse)
            play->setChecked(false);
        if (wallField)
        {
            bio::MeshData solid;
            solid.points = source.points;
            solid.nodeIds = source.nodeIds;
            for (std::size_t i = 0; i < source.cells.size(); ++i)
                if (source.vessel.empty() || source.vessel[i].region == 2)
                {
                    solid.cells.push_back(source.cells[i]);
                    solid.cellIds.push_back(source.cellIds[i]);
                }
            for (std::size_t i = 0; i < solid.points.size(); ++i)
            {
                solid.points[i] += selected.wallDisplacement.at(i);
                data->InsertNextValue(selected.wallDisplacement[i].norm());
            }
            grid = bio::makeGrid(solid);
        }
        else if (shear)
        {
            // Render only the wetted surface. The caps have no wall shear value.
            vtkNew<vtkPolyData> surface;
            vtkNew<vtkPoints> points;
            vtkNew<vtkCellArray> faces;
            const auto& cycle = frames.empty() ? selected.cycle : frames.back().cycle;
            const auto& values = index == 5 ? cycle.tawss : index == 6 ? cycle.osi :
                                 index == 7 ? cycle.rrt : selected.shearMagnitude;
            for (std::size_t node = 0; node < selected.lumen.points.size(); ++node)
            {
                points->InsertNextPoint(selected.lumen.points[node].data());
                data->InsertNextValue(values[node]);
            }
            for (const auto& face : selected.wettedFaces)
            {
                const vtkIdType ids[] = {face[0], face[1], face[2]};
                faces->InsertNextCell(3, ids);
            }
            surface->SetPoints(points);
            surface->SetPolys(faces);
            grid = surface;
        }
        else if (emId == Potential)
        {
            grid = bio::makeGrid(selected.lumen);
            for (double volts : em.potential)
                data->InsertNextValue(volts * 1e6);
        }
        else if (speed || emCells || bloodCells)
        {
            // Each axial layer contains successive sectors. Expose the centreline
            // along mesh faces so the cut follows the tube after cage edits.
            bio::MeshData half;
            half.points = selected.lumen.points;
            half.nodeIds = selected.lumen.nodeIds;
            // Each branch layer has two arcs, both ordered from +Y to -Y.
            const auto groups = selected.lumen.branchPorts.empty() ? bio::tubeLayers : 3 * 2 * bio::branchLayers;
            const auto perLayer = selected.lumen.cells.size() / groups;
            // Imported tets have no layer order. Cut by centroid in the
            // narrowest bounding-box direction and retain original point IDs.
            const bool tagged = !selected.lumen.vessel.empty();
            Eigen::AlignedBox3d bounds;
            Eigen::Index axis = 0;
            if (tagged)
            {
                for (const auto& point : half.points)
                    bounds.extend(point);
                bounds.sizes().minCoeff(&axis);
            }
            for (std::size_t i = 0; i < selected.lumen.cells.size(); ++i)
            {
                if (tagged)
                {
                    double sum = 0;
                    for (auto n : selected.lumen.cells[i])
                        sum += half.points[n][axis];
                    if (sum > 4*bounds.center()[axis])
                        continue;
                }
                else if (i % perLayer >= perLayer/2)
                    continue;
                half.cells.push_back(selected.lumen.cells[i]);
                half.cellIds.push_back(selected.lumen.cellIds[i]);
                if (bloodCells)
                    data->InsertNextValue(index == 8 ? selected.shearRate[i] : selected.apparentViscosity[i]);
                else if (emCells)
                    data->InsertNextValue(cellValue(em, emId, i));
            }
            grid = bio::makeGrid(half);
            if (speed)
                for (const auto& velocity : selected.velocity)
                    data->InsertNextValue(velocity.norm());
        }
        else
        {
            grid = bio::makeGrid(selected.lumen);
            for (double pressure : selected.pressure)
                data->InsertNextValue(pressure);
        }
        if (emCells || bloodCells)
            grid->GetCellData()->SetScalars(data);
        else
            grid->GetPointData()->SetScalars(data);
    }
    else if (!source.vessel.empty())
    {
        const auto& mesh = initial ? original : source;
        bio::MeshData solid;
        solid.points = mesh.points;
        solid.nodeIds = mesh.nodeIds;
        for (std::size_t i = 0; i < mesh.cells.size(); ++i)
            if (mesh.vessel[i].region == 2)
            {
                solid.cells.push_back(mesh.cells[i]);
                solid.cellIds.push_back(mesh.cellIds[i]);
            }
        grid = bio::makeGrid(solid);
    }
    else
        grid = bio::makeGrid(initial ? original : source);
    mapper->SetInputData(grid);
    if (stress)
    {
        for (std::size_t i = 0; i < active.vonMises.size(); ++i)
            if (source.vessel.empty() || source.vessel[i].region == 2)
                data->InsertNextValue(active.vonMises[i]);
        grid->GetCellData()->SetScalars(data);
    }
    else if (!fluid)
    {
        for (const auto& u : active.displacement)
            data->InsertNextValue(u.norm());
        grid->GetPointData()->SetScalars(data);
    }

    const auto peak = result.peaks();
    double minimum = 0;
    double maximum = data->GetRange()[1];
    if (pulse)
    {
        if (mode->currentIndex() == pulseMode)
            drawPulse();
        else
            summary->setText(tr("Inlet flow (mL/min) %1").arg(selected.inletFlow));
        // Keep the same colour scale throughout playback, including reverse flow.
        minimum = speed || shear || bloodCells || wallField ? 0 : selected.pressure.front();
        if (averaged)
        {
            maximum = 0;
            for (vtkIdType i = 0; i < data->GetNumberOfTuples(); ++i)
                if (std::isfinite(data->GetValue(i)))
                    maximum = std::max(maximum, data->GetValue(i));
        }
        for (const auto& sample : frames)
        {
            if (averaged)
                break;
            if (bloodCells)
            {
                const auto& values = index == 8 ? sample.shearRate : sample.apparentViscosity;
                maximum = std::max(maximum, *std::max_element(values.begin(), values.end()));
            }
            else if (wallField)
            {
                for (const auto& u : sample.wallDisplacement)
                    maximum = std::max(maximum, u.norm());
            }
            else if (speed)
            {
                for (const auto& u : sample.velocity)
                    maximum = std::max(maximum, u.norm());
            }
            else if (shear)
                maximum = std::max(maximum, *std::max_element(sample.shearMagnitude.begin(), sample.shearMagnitude.end()));
            else
            {
                const auto limits = std::minmax_element(sample.pressure.begin(), sample.pressure.end());
                minimum = std::min(minimum, *limits.first);
                maximum = std::max(maximum, *limits.second);
            }
        }
        if (minimum == maximum)
            minimum = 0;
    }
    else if (isHollow())
    {
        const auto before = baseline.peaks();
        summary->setText(tr("Peak values     Original  ->  Current\nDisplacement (mm)   %1  ->  %2\nvon Mises (kPa)   %3  ->  %4")
            .arg(before[0]).arg(peak[0]).arg(before[1]).arg(peak[1]));
        if (!flow.velocity.empty())
            summary->setText(summary->text() + tr("\nFlow rate (mL/min)   %1  ->  %2")
                .arg(originalFlow.inletFlow).arg(flow.inletFlow));
        if (selected.iterations)
            summary->setText(summary->text() + tr("\nSelected: rigid to coupled flow (mL/min)   %1 -> %2\nCoupling steps %3   Residual %4\nLast Picard steps %5")
                .arg(selected.rigidFlow).arg(selected.inletFlow).arg(selected.iterations)
                .arg(selected.residual, 0, 'g', 3).arg(selected.picardIterations));
        if (!em.potential.empty())
        {
            const auto limits = std::minmax_element(em.potential.begin(), em.potential.end());
            electricMessage->setText(tr("Potential span %1 uV   Joule power %2 W")
                .arg((*limits.second-*limits.first)*1e6, 0, 'g', 5).arg(em.joulePower, 0, 'g', 5));
        }
        if (mode->currentIndex() == 3)
            summary->setText(summary->text() + tr("\nVelocity residual %1   Force residual %2\n")
                .arg(selected.velocityResidual, 0, 'g', 3).arg(selected.forceResidual, 0, 'g', 3)
                + electricMessage->text());
        if (emId)
        {
            // Use a shared scale across both geometries, centred on zero for signed potential.
            for (const auto* values : {&electric, &originalElectric})
            {
                if (emId == Potential)
                    for (double volts : values->potential)
                        maximum = std::max(maximum, std::abs(volts)*1e6);
                else
                    for (std::size_t i = 0; i < values->jouleDensity.size(); ++i)
                        maximum = std::max(maximum, cellValue(*values, emId, i));
            }
            if (emId == Potential)
                minimum = -maximum;
        }
        else if (!fluid)
            maximum = std::max(before[stress], peak[stress]);
        else if (shear)
        {
            const auto& other = (initial ? flow : originalFlow).shearMagnitude;
            maximum = std::max(maximum, *std::max_element(other.begin(), other.end()));
        }
        else if (speed)
        {
            for (const auto& u : (initial ? flow : originalFlow).velocity)
                maximum = std::max(maximum, u.norm());
        }
        else
        {
            const auto& other = (initial ? flow : originalFlow).pressure;
            const auto limits = std::minmax_element(other.begin(), other.end());
            minimum = std::min(data->GetRange()[0], *limits.first);
            maximum = std::max(maximum, *limits.second);
            if (maximum == minimum)
                minimum = 0;
        }
    }
    else
        summary->setText(tr("Max displacement   %1 (length)\nMax von Mises   %2 (stress)")
            .arg(peak[0]).arg(peak[1]));
    // Avoid magnifying round-off in a uniform stress field.
    if (!selected.lumen.vessel.empty())
        for (std::size_t i = 1; i < selected.sections.size(); ++i)
            summary->setText(summary->text() + tr("\nOutlet %1 (mL/min) %2")
                .arg(selected.sections[i].tag).arg(selected.sections[i].flow, 0, 'g', 5));
    if (!selected.lumen.branchPorts.empty())
        summary->setText(summary->text() + tr("\nLeft outlet (mL/min)   %1\nRight outlet (mL/min)   %2")
            .arg(selected.leftFlow, 0, 'g', 5).arg(selected.rightFlow, 0, 'g', 5));
    const auto* range = data->GetRange();
    const double high = maximum > minimum ? maximum : 1;
    const double low = !isHollow() && range[0] < high * 0.999 ? range[0] : minimum;
    vtkNew<vtkColorTransferFunction> colors;
    colors->SetNanColor(0.6, 0.6, 0.6);
    colors->AddRGBPoint(low, 0.12, 0.32, 0.86);
    if (emId == Potential && maximum > 0)
        colors->AddRGBPoint(0, 0.97, 0.97, 0.97);
    else
    {
        colors->AddRGBPoint(low + 0.33 * (high - low), 0.06, 0.82, 0.82);
        colors->AddRGBPoint(low + 0.67 * (high - low), 1, 0.86, 0.22);
    }
    colors->AddRGBPoint(high, 0.92, 0.16, 0.08);
    mapper->SetLookupTable(colors);
    mapper->SetScalarMode(stress || emCells || bloodCells ? VTK_SCALAR_MODE_USE_CELL_DATA : VTK_SCALAR_MODE_USE_POINT_DATA);
    mapper->UseLookupTableScalarRangeOn();
    mapper->ScalarVisibilityOn();
    legend->SetPosition(emId ? 0.73 : 0.79, 0.12);
    legend->SetWidth(emId ? 0.25 : 0.19);
    legend->SetLabelFormat(index == 3 ? "%.4f" : "%.3g");
    if (emId)
    {
        static const char* titles[] = {"", "Phi (uV)", "E (V/m)", "J (A/m2)", "F (N/m3)", "Q (W/m3)"};
        legend->SetTitle(titles[emId]);
    }
    else if (bloodCells)
        legend->SetTitle(index == 8 ? "Rate (1/s)" : "Mu (Pa s)");
    else if (wallField)
        legend->SetTitle("|u| (mm)");
    else if (averaged)
        legend->SetTitle(field->currentText().toUtf8().constData());
    else if (fluid)
        legend->SetTitle(shear ? "WSS (Pa)" : speed ? "|v| (cm/s)" : "p (mmHg)");
    else if (isHollow())
        legend->SetTitle(stress ? "VM (kPa)" : "|u| (mm)");
    else
        legend->SetTitle(stress ? "von Mises" : "|u|");
    legend->SetLookupTable(colors);
    legend->SetVisibility(maximum > minimum);
    showFrame();
}

void SolidPages::showFrame()
{
    if (!grid)
        return;
    if (!frames.empty() || field->currentIndex() >= 2)
    {
        renderer->ResetCameraClippingRange();
        renderer->GetRenderWindow()->Render();
        return;
    }
    // Animate the static solution on the display copy only. Colors stay at full load.
    const double phase = timer.isActive() ? 0.5 - 0.5 * std::cos(frame * std::numbers::pi / 45) : 1;
    auto* points = grid->GetPoints();
    const bool initial = isHollow() && geometry->currentIndex() == 1;
    const auto& coords = initial ? original.points : source.points;
    const auto& u = initial ? baseline.displacement : result.displacement;
    for (std::size_t i = 0; i < source.points.size(); ++i)
    {
        const Eigen::Vector3d p = coords[i] + phase * scale->value() * u[i];
        points->SetPoint(i, p.data());
    }
    points->Modified();
    renderer->ResetCameraClippingRange();
    renderer->GetRenderWindow()->Render();
}

void SolidPages::animate(bool playing)
{
    play->setText(playing ? tr("Stop animation") : animationAction->text());
    frame = 0;
    if (playing)
        timer.start(frames.empty() ? 33 : 120);
    else
        timer.stop();
    showFrame();
}

void SolidPages::advance()
{
    if (!frames.empty())
    {
        timeSlider->setValue((timeSlider->value()+1) % int(frames.size()));
        return;
    }
    frame = (frame + 1) % 90;
    showFrame();
}
