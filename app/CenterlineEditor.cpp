#include "CenterlineEditor.h"
#include "Translation.h"
#include "TubeFlow.h"
#include <QCheckBox>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QFileDialog>
#include <QFormLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QProgressDialog>
#include <QPushButton>
#include <QRegularExpression>
#include <QSaveFile>
#include <QSpinBox>
#include <QTableWidget>
#include <QVBoxLayout>
#include <algorithm>
#include <cmath>
#include <future>
#include <numbers>
#include <stdexcept>

namespace
{
QStringList columns(const QString& line)
{
    return line.trimmed().split(QRegularExpression(QStringLiteral("[,\\s]+")), Qt::SkipEmptyParts);
}

double number(const QString& text)
{
    bool ok = false;
    const double value = text.toDouble(&ok);
    if (!ok || !std::isfinite(value))
        throw std::invalid_argument("Expected finite numeric values");
    return value;
}

struct ScanRow
{
    double scale, radiusChange;
    std::optional<double> minimumArea, maximumArea, volume, jacobian, flow;
    QString error;
};

std::vector<ScanRow> sweep(const bio::Positions& path, double radius, double thickness, bio::WallLayers grading,
                          std::vector<bio::VesselLesion> lesions, std::size_t selected,
                          const std::vector<double>& scales, double pressurePa, double viscosity,
                          bio::SolveProgress& progress)
{
    const double change = lesions[selected].radiusChange;
    std::vector<ScanRow> rows;
    for (double scale : scales)
    {
        if (progress.cancelled)
            break;
        lesions[selected].radiusChange = change*scale;
        ScanRow row{scale, 100*change*scale};
        try
        {
            auto vessel = bio::makeCenterlineVessel(path, radius, thickness, lesions, grading);
            const auto range = std::ranges::minmax_element(vessel.sections, {}, &bio::VesselSection::area);
            row.minimumArea = range.min->area;
            row.maximumArea = range.max->area;
            row.volume = vessel.lumenVolume;
            row.jacobian = vessel.minimumJacobian;
            if (pressurePa > 0)
            {
                for (auto& point : vessel.mesh.points)
                    point *= 1e-3;
                row.flow = 60e6*bio::solveNavierStokes(vessel.mesh, pressurePa, 0, viscosity, 0, {}, &progress).inletFlow;
            }
        }
        catch (const std::exception& failure)
        {
            row.error = translatedError(failure.what());
        }
        rows.push_back(std::move(row));
        progress.timeStep = int(rows.size());
    }
    return rows;
}

QString numericCell(const std::optional<double>& value)
{
    return value ? QString::number(*value, 'g', 12) : QString{};
}

QString csvField(QString text)
{
    return '"' + text.replace('"', "\"\"") + '"';
}
}

CenterlineEditor::CenterlineEditor(QWidget* parent) : QDialog(parent)
{
    setObjectName("centerlineEditor");
    setWindowTitle(tr("Centerline vessel"));
    auto* layout = new QVBoxLayout(this);
    layout->addWidget(new QLabel(tr("Centerline points (x, y, z in mm), one point per line")));
    centerline = new QPlainTextEdit("0, 0, 0\n0.4, 0, 3\n0.8, 0.4, 6");
    centerline->setObjectName("centerlinePoints");
    centerline->setMaximumHeight(100);
    layout->addWidget(centerline);
    auto* hint = new QLabel(tr("Lesions (center %, full width %, radius change %, optional angle in degrees), one per line. Positive change dilates the lumen."));
    hint->setWordWrap(true);
    layout->addWidget(hint);
    lesions = new QPlainTextEdit("30, 24, 35\n68, 22, -35, 0\n82, 22, -20, 120");
    lesions->setObjectName("vesselLesions");
    lesions->setMaximumHeight(100);
    layout->addWidget(lesions);
    auto* form = new QFormLayout;
    lesionIndex = new QSpinBox;
    lesionIndex->setObjectName("vesselScanLesion");
    lesionIndex->setRange(1, 32);
    scales = new QLineEdit("0, 0.5, 1, 1.5");
    scales->setObjectName("vesselScanScales");
    steadyFlow = new QCheckBox(tr("Solve steady Stokes flow"));
    steadyFlow->setObjectName("vesselScanFlow");
    pressureDrop = new QDoubleSpinBox;
    pressureDrop->setRange(0.001, 1000);
    pressureDrop->setDecimals(3);
    pressureDrop->setValue(1);
    pressureDrop->setEnabled(false);
    connect(steadyFlow, &QCheckBox::toggled, pressureDrop, &QWidget::setEnabled);
    form->addRow(tr("Scan lesion line"), lesionIndex);
    form->addRow(tr("Radius change multipliers"), scales);
    form->addRow(steadyFlow);
    form->addRow(tr("Pressure drop (mmHg)"), pressureDrop);
    layout->addLayout(form);
    error = new QLabel;
    error->setObjectName("centerlineError");
    error->setWordWrap(true);
    layout->addWidget(error);
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Cancel);
    auto* create = buttons->addButton(tr("Create vessel"), QDialogButtonBox::AcceptRole);
    create->setObjectName("acceptCenterline");
    auto* scanButton = buttons->addButton(tr("Run scan"), QDialogButtonBox::ActionRole);
    scanButton->setObjectName("runVesselScan");
    connect(create, &QPushButton::clicked, this, &CenterlineEditor::createVessel);
    connect(scanButton, &QPushButton::clicked, this, &CenterlineEditor::scan);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    layout->addWidget(buttons);
    resize(510, sizeHint().height());
}

void CenterlineEditor::setDimensions(double inside, double wallThickness, double fluidViscosity, bio::WallLayers layers)
{
    radius = inside;
    thickness = wallThickness;
    grading = layers;
    viscosity = fluidViscosity;
    error->clear();
}

bio::CenterlineVessel CenterlineEditor::takeVessel()
{
    return std::move(vessel);
}

bio::Positions CenterlineEditor::readCenterline() const
{
    bio::Positions path;
    for (const auto& line : centerline->toPlainText().split('\n'))
    {
        const auto fields = columns(line);
        if (fields.isEmpty())
            continue;
        if (fields.size() != 3)
            throw std::invalid_argument("Expected x, y, z on each centerline line");
        path.emplace_back(number(fields[0]), number(fields[1]), number(fields[2]));
    }
    return path;
}

std::vector<bio::VesselLesion> CenterlineEditor::readLesions() const
{
    std::vector<bio::VesselLesion> result;
    for (const auto& line : lesions->toPlainText().split('\n'))
    {
        const auto fields = columns(line);
        if (fields.isEmpty())
            continue;
        if (fields.size() != 3 && fields.size() != 4)
            throw std::invalid_argument("Expected center, width, radius change and optional angle on each lesion line");
        bio::VesselLesion lesion{number(fields[0])/100, number(fields[1])/100, number(fields[2])/100};
        if (fields.size() == 4)
            lesion.azimuth = number(fields[3])*std::numbers::pi/180;
        result.push_back(lesion);
    }
    return result;
}

void CenterlineEditor::createVessel()
{
    try
    {
        vessel = bio::makeCenterlineVessel(readCenterline(), radius, thickness, readLesions(), grading);
        accept();
    }
    catch (const std::exception& failure)
    {
        error->setText(translatedError(failure.what()));
    }
}

void CenterlineEditor::scan()
{
    error->clear();
    try
    {
        const auto path = readCenterline();
        auto definitions = readLesions();
        const auto selected = std::size_t(lesionIndex->value()-1);
        if (selected >= definitions.size())
            throw std::invalid_argument("Select an existing lesion for the scan");
        std::vector<double> factors;
        for (const auto& value : columns(scales->text()))
        {
            const double factor = number(value);
            if (factor < 0)
                throw std::invalid_argument("Scan multipliers must be nonnegative");
            factors.push_back(factor);
        }
        if (factors.empty() || factors.size() > 24)
            throw std::invalid_argument("Enter 1 to 24 scan multipliers");

        constexpr double pascalsPerMmHg = 133.322387415;
        const double pressurePa = steadyFlow->isChecked() ? pascalsPerMmHg*pressureDrop->value() : 0;
        std::vector<ScanRow> rows;
        {
            bio::SolveProgress state;
            QProgressDialog progress(tr("Scanning vessel geometry"), tr("Cancel"), 0, int(factors.size()), this);
            progress.setWindowModality(Qt::WindowModal);
            progress.setAutoClose(false);
            progress.setMinimumDuration(0);
            connect(&progress, &QProgressDialog::canceled, &progress, [&state] { state.cancelled = true; });
            auto job = std::async(std::launch::async, sweep, path, radius, thickness, grading, std::move(definitions),
                                  selected, factors, pressurePa, viscosity, std::ref(state));
            progress.show();
            while (job.wait_for(std::chrono::milliseconds(50)) != std::future_status::ready)
            {
                QCoreApplication::processEvents();
                if (!state.cancelled)
                    progress.setValue(state.timeStep.load());
            }
            rows = job.get();
            if (state.cancelled)
                return;
        }

        QDialog results(this);
        results.setWindowTitle(tr("Vessel scan results"));
        auto* layout = new QVBoxLayout(&results);
        auto* table = new QTableWidget(int(rows.size()), 8, &results);
        table->setObjectName("vesselScanResults");
        table->setHorizontalHeaderLabels({tr("Multiplier"), tr("Radius change (%)"), tr("Min area (mm²)"),
            tr("Max area (mm²)"), tr("Volume (mm³)"), tr("Min scaled J"), tr("Flow (mL/min)"), tr("Status")});
        table->setEditTriggers(QAbstractItemView::NoEditTriggers);
        table->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
        layout->addWidget(table);
        QByteArray csv("multiplier,radius_change_pct,min_area_mm2,max_area_mm2,lumen_volume_mm3,min_scaled_j,inlet_flow_ml_min,status\n");
        int i = 0;
        for (const auto& row : rows)
        {
            const QStringList values{numericCell(row.scale), numericCell(row.radiusChange), numericCell(row.minimumArea),
                numericCell(row.maximumArea), numericCell(row.volume), numericCell(row.jacobian), numericCell(row.flow),
                row.error.isEmpty() ? tr("OK") : row.error};
            for (int j = 0; j < values.size(); ++j)
                table->setItem(i, j, new QTableWidgetItem(values[j]));
            QStringList line = values;
            line.last() = csvField(row.error.isEmpty() ? QStringLiteral("OK") : row.error);
            csv += line.join(',').toUtf8() + '\n';
            ++i;
        }
        table->setColumnHidden(6, pressurePa == 0);
        auto* buttons = new QDialogButtonBox(QDialogButtonBox::Close);
        auto* save = buttons->addButton(tr("Export CSV"), QDialogButtonBox::ActionRole);
        save->setObjectName("exportVesselScan");
        auto* saveError = new QLabel;
        saveError->setWordWrap(true);
        layout->addWidget(saveError);
        layout->addWidget(buttons);
        connect(buttons, &QDialogButtonBox::rejected, &results, &QDialog::reject);
        connect(save, &QPushButton::clicked, &results, [&results, &csv, saveError] {
            auto* picker = new QFileDialog(&results, tr("Export vessel scan"), QString{}, "CSV (*.csv)");
            picker->setAttribute(Qt::WA_DeleteOnClose);
            picker->setAcceptMode(QFileDialog::AcceptSave);
            picker->setDefaultSuffix("csv");
            picker->selectFile("vessel-scan.csv");
            connect(picker, &QFileDialog::fileSelected, &results, [csv, saveError](const QString& path) {
                QSaveFile file(path);
                if (!file.open(QIODevice::WriteOnly) || file.write(csv) != csv.size() || !file.commit())
                    saveError->setText(file.errorString());
                else
                    saveError->clear();
            });
            picker->open();
        });
        results.resize(825, 300);
        results.exec();
    }
    catch (const std::exception& failure)
    {
        error->setText(translatedError(failure.what()));
    }
}
