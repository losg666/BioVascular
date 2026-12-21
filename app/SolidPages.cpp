#include "SolidPages.h"
#include "Translation.h"
#include "TubeSample.h"
#include "TubeCoupling.h"
#include <vtkCellArray.h>
#include <vtkPolyData.h>
#include <algorithm>
#include "VtkMesh.h"
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QLabel>
#include <QPushButton>
#include <QProgressDialog>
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

SolidPages::SolidPages(QTabWidget* pages, vtkRenderer* scene, const bio::MeshData& mesh)
    : QObject(pages), tabs(pages), source(mesh), renderer(scene)
{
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
    tabs->addTab(calculation, tr("Calculation"));
    auto* panel = new QVBoxLayout(calculation);
    panel->addWidget(new QLabel(tr("<b>Material and loading</b>")));
    mode = new QComboBox;
    mode->setObjectName("solveMode");
    mode->addItems({tr("Uniform pressure"), tr("Stokes + wall elasticity"), tr("Two-way Navier-Stokes")});
    panel->addWidget(mode);
    auto* inputs = new QFormLayout;
    panel->addLayout(inputs);
    young = new QDoubleSpinBox;
    young->setDecimals(3);
    young->setRange(0.001, 1e9);
    young->setValue(1000);
    poisson = new QDoubleSpinBox;
    poisson->setDecimals(3);
    poisson->setRange(-0.99, 0.49);
    poisson->setSingleStep(0.01);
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
    outlet->setValue(1);
    viscosity = new QDoubleSpinBox;
    viscosity->setObjectName("viscosity");
    viscosity->setDecimals(6);
    viscosity->setRange(1e-6, 1e6);
    viscosity->setValue(1);
    outletLabel = new QLabel(tr("Outlet pressure"));
    viscosityLabel = new QLabel(tr("Dynamic viscosity"));
    inputs->addRow(outletLabel, outlet);
    inputs->addRow(viscosityLabel, viscosity);
    density = new QDoubleSpinBox;
    density->setObjectName("density");
    density->setDecimals(6);
    density->setRange(1e-6, 1e6);
    density->setValue(1);
    densityLabel = new QLabel(tr("Density"));
    inputs->addRow(densityLabel, density);
    description = new QLabel;
    description->setWordWrap(true);
    panel->addWidget(description);
    connect(clamp, qOverload<int>(&QComboBox::currentIndexChanged), this, &SolidPages::invalidate);
    auto* run = new QPushButton(tr("Solve"));
    run->setObjectName("runSolid");
    panel->addWidget(run);
    message = new QLabel;
    message->setWordWrap(true);
    panel->addWidget(message);
    panel->addStretch();

    auto* results = new QWidget;
    tabs->addTab(results, tr("Results"));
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
    panel->addStretch();
    connect(run, &QPushButton::clicked, this, &SolidPages::solve);
    connect(play, &QPushButton::toggled, this, &SolidPages::animate);
    connect(&timer, &QTimer::timeout, this, &SolidPages::advance);
    connect(field, qOverload<int>(&QComboBox::currentIndexChanged), this, &SolidPages::showField);
    connect(scale, qOverload<double>(&QDoubleSpinBox::valueChanged), this, &SolidPages::showFrame);
    connect(mode, qOverload<int>(&QComboBox::currentIndexChanged), this, &SolidPages::updateMode);
    for (auto* input : {young, poisson, traction, outlet, viscosity, density})
        connect(input, qOverload<double>(&QDoubleSpinBox::valueChanged), this, &SolidPages::invalidate);
    invalidate();
}

SolidPages::~SolidPages() = default;

void SolidPages::configure(double innerRadius)
{
    initialRadius = innerRadius;
    original = isHollow() ? source : bio::MeshData{};
    geometry->setVisible(isHollow());
    geometry->setCurrentIndex(0);
    clamp->setVisible(!isHollow());
    clampLabel->setVisible(!isHollow());
    mode->setVisible(isHollow());
    mode->setCurrentIndex(0);
    traction->setRange(isHollow() ? 0 : -1e6, 1e6);
    traction->setValue(isHollow() ? 2 : 10);
    updateMode();
    tabs->setTabEnabled(Calculation, true);
}

void SolidPages::updateMode()
{
    invalidate();
    const bool coupled = mode->currentIndex() > 0;
    const bool twoWay = mode->currentIndex() == 2;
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
        description->setText(tr("Steady flow, no slip. Only pressure loads the wall. Both ends fixed. Viscosity in stress x time."));
        field->addItems({tr("Flow speed (section)"), tr("Fluid pressure")});
        if (twoWay)
        {
            description->setText(tr("Steady two-way coupling. Pressure and shear load the fixed-end wall. Use consistent units."));
            field->addItem(tr("Wall shear stress"));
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
    if (tabs->currentIndex() == Results)
        tabs->setCurrentIndex(Calculation);
    tabs->setTabEnabled(Results, false);
    result = {};
    baseline = {};
    flow = {};
    originalFlow = {};
    mapper->SetInputData(nullptr);
    grid = nullptr;
    message->setText(tr("Use the same stress unit for E and the applied load."));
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

bio::CoupledResult SolidPages::solveGeometry(const bio::MeshData& mesh)
{
    auto task = std::async(std::launch::async, bio::solveCoupledTube, mesh, original, initialRadius,
                           young->value(), poisson->value(), traction->value(), outlet->value(),
                           viscosity->value(), density->value());
    while (task.wait_for(std::chrono::milliseconds(25)) != std::future_status::ready)
        QCoreApplication::processEvents();
    return task.get();
}

// Keep painting while the worker owns its input copies. The modal dialog
// prevents geometry or material edits between the two solves.
class SolveProgress final : public QProgressDialog
{
public:
    using QProgressDialog::QProgressDialog;
    void reject() override {}
};

void SolidPages::solve()
{
    invalidate();
    try
    {
        if (mode->currentIndex() == 2)
        {
            SolveProgress progress(tr("Solving original geometry..."), QString(), 0, 0, tabs);
            progress.setWindowModality(Qt::ApplicationModal);
            progress.setWindowFlag(Qt::WindowCloseButtonHint, false);
            progress.setCancelButton(nullptr);
            progress.show();
            auto first = solveGeometry(original);
            originalFlow = std::move(first.flow);
            baseline = std::move(first.wall);
            if (source.points == original.points)
            {
                flow = originalFlow;
                result = baseline;
            }
            else
            {
                progress.setLabelText(tr("Solving current geometry..."));
                auto current = solveGeometry(source);
                flow = std::move(current.flow);
                result = std::move(current.wall);
            }
        }
        else if (mode->currentIndex() == 1)
        {
            originalFlow = bio::solveStokes(original, traction->value(), outlet->value(), viscosity->value());
            baseline = bio::solveWallPressure(original, initialRadius, young->value(), poisson->value(),
                                               originalFlow.wallPressure, original);
            if (source.points == original.points)
            {
                flow = originalFlow;
                result = baseline;
            }
            else
            {
                flow = bio::solveStokes(source, traction->value(), outlet->value(), viscosity->value());
                result = bio::solveWallPressure(source, initialRadius, young->value(), poisson->value(),
                                                flow.wallPressure, original);
            }
        }
        else if (isHollow())
        {
            baseline = bio::solvePressure(original, initialRadius, young->value(), poisson->value(), traction->value());
            result = source.points == original.points ? baseline :
                bio::solvePressure(source, initialRadius, young->value(), poisson->value(), traction->value(), &original);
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

    tabs->setTabEnabled(Results, true);
    tabs->setCurrentIndex(Results);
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
    const bool shear = field->currentIndex() == 4;
    const auto& selected = initial ? originalFlow : flow;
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
        else if (speed)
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
                }
            grid = bio::makeGrid(half);
            for (const auto& velocity : selected.velocity)
                data->InsertNextValue(velocity.norm());
        }
        else
        {
            grid = bio::makeGrid(selected.lumen);
            for (double pressure : selected.pressure)
                data->InsertNextValue(pressure);
        }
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
        summary->setText(tr("Peak values     Original  ->  Current\nDisplacement   %1  ->  %2\nvon Mises         %3  ->  %4")
            .arg(before[0]).arg(peak[0]).arg(before[1]).arg(peak[1]));
        if (!flow.velocity.empty())
            summary->setText(summary->text() + tr("\nFlow rate   %1  ->  %2")
                .arg(originalFlow.inletFlow).arg(flow.inletFlow));
        if (selected.iterations)
            summary->setText(summary->text() + tr("\nSelected: rigid to coupled flow   %1 -> %2\nCoupling steps %3   Residual %4\nLast Picard steps %5")
                .arg(selected.rigidFlow).arg(selected.inletFlow).arg(selected.iterations)
                .arg(selected.residual, 0, 'g', 3).arg(selected.picardIterations));
        if (!fluid)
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
    colors->AddRGBPoint(low + 0.33 * (high - low), 0.06, 0.82, 0.82);
    colors->AddRGBPoint(low + 0.67 * (high - low), 1, 0.86, 0.22);
    colors->AddRGBPoint(high, 0.92, 0.16, 0.08);
    mapper->SetLookupTable(colors);
    mapper->SetScalarMode(stress ? VTK_SCALAR_MODE_USE_CELL_DATA : VTK_SCALAR_MODE_USE_POINT_DATA);
    mapper->UseLookupTableScalarRangeOn();
    mapper->ScalarVisibilityOn();
    legend->SetTitle(fluid ? (shear ? "WSS" : speed ? "|v|" : "p") : (stress ? "von Mises" : "|u|"));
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
