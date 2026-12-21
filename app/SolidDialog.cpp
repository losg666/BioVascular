#include "SolidDialog.h"
#include "TubeSample.h"
#include "VtkMesh.h"
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QLabel>
#include <QPushButton>
#include <QVBoxLayout>
#include <QVTKOpenGLNativeWidget.h>
#include <vtkActor.h>
#include <vtkCamera.h>
#include <vtkCellData.h>
#include <vtkColorTransferFunction.h>
#include <vtkDataSetMapper.h>
#include <vtkDoubleArray.h>
#include <vtkGenericOpenGLRenderWindow.h>
#include <vtkPointData.h>
#include <vtkPointSet.h>
#include <vtkPoints.h>
#include <vtkProperty.h>
#include <vtkRenderer.h>
#include <vtkScalarBarActor.h>
#include <vtkTextProperty.h>
#include <cmath>
#include <numbers>

SolidDialog::SolidDialog(QWidget* parent, const bio::MeshData* mesh, const PressureSample* sample)
    : QDialog(parent), source(mesh ? *mesh : bio::makeHollowTube(1, 0.2)), grid(bio::makeGrid(source))
{
    setObjectName("solidDialog");
    setFont(parent->font());
    const bool tension = mesh && !sample;
    setWindowTitle(tension ? "Solid tube | Static linear elasticity" : "Hollow tube | Internal pressure");
    resize(1100, tension ? 700 : 800);
    auto* layout = new QHBoxLayout(this);
    auto* view = new QVTKOpenGLNativeWidget;
    layout->addWidget(view, 1);
    view->setRenderWindow(window);
    window->AddRenderer(renderer);
    renderer->SetBackground(0.06, 0.10, 0.16);
    mapper->SetInputData(grid);
    mapper->ScalarVisibilityOff();
    vtkNew<vtkActor> actor;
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
    renderer->GetActiveCamera()->SetPosition(1.5, -2, tension ? 1.2 : 2.2);
    renderer->GetActiveCamera()->SetViewUp(0, 0, 1);
    renderer->ResetCamera();
    renderer->GetActiveCamera()->Zoom(0.85);

    auto* panel = new QVBoxLayout;
    layout->addLayout(panel);
    panel->addWidget(new QLabel("<b>Material and loading</b>"));
    auto* inputs = new QFormLayout;
    panel->addLayout(inputs);
    young = new QDoubleSpinBox;
    young->setDecimals(3);
    young->setRange(0.001, 1e9);
    young->setValue(sample ? sample->young : 1000);
    poisson = new QDoubleSpinBox;
    poisson->setDecimals(3);
    poisson->setRange(-0.99, 0.49);
    poisson->setSingleStep(0.01);
    poisson->setValue(sample ? sample->poisson : 0.3);
    traction = new QDoubleSpinBox;
    traction->setObjectName("traction");
    traction->setDecimals(3);
    traction->setRange(tension ? -1e6 : 0, 1e6);
    traction->setValue(sample ? sample->pressure : tension ? 10 : 2);
    if (!mesh)
    {
        radius = new QDoubleSpinBox;
        thickness = new QDoubleSpinBox;
        radius->setObjectName("innerRadius");
        thickness->setObjectName("wallThickness");
        radius->setRange(0.1, 5);
        thickness->setRange(0.01, 2);
        radius->setValue(1);
        thickness->setValue(0.2);
        inputs->addRow("Inner radius", radius);
        inputs->addRow("Wall thickness", thickness);
        for (auto* box : {radius, thickness})
        {
            box->setSingleStep(0.05);
            box->setKeyboardTracking(false);
            connect(box, qOverload<double>(&QDoubleSpinBox::valueChanged), this, &SolidDialog::rebuildTube);
        }
    }
    inputs->addRow("Young's modulus", young);
    inputs->addRow("Poisson ratio", poisson);
    if (tension)
    {
        clamp = new QComboBox;
        clamp->addItems({"Inlet (min Z)", "Outlet (max Z)"});
        inputs->addRow("Fixed XYZ", clamp);
        inputs->addRow("Axial traction", traction);
        panel->addWidget(new QLabel("Opposite end loaded, wall free.\nPositive pulls, negative compresses.\nUse the same stress unit for E and load."));
        connect(clamp, qOverload<int>(&QComboBox::currentIndexChanged), this, &SolidDialog::invalidate);
    }
    else
    {
        inputs->addRow("Internal pressure", traction);
        panel->addWidget(new QLabel("Length 6, both ends fixed XYZ.\nInner wall loaded, outer wall free.\nUse the same unit for E and pressure."));
    }
    auto* run = new QPushButton("Solve");
    run->setObjectName("runSolid");
    panel->addWidget(run);
    panel->addSpacing(16);
    panel->addWidget(new QLabel("<b>Full-load results</b>"));
    if (sample)
    {
        initialRadius = sample->radius;
        original = bio::makeHollowTube(sample->radius, sample->thickness);
        geometry = new QComboBox;
        geometry->setObjectName("resultGeometry");
        geometry->addItems({"Current geometry", "Original geometry"});
        panel->addWidget(geometry);
        connect(geometry, qOverload<int>(&QComboBox::currentIndexChanged), this, &SolidDialog::showField);
    }
    field = new QComboBox;
    field->setObjectName("solidField");
    field->addItems({"Displacement magnitude", "von Mises stress"});
    panel->addWidget(field);
    summary = new QLabel;
    summary->setObjectName("solidSummary");
    summary->setMinimumHeight(3 * fontMetrics().lineSpacing());
    summary->setMinimumWidth(260);
    panel->addWidget(summary);
    scale = new QDoubleSpinBox;
    scale->setRange(0, 1000);
    scale->setValue(5);
    scale->setPrefix("Deformation scale   ");
    scale->setSuffix(" x");
    panel->addWidget(scale);
    play = new QPushButton("Animate deformation");
    play->setObjectName("playSolid");
    play->setCheckable(true);
    panel->addWidget(play);
    panel->addStretch();
    if (!mesh)
    {
        auto* edit = new QPushButton("Use in main view");
        edit->setObjectName("editHollowTube");
        edit->setAutoDefault(false);
        panel->addWidget(edit);
        connect(edit, &QPushButton::clicked, this, &QDialog::accept);
    }
    auto* close = new QPushButton("Close");
    panel->addWidget(close);
    connect(close, &QPushButton::clicked, this, &QDialog::reject);
    connect(run, &QPushButton::clicked, this, &SolidDialog::solve);
    connect(play, &QPushButton::toggled, this, &SolidDialog::animate);
    connect(&timer, &QTimer::timeout, this, &SolidDialog::advance);
    connect(field, qOverload<int>(&QComboBox::currentIndexChanged), this, &SolidDialog::showField);
    connect(scale, qOverload<double>(&QDoubleSpinBox::valueChanged), this, &SolidDialog::showFrame);
    for (auto* input : {young, poisson, traction})
        connect(input, qOverload<double>(&QDoubleSpinBox::valueChanged), this, &SolidDialog::invalidate);
    invalidate();
}

SolidDialog::~SolidDialog() = default;

PressureSample SolidDialog::pressureSample() const
{
    return {radius->value(), thickness->value(), young->value(), poisson->value(), traction->value()};
}

void SolidDialog::rebuildTube()
{
    invalidate();
    source = bio::makeHollowTube(radius->value(), thickness->value());
    grid = bio::makeGrid(source);
    mapper->SetInputData(grid);
    renderer->ResetCamera();
    window->Render();
}

void SolidDialog::invalidate()
{
    play->setChecked(false);
    play->setEnabled(false);
    scale->setEnabled(false);
    field->setEnabled(false);
    if (geometry)
        geometry->setEnabled(false);
    summary->setText("Solve to display results.");
    if (result.displacement.empty())
        return;
    result = {};
    baseline = {};
    grid = bio::makeGrid(source);
    mapper->SetInputData(grid);
    mapper->ScalarVisibilityOff();
    legend->VisibilityOff();
    renderer->ResetCameraClippingRange();
    window->Render();
}

void SolidDialog::solve()
{
    invalidate();
    try
    {
        if (geometry)
        {
            baseline = bio::solvePressure(original, initialRadius, young->value(), poisson->value(), traction->value());
            result = source.points == original.points ? baseline :
                bio::solvePressure(source, initialRadius, young->value(), poisson->value(), traction->value(), &original);
        }
        else if (radius)
            result = bio::solvePressure(source, radius->value(), young->value(), poisson->value(), traction->value());
        else
            result = bio::solveTension(source, young->value(), poisson->value(), traction->value(),
                                       clamp->currentIndex() == 0 ? bio::Inlet : bio::Outlet);
    }
    catch (const std::exception& error)
    {
        summary->setText(QString::fromUtf8(error.what()));
        return;
    }

    if (geometry)
        geometry->setEnabled(true);
    play->setEnabled(true);
    scale->setEnabled(true);
    field->setEnabled(true);
    showField();
}

void SolidDialog::showField()
{
    if (result.displacement.empty())
        return;
    const bool stress = field->currentIndex() == 1;
    const bool initial = geometry && geometry->currentIndex() == 1;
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
    if (geometry)
    {
        const auto before = baseline.peaks();
        summary->setText(QString("Peak values     Original  ->  Current\nDisplacement   %1  ->  %2\nvon Mises         %3  ->  %4")
            .arg(before[0]).arg(peak[0]).arg(before[1]).arg(peak[1]));
        maximum = std::max(before[stress], peak[stress]);
    }
    else
        summary->setText(QString("Max displacement   %1 (length)\nMax von Mises   %2 (stress)")
            .arg(peak[0]).arg(peak[1]));
    // Avoid magnifying round-off in a uniform stress field.
    const auto* range = data->GetRange();
    const double high = maximum > 0 ? maximum : 1;
    const double low = !geometry && range[0] < high * 0.999 ? range[0] : 0;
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

void SolidDialog::showFrame()
{
    // Animate the static solution on the display copy only. Colors stay at full load.
    const double phase = timer.isActive() ? 0.5 - 0.5 * std::cos(frame * std::numbers::pi / 45) : 1;
    auto* points = grid->GetPoints();
    const bool initial = geometry && geometry->currentIndex() == 1;
    const auto& coords = initial ? original.points : source.points;
    const auto& u = initial ? baseline.displacement : result.displacement;
    for (std::size_t i = 0; i < source.points.size(); ++i)
    {
        const Eigen::Vector3d p = coords[i] + phase * scale->value() * u[i];
        points->SetPoint(i, p.data());
    }
    points->Modified();
    renderer->ResetCameraClippingRange();
    window->Render();
}

void SolidDialog::animate(bool playing)
{
    play->setText(playing ? "Stop animation" : "Animate deformation");
    frame = 0;
    if (playing)
        timer.start(33);
    else
        timer.stop();
    showFrame();
}

void SolidDialog::advance()
{
    frame = (frame + 1) % 90;
    showFrame();
}
