#include "SolidPages.h"
#include "Translation.h"
#include "VtkMesh.h"
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QLabel>
#include <QPushButton>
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
    for (auto* input : {young, poisson, traction})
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
    loadLabel->setText(isHollow() ? tr("Internal pressure") : tr("Axial traction"));
    traction->setRange(isHollow() ? 0 : -1e6, 1e6);
    traction->setValue(isHollow() ? 2 : 10);
    description->setText(isHollow()
        ? tr("Both ends fixed XYZ. Pressure on the inner wall only. The outer wall is free.")
        : tr("Opposite end loaded, wall free. Positive pulls, negative compresses."));
    tabs->setTabEnabled(Calculation, true);
}

void SolidPages::invalidate()
{
    if (tabs->currentIndex() == Results)
        tabs->setCurrentIndex(Calculation);
    tabs->setTabEnabled(Results, false);
    result = {};
    baseline = {};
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

void SolidPages::solve()
{
    invalidate();
    try
    {
        if (isHollow())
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

    grid = bio::makeGrid(source);
    mapper->SetInputData(grid);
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
    vtkNew<vtkDoubleArray> data;
    if (stress)
    {
        for (double value : active.vonMises)
            data->InsertNextValue(value);
        grid->GetCellData()->SetScalars(data);
    }
    else
    {
        for (const auto& u : active.displacement)
            data->InsertNextValue(u.norm());
        grid->GetPointData()->SetScalars(data);
    }

    const auto peak = result.peaks();
    double maximum = data->GetRange()[1];
    if (isHollow())
    {
        const auto before = baseline.peaks();
        summary->setText(tr("Peak values     Original  ->  Current\nDisplacement   %1  ->  %2\nvon Mises         %3  ->  %4")
            .arg(before[0]).arg(peak[0]).arg(before[1]).arg(peak[1]));
        maximum = std::max(before[stress], peak[stress]);
    }
    else
        summary->setText(tr("Max displacement   %1 (length)\nMax von Mises   %2 (stress)")
            .arg(peak[0]).arg(peak[1]));
    // Avoid magnifying round-off in a uniform stress field.
    const auto* range = data->GetRange();
    const double high = maximum > 0 ? maximum : 1;
    const double low = !isHollow() && range[0] < high * 0.999 ? range[0] : 0;
    vtkNew<vtkColorTransferFunction> colors;
    colors->AddRGBPoint(low, 0.12, 0.32, 0.86);
    colors->AddRGBPoint(low + 0.33 * (high - low), 0.06, 0.82, 0.82);
    colors->AddRGBPoint(low + 0.67 * (high - low), 1, 0.86, 0.22);
    colors->AddRGBPoint(high, 0.92, 0.16, 0.08);
    mapper->SetLookupTable(colors);
    mapper->SetScalarMode(stress ? VTK_SCALAR_MODE_USE_CELL_DATA : VTK_SCALAR_MODE_USE_POINT_DATA);
    mapper->UseLookupTableScalarRangeOn();
    mapper->ScalarVisibilityOn();
    legend->SetTitle(stress ? "von Mises" : "|u|");
    legend->SetLookupTable(colors);
    legend->SetVisibility(maximum > 0);
    showFrame();
}

void SolidPages::showFrame()
{
    if (!grid)
        return;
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
