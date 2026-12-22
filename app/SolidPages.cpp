#include "SolidPages.h"
#include "Translation.h"
#include "TubeSample.h"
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
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include "MagneticScan.h"
#include <QDialog>
#include <limits>
#include <QLineEdit>
#include <QScrollArea>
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
#include <cmath>
#include <numbers>

SolidPages::SolidPages(const WorkbenchContext& context)
    : host(context.host), tabs(context.tabs), source(context.mesh), renderer(context.renderer)
{
    auto* tube = new QFormLayout;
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
    tube->addRow(QCoreApplication::translate("MainWindow", "Inner radius"), radius);
    tube->addRow(QCoreApplication::translate("MainWindow", "Wall thickness"), thickness);
    context.meshTools->addLayout(tube);
    auto* create = new QPushButton(QCoreApplication::translate("MainWindow", "Create hollow tube"));
    create->setObjectName("createHollowTube");
    context.meshTools->addWidget(create);
    connect(create, &QPushButton::clicked, this, &SolidPages::createHollowTube);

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
    panel->addWidget(new QLabel(tr("<b>Material and loading</b>")));
    mode = new QComboBox;
    mode->setObjectName("solveMode");
    mode->addItems({tr("Uniform pressure"), tr("Stokes + wall elasticity"), tr("Two-way Navier-Stokes"),
                    tr("Magnetohydrodynamics and wall elasticity")});
    panel->addWidget(mode);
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
    clamp = new QComboBox;
    clamp->addItems({tr("Inlet (min Z)"), tr("Outlet (max Z)")});
    clampLabel = new QLabel(tr("Fixed XYZ"));
    loadLabel = new QLabel;
    inputs->addRow(clampLabel, clamp);
    inputs->addRow(loadLabel, traction);
    outlet = new QDoubleSpinBox;
    outlet->setObjectName("outletPressure");
    outlet->setDecimals(3);
    outlet->setRange(0, 1e6);
    outlet->setValue(89.99);
    outlet->setSingleStep(0.01);
    outlet->setSuffix(" mmHg");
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
    inputs->addRow(viscosityLabel, viscosity);
    density = new QDoubleSpinBox;
    density->setObjectName("density");
    density->setDecimals(6);
    density->setRange(1e-6, 1e6);
    density->setValue(1050);
    density->setSuffix(QStringLiteral(" kg/m\u00b3"));
    densityLabel = new QLabel(tr("Density"));
    inputs->addRow(densityLabel, density);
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
    panel->addWidget(new QLabel(tr("<b>Full-load results</b>")));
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
    connect(play, &QPushButton::toggled, this, &SolidPages::animate);
    connect(&timer, &QTimer::timeout, this, &SolidPages::advance);
    connect(field, qOverload<int>(&QComboBox::currentIndexChanged), this, &SolidPages::showField);
    connect(scale, qOverload<double>(&QDoubleSpinBox::valueChanged), this, &SolidPages::showFrame);
    connect(mode, qOverload<int>(&QComboBox::currentIndexChanged), this, &SolidPages::updateMode);
    for (auto* input : {young, poisson, traction, outlet, viscosity, density, sigma, magneticX, magneticY, magneticZ})
        connect(input, qOverload<double>(&QDoubleSpinBox::valueChanged), this, &SolidPages::invalidate);
    invalidate();
    tabs->setTabEnabled(calculationPage, false);
}

SolidPages::~SolidPages()
{
    renderer->RemoveActor(actor);
    renderer->RemoveActor2D(legend);
}

void SolidPages::createHollowTube()
{
    const double r = radius->value();
    auto straight = bio::makeHollowTube(r, thickness->value());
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
    if (!host.replaceGeometry(std::move(vessel), profile->currentText(),
                              QCoreApplication::translate("MainWindow", "Wall %1")))
        return;

    // MFEM tags the inner boundary by radius on the straight template only.
    // The original comparison and all integrations use the selected profile.
    boundaryReference = std::move(straight);
    configure(r);
}

void SolidPages::meshReplaced(MeshOrigin origin)
{
    invalidate();
    tabs->setTabEnabled(calculationPage, false);
    if (origin == MeshOrigin::Tube)
        configure(0);
}

bool SolidPages::activatePage(int page)
{
    displayResults(page == resultsPage);
    return page == resultsPage;
}

void SolidPages::configure(double innerRadius)
{
    if (isHollow() != (innerRadius > 0))
    {
        young->setValue(innerRadius > 0 ? 1.2 : 1000);
        poisson->setValue(innerRadius > 0 ? 0.45 : 0.3);
    }
    initialRadius = innerRadius;
    original = isHollow() ? source : bio::MeshData{};
    geometry->setVisible(isHollow());
    geometry->setCurrentIndex(0);
    clamp->setVisible(!isHollow());
    clampLabel->setVisible(!isHollow());
    mode->setVisible(isHollow());
    mode->setCurrentIndex(0);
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
    const bool coupled = mode->currentIndex() > 0;
    const bool twoWay = mode->currentIndex() >= 2;
    magneticPanel->setVisible(mode->currentIndex() == 3);
    scanButton->setVisible(mode->currentIndex() == 3);
    density->setVisible(twoWay);
    densityLabel->setVisible(twoWay);
    while (field->count() > 2)
        field->removeItem(field->count()-1);
    outlet->setVisible(coupled);
    outletLabel->setVisible(coupled);
    viscosity->setVisible(coupled);
    viscosityLabel->setVisible(coupled);
    if (coupled)
    {
        loadLabel->setText(tr("Inlet pressure"));
        description->setText(tr("Steady flow, no slip. Only pressure loads the wall. Both ends fixed."));
        field->addItems({tr("Flow speed (section)"), tr("Fluid pressure")});
        if (twoWay)
        {
            description->setText(tr("Steady two-way coupling. Pressure and shear load the fixed-end wall."));
            field->addItem(tr("Wall shear stress"));
            if (mode->currentIndex() == 3)
                description->setText(tr("Lorentz feedback enabled. Insulated wall and ends."));
        }
        return;
    }
    loadLabel->setText(isHollow() ? tr("Internal pressure") : tr("Axial traction"));
    description->setText(isHollow()
        ? tr("Both ends fixed XYZ. Pressure on the inner wall only. The outer wall is free.")
        : tr("Opposite end loaded, wall free. Positive pulls, negative compresses."));
}

void SolidPages::invalidate()
{
    if (tabs->currentIndex() == resultsPage)
        tabs->setCurrentIndex(calculationPage);
    tabs->setTabEnabled(resultsPage, false);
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

bio::CoupledResult SolidPages::solveGeometry(const bio::MeshData& mesh, const bio::MeshData& reference,
                                            const bio::MagneticField& magnet, SolveDialog& progress,
                                            const QString& title)
{
    constexpr double pascalsPerMmHg = 133.322387415;
    const double radius = initialRadius * 1e-3;
    const double modulus = young->value() * 1e6;
    const double inletPa = traction->value() * pascalsPerMmHg;
    const double outletPa = outlet->value() * pascalsPerMmHg;
    bio::CoupledResult solved;
    if (mode->currentIndex() >= 2)
    {
        bio::SolveProgress state;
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
        solved.wall = bio::solveWallPressure(mesh, radius, modulus, poisson->value(),
                                             solved.flow.wallPressure, reference);
    }
    else
        solved.wall = bio::solvePressure(mesh, radius, modulus, poisson->value(), inletPa, &reference);

    // Convert only after convergence so display units never enter the feedback loop.
    for (auto& u : solved.wall.displacement)
        u *= 1000;
    for (auto& stress : solved.wall.vonMises)
        stress /= 1000;
    auto& fluid = solved.flow;
    for (auto& point : fluid.lumen.points)
        point *= 1000;
    for (auto& v : fluid.velocity)
        v *= 100;
    for (auto& pressure : fluid.pressure)
        pressure /= pascalsPerMmHg;
    for (auto& pressure : fluid.wallPressure)
        pressure /= pascalsPerMmHg;
    constexpr double mlPerMinute = 60e6;
    fluid.inletFlow *= mlPerMinute;
    fluid.outletFlow *= mlPerMinute;
    fluid.rigidFlow *= mlPerMinute;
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

void SolidPages::solve()
{
    invalidate();
    try
    {
        if (isHollow())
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
    if (result.displacement.empty())
        return;
    const bool stress = field->currentIndex() == 1;
    const bool initial = isHollow() && geometry->currentIndex() == 1;
    const auto& active = initial ? baseline : result;
    const bool fluid = field->currentIndex() >= 2;
    const bool speed = field->currentIndex() == 2;
    const int emId = field->currentData().toInt();
    const bool shear = !emId && field->currentIndex() == 4;
    const bool emCells = emId >= Electric;
    const auto& em = initial ? originalElectric : electric;
    const auto& selected = initial ? originalFlow : flow;
    play->setVisible(!fluid);
    animationAction->setVisible(!fluid);
    scale->setVisible(!fluid);
    play->setEnabled(!fluid);
    scale->setEnabled(!fluid);
    vtkNew<vtkDoubleArray> data;
    if (fluid)
    {
        play->setChecked(false);
        if (shear)
        {
            // Render only the wetted surface. The caps have no wall shear value.
            vtkNew<vtkPolyData> surface;
            vtkNew<vtkPoints> points;
            vtkNew<vtkCellArray> faces;
            const vtkIdType sectors = bio::tubeSectors;
            const auto stride = selected.lumen.points.size() / (bio::tubeLayers+1);
            for (std::size_t k = 0; k <= bio::tubeLayers; ++k)
                for (vtkIdType i = 0; i < sectors; ++i)
                {
                    const auto node = (k+1)*stride-sectors+i;
                    points->InsertNextPoint(selected.lumen.points[node].data());
                    data->InsertNextValue(selected.shearMagnitude[node]);
                    if (k == bio::tubeLayers)
                        continue;
                    const vtkIdType a = k*sectors+i, b = k*sectors+(i+1)%sectors;
                    const vtkIdType lower[] = {a, b, b+sectors}, upper[] = {a, b+sectors, a+sectors};
                    faces->InsertNextCell(3, lower);
                    faces->InsertNextCell(3, upper);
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
        else if (speed || emCells)
        {
            // Each axial layer contains successive sectors. Expose the centreline
            // along mesh faces so the cut follows the tube after cage edits.
            bio::MeshData half;
            half.points = selected.lumen.points;
            half.nodeIds = selected.lumen.nodeIds;
            const auto perLayer = selected.lumen.cells.size() / bio::tubeLayers;
            for (std::size_t i = 0; i < selected.lumen.cells.size(); ++i)
                if (i % perLayer < perLayer/2)
                {
                    half.cells.push_back(selected.lumen.cells[i]);
                    half.cellIds.push_back(selected.lumen.cellIds[i]);
                    if (emCells)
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
        if (emCells)
            grid->GetCellData()->SetScalars(data);
        else
            grid->GetPointData()->SetScalars(data);
    }
    else
        grid = bio::makeGrid(initial ? original : source);
    mapper->SetInputData(grid);
    if (stress)
    {
        for (double value : active.vonMises)
            data->InsertNextValue(value);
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
    if (isHollow())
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
    const auto* range = data->GetRange();
    const double high = maximum > 0 ? maximum : 1;
    const double low = !isHollow() && range[0] < high * 0.999 ? range[0] : minimum;
    vtkNew<vtkColorTransferFunction> colors;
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
    mapper->SetScalarMode(stress || emCells ? VTK_SCALAR_MODE_USE_CELL_DATA : VTK_SCALAR_MODE_USE_POINT_DATA);
    mapper->UseLookupTableScalarRangeOn();
    mapper->ScalarVisibilityOn();
    legend->SetPosition(emId ? 0.73 : 0.79, 0.12);
    legend->SetWidth(emId ? 0.25 : 0.19);
    legend->SetLabelFormat(field->currentIndex() == 3 ? "%.4f" : "%.3g");
    if (emId)
    {
        static const char* titles[] = {"", "Phi (uV)", "E (V/m)", "J (A/m2)", "F (N/m3)", "Q (W/m3)"};
        legend->SetTitle(titles[emId]);
    }
    else if (fluid)
        legend->SetTitle(shear ? "WSS (Pa)" : speed ? "|v| (cm/s)" : "p (mmHg)");
    else if (isHollow())
        legend->SetTitle(stress ? "VM (kPa)" : "|u| (mm)");
    else
        legend->SetTitle(stress ? "von Mises" : "|u|");
    legend->SetLookupTable(colors);
    legend->SetVisibility(maximum > 0);
    showFrame();
}

void SolidPages::showFrame()
{
    if (!grid)
        return;
    if (field->currentIndex() >= 2)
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
    play->setText(playing ? tr("Stop animation") : tr("Animate deformation"));
    frame = 0;
    if (playing)
        timer.start(33);
    else
        timer.stop();
    showFrame();
}

void SolidPages::advance()
{
    frame = (frame + 1) % 90;
    showFrame();
}
