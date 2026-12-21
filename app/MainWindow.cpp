#include "MainWindow.h"
#ifdef BIOVASCULAR_BUILD_MFEM
#include "SolidDialog.h"
#endif
#include "MoveNodes.h"
#include "SectionArea.h"
#include "BranchSample.h"
#include "TubeMorph.h"
#include "TubeSample.h"

#include <QAction>
#include <QCloseEvent>
#include <QComboBox>
#include <QDockWidget>
#include <QDoubleSpinBox>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QFont>
#include <QHeaderView>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QSaveFile>
#include <QStatusBar>
#include <QTableWidget>
#include <QToolBar>
#include <QVBoxLayout>
#include <QVTKOpenGLNativeWidget.h>

#include <vtkActor.h>
#include <vtkCamera.h>
#include <vtkCellData.h>
#include <vtkCommand.h>
#include <vtkHandleWidget.h>
#include <vtkPoints.h>
#include <vtkDataSetMapper.h>
#include <vtkGenericOpenGLRenderWindow.h>
#include <vtkPointSet.h>
#include <vtkProperty.h>
#include <vtkRenderer.h>
#include <vtkUnsignedCharArray.h>
#include <vtkUnstructuredGrid.h>
#include <vtkXMLUnstructuredGridWriter.h>
#include <algorithm>

MainWindow::MainWindow()
{
    resize(1240, 800);
#ifdef Q_OS_WIN
    setFont(QFont("Segoe UI", 10));
#endif
    auto* view = new QVTKOpenGLNativeWidget(this);
    setCentralWidget(view);
    view->setRenderWindow(renderWindow);
    renderWindow->AddRenderer(renderer);
    renderer->SetBackground(0.06, 0.10, 0.16);
    model->SetMapper(mapper);
    model->VisibilityOff();
    model->GetProperty()->SetColor(0.20, 0.76, 0.73);
    model->GetProperty()->EdgeVisibilityOn();
    model->GetProperty()->SetEdgeColor(0.09, 0.18, 0.23);
    renderer->AddActor(model);
    highlight->GetProperty()->SetColor(1, 0.85, 0.1);
    highlight->GetProperty()->EdgeVisibilityOn();
    highlight->GetProperty()->SetLineWidth(3);
    highlight->VisibilityOff();
    renderer->AddActor(highlight);
    cageView.setup(renderer, renderWindow->GetInteractor());
    for (auto& handle : cageView.handles)
    {
        handle->AddObserver(vtkCommand::InteractionEvent, this, &MainWindow::previewCage);
        handle->AddObserver(vtkCommand::EndInteractionEvent, this, &MainWindow::finishCage);
    }

    auto* bar = addToolBar("Mesh");
    bar->setMovable(false);
    bar->addAction("Open...", this, &MainWindow::openFile)->setShortcut(QKeySequence::Open);
    bar->addAction("Tube sample", this, &MainWindow::loadSample);
    bar->addAction("Branch sample", this, &MainWindow::loadBranch);
    save = bar->addAction("Export VTU...", this, &MainWindow::exportMesh);
    bar->addSeparator();
    auto* undo = bar->addAction("Undo", this, &MainWindow::undoEdit);
    auto* redo = bar->addAction("Redo", this, &MainWindow::redoEdit);
    undo->setEnabled(false);
    redo->setEnabled(false);
    connect(&history, &QUndoStack::canUndoChanged, undo, &QAction::setEnabled);
    connect(&history, &QUndoStack::canRedoChanged, redo, &QAction::setEnabled);
    connect(&history, &QUndoStack::cleanChanged, this, &MainWindow::updateModified);
    undo->setShortcut(QKeySequence::Undo);
    redo->setShortcut(QKeySequence::Redo);
    bar->addAction("Reset view", this, &MainWindow::resetView);
    editCage = bar->addAction("Edit cage");
    editCage->setCheckable(true);
    connect(editCage, &QAction::toggled, this, &MainWindow::toggleCage);
#ifdef BIOVASCULAR_BUILD_MFEM
    solid = bar->addAction("Solve...", this, &MainWindow::openSolid);
    solid->setObjectName("solidAnalysis");
    solid->setToolTip("Solve the active solid or hollow tube sample");
    solid->setEnabled(false);
    auto* pressure = bar->addAction("Tube pressure...", this, &MainWindow::openPressure);
    pressure->setObjectName("tubePressure");
    pressure->setToolTip("Open a separate hollow tube under internal pressure");
#endif

    auto* dock = new QDockWidget("Tetrahedral mesh", this);
    dock->setFeatures(QDockWidget::NoDockWidgetFeatures);
    addDockWidget(Qt::RightDockWidgetArea, dock);
    tools = new QWidget;
    dock->setWidget(tools);
    auto* layout = new QVBoxLayout(tools);
    summary = new QLabel;
    summary->setObjectName("qualitySummary");
    layout->addWidget(summary);
    histogram = new QualityHistogram(tools);
    layout->addWidget(histogram);
    auto* filter = new QFormLayout;
    threshold = new QDoubleSpinBox;
    threshold->setObjectName("qualityThreshold");
    threshold->setRange(0, 1);
    threshold->setSingleStep(0.05);
    threshold->setValue(0.3);
    filter->addRow("Show scaled J below", threshold);
    layout->addLayout(filter);
    count = new QLabel;
    layout->addWidget(count);
    table = new QTableWidget(0, 4);
    table->setHorizontalHeaderLabels({"ID", "Scaled J", "Volume", "Edge ratio"});
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table->setSelectionBehavior(QAbstractItemView::SelectRows);
    table->setSelectionMode(QAbstractItemView::SingleSelection);
    table->verticalHeader()->hide();
    table->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    table->setMinimumWidth(365);
    layout->addWidget(table, 1);

    layout->addWidget(new QLabel("<b>Local narrowing along Z</b>"));
    auto* form = new QFormLayout;
    start = new QDoubleSpinBox;
    end = new QDoubleSpinBox;
    for (auto* box : {start, end})
    {
        box->setDecimals(8);
        box->setRange(-1e12, 1e12);
        box->setKeyboardTracking(false);
        connect(box, qOverload<double>(&QDoubleSpinBox::valueChanged), this, &MainWindow::clearRegions);
    }
    region = new QComboBox;
    region->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    region->setMinimumContentsLength(18);
    detect = new QPushButton("Find regions");
    connect(detect, &QPushButton::clicked, this, &MainWindow::findRegions);
    reduction = new QDoubleSpinBox;
    reduction->setObjectName("reduction");
    reduction->setRange(0.01, 100);
    reduction->setValue(25);
    reduction->setSuffix(" %");
    limit = new QDoubleSpinBox;
    limit->setObjectName("minimumQuality");
    limit->setRange(0, 1);
    limit->setDecimals(4);
    limit->setSingleStep(0.01);
    form->addRow("Start Z", start);
    form->addRow("End Z", end);
    form->addRow(detect, region);
    form->addRow("Radius reduction", reduction);
    form->addRow("Minimum |scaled J|", limit);
    layout->addLayout(form);
    apply = new QPushButton("Apply narrowing");
    apply->setObjectName("applyReduction");
    layout->addWidget(apply);
    section = new QLabel;
    section->setObjectName("sectionArea");
    layout->addWidget(section);
    connect(region, qOverload<int>(&QComboBox::currentIndexChanged), section, &QLabel::clear);
    connect(apply, &QPushButton::clicked, this, &MainWindow::applyReduction);
    connect(threshold, qOverload<double>(&QDoubleSpinBox::valueChanged), this, &MainWindow::filterCells);
    connect(table, &QTableWidget::itemSelectionChanged, this, &MainWindow::locateCell);
}

MainWindow::~MainWindow()
{
    cageView.hide();
}

void MainWindow::loadSample()
{
    bio::VtkMesh sample;
    sample.volume = bio::makeTubeSample();
    sample.data = bio::makeGrid(sample.volume);
    if (!installMesh(std::move(sample), "Synthetic tube"))
        return;
#ifdef BIOVASCULAR_BUILD_MFEM
    solid->setEnabled(true);
#endif
}

#ifdef BIOVASCULAR_BUILD_MFEM
void MainWindow::openSolid()
{
    editCage->setChecked(false);
    auto* dialog = new SolidDialog(this, &current.volume, pressureSample ? &*pressureSample : nullptr);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->open();
}

void MainWindow::openPressure()
{
    auto* dialog = new SolidDialog(this);
    connect(dialog, &QDialog::accepted, this, [this, dialog] {
        const auto settings = dialog->pressureSample();
        bio::VtkMesh sample;
        sample.volume = bio::makeHollowTube(settings.radius, settings.thickness);
        sample.data = bio::makeGrid(sample.volume);
        if (!installMesh(std::move(sample), "Hollow tube"))
            return;
        pressureSample = settings;
        solid->setEnabled(true);
        statusBar()->showMessage("Hollow tube | Edit the geometry, then Solve... to compare internal pressure");
    });
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->open();
}
#endif

void MainWindow::loadBranch()
{
    bio::VtkMesh sample;
    sample.volume = bio::makeBranchSample();
    sample.data = bio::makeGrid(sample.volume);
    if (!installMesh(std::move(sample), "Synthetic bifurcation"))
        return;
    start->setValue(0);
    findRegions();
    region->setCurrentIndex(1);
    renderer->GetActiveCamera()->SetPosition(0, -10, 1);
    renderer->GetActiveCamera()->SetFocalPoint(0, 0, 0);
    renderer->ResetCamera();
    renderWindow->Render();
}

void MainWindow::clearRegions()
{
    regions.clear();
    region->clear();
    region->addItem("All nodes in interval");
}

void MainWindow::findRegions()
{
    clearRegions();
    regions = bio::connectedRegions(current.volume, start->value(), end->value());
    for (const auto& nodes : regions)
    {
        double x = 0;
        for (auto index : nodes)
            x += current.volume.points[index].x();
        region->addItem(QString("%1: X=%2 (%3)").arg(region->count()).arg(x / nodes.size(), 0, 'g', 4)
                        .arg(nodes.size()));
    }
    statusBar()->showMessage(QString("Found %1 connected regions in the open Z interval").arg(regions.size()), 5000);
}

std::span<const std::size_t> MainWindow::selectedRegion() const
{
    const int index = region->currentIndex();
    if (index <= 0)
        return {};
    return regions.at(index - 1);
}

void MainWindow::openFile()
{
    const auto path = QFileDialog::getOpenFileName(this, "Open mesh", {}, "Meshes (*.vtu *.vtp *.stl)");
    if (!path.isEmpty())
        loadFile(path);
}

void MainWindow::loadFile(const QString& path)
{
    bio::VtkMesh mesh;
    const auto error = bio::readMesh(path.toStdString(), mesh);
    if (!error.empty())
    {
        QMessageBox::warning(this, "Open mesh", QString::fromStdString(error));
        if (!current.data)
            loadSample();
        return;
    }
    installMesh(std::move(mesh), QFileInfo(path).fileName());
}

bool MainWindow::installMesh(bio::VtkMesh mesh, const QString& name)
{
    if (!confirmReplacement())
        return false;
    clearRegions();
    editCage->setChecked(false);
    history.clear();
    current = std::move(mesh);
#ifdef BIOVASCULAR_BUILD_MFEM
    pressureSample.reset();
    solid->setEnabled(false);
#endif
    setWindowTitle(name + "[*] - BioVascular");
    // Keep at most 32 steps and target a 256 MiB coordinate history budget.
    const auto bytes = current.volume.points.size() * sizeof(Eigen::Vector3d);
    history.setUndoLimit(bytes ? int(std::clamp<std::size_t>((256u << 20) / bytes, 1, 32)) : 1);
    const bool volume = !current.volume.cells.empty();
    tools->parentWidget()->setVisible(volume);
    save->setEnabled(volume);
    editCage->setEnabled(volume);
    const auto* bounds = current.data->GetBounds();
    start->setValue(bounds[4]);
    end->setValue(bounds[5]);
    refreshMesh(true);
    resetView();
    return true;
}

void MainWindow::refreshMesh(bool initial)
{
    mapper->SetInputData(current.data);
    model->VisibilityOn();
    statusBar()->showMessage(QString("%1 nodes   |   %2 cells   |   %3")
        .arg(current.data->GetNumberOfPoints()).arg(current.data->GetNumberOfCells())
        .arg(current.volume.cells.empty() ? "Surface" : "Tetrahedra"));
    quality.clear();
    highlight->VisibilityOff();
    model->GetProperty()->SetOpacity(1);
    mapper->ScalarVisibilityOff();
    if (current.volume.cells.empty())
        return;

    // Attach display colors to the view only. Geometry export uses the core mesh.
    vtkNew<vtkUnsignedCharArray> colors;
    colors->SetNumberOfComponents(3);
    int negative = 0;
    int flat = 0;
    QualityHistogram::Bins bins{};
    double volume = 0;
    double minimum = 1;
    for (std::size_t i = 0; i < current.volume.cells.size(); ++i)
    {
        const auto q = bio::evaluateQuality(current.volume.tetrahedron(i));
        quality.push_back(q);
        volume += std::abs(q.determinant) / 6;
        minimum = std::min(minimum, q.scaledJacobian);
        if (q.degenerate)
        {
            ++flat;
            colors->InsertNextTuple3(178, 118, 246);
        }
        else if (q.determinant < 0)
        {
            ++negative;
            colors->InsertNextTuple3(230, 68, 76);
        }
        else
        {
            const double t = std::clamp(q.scaledJacobian, 0.0, 1.0);
            ++bins[std::min(4, int(t * 5))];
            colors->InsertNextTuple3(250 - 220 * t, 153 + 45 * t, 50 + 135 * t);
        }
    }
    current.data->GetCellData()->SetScalars(colors);
    mapper->SetScalarModeToUseCellData();
    mapper->SetColorModeToDirectScalars();
    mapper->ScalarVisibilityOn();
    if (initial)
    {
        originalBins = bins;
        originalVolume = volume;
    }
    histogram->setBins(bins, originalBins);
    summary->setText(QString("<b>Min scaled J &nbsp; %1</b><br>"
        "<font color='#d54545'>Negative %2</font> &nbsp; <font color='#9762cc'>Degenerate %3</font><br>"
        "Volume &nbsp; %4 &nbsp; (original %5)")
        .arg(minimum, 0, 'g', 5).arg(negative).arg(flat).arg(volume, 0, 'g', 7).arg(originalVolume, 0, 'g', 7));
    filterCells();
}

void MainWindow::filterCells()
{
    std::vector<std::size_t> hits;
    for (std::size_t i = 0; i < quality.size(); ++i)
        if (quality[i].scaledJacobian < threshold->value() || quality[i].degenerate)
            hits.push_back(i);

    // Limit widget allocation even when a large mesh has many failing cells.
    const int rows = static_cast<int>(std::min<std::size_t>(hits.size(), 100));
    std::partial_sort(hits.begin(), hits.begin() + rows, hits.end(),
        [this](std::size_t a, std::size_t b) { return quality[a].scaledJacobian < quality[b].scaledJacobian; });
    count->setText(QString("%1 matched    |    Worst %2 shown").arg(hits.size()).arg(rows));
    table->clearSelection();
    table->setRowCount(rows);
    for (int row = 0; row < rows; ++row)
    {
        const auto i = hits[row];
        const auto& q = quality[i];
        auto* item = new QTableWidgetItem(QString::number(current.volume.cellIds[i]));
        item->setData(Qt::UserRole, qulonglong(i));
        item->setToolTip(item->text());
        table->setItem(row, 0, item);
        table->setItem(row, 1, new QTableWidgetItem(QString::number(q.scaledJacobian, 'g', 5)));
        table->setItem(row, 2, new QTableWidgetItem(QString::number(q.determinant / 6, 'g', 5)));
        table->setItem(row, 3, new QTableWidgetItem(QString::number(q.edgeRatio, 'g', 5)));
    }
    renderWindow->Render();
}

void MainWindow::locateCell()
{
    if (table->selectedItems().isEmpty())
    {
        highlight->VisibilityOff();
        model->GetProperty()->SetOpacity(1);
    }
    else
    {
        const int row = table->selectedItems().first()->row();
        const auto index = table->item(row, 0)->data(Qt::UserRole).toULongLong();
        const auto tet = current.volume.tetrahedron(index);
        bio::MeshData single{{tet.begin(), tet.end()}, {{0,1,2,3}}, {0,1,2,3}, {0}};
        vtkNew<vtkDataSetMapper> selected;
        selected->SetInputData(bio::makeGrid(single));
        selected->ScalarVisibilityOff();
        highlight->SetMapper(selected);
        highlight->VisibilityOn();
        model->GetProperty()->SetOpacity(0.14);
    }
    renderWindow->Render();
}

void MainWindow::resetView()
{
    table->clearSelection();
    renderer->GetActiveCamera()->SetPosition(1.5, -2.0, 1.2);
    renderer->GetActiveCamera()->SetFocalPoint(0, 0, 0);
    renderer->GetActiveCamera()->SetViewUp(0, 0, 1);
    renderer->ResetCamera();
    renderWindow->Render();
}

void MainWindow::applyReduction()
{
    const bio::TubeMorph settings{start->value(), end->value(), reduction->value() / 100,
                                  limit->value(), selectedRegion()};
    bio::MeshData next;
    const auto error = bio::narrowTube(current.volume, settings, next);
    if (!error.empty())
    {
        QMessageBox::warning(this, "Change rejected", QString::fromStdString(error));
        return;
    }
    commitPoints(std::move(next.points));
}

void MainWindow::commitPoints(bio::Positions points)
{
    const double z = (start->value() + end->value()) / 2;
    const auto nodes = selectedRegion();
    const double before = bio::sectionArea(current.volume, current.volume.points, z, nodes);
    const double after = bio::sectionArea(current.volume, points, z, nodes);
    const QString change = before > 0 ? QString::number(100 * (after / before - 1), 'f', 2) + "%" : "N/A";
    section->setText(QString("Area at Z=%1 (units^2)\n%2 -> %3  (%4)")
        .arg(z).arg(before).arg(after).arg(change));
#ifdef BIOVASCULAR_BUILD_MFEM
    if (pressureSample)
        section->setText("Wall " + section->text());
#endif
    history.push(new MoveNodes(current.volume.points, std::move(points)));
    current.data = bio::makeGrid(current.volume);
    refreshMesh();
}

void MainWindow::undoEdit()
{
    editCage->setChecked(false);
    history.undo();
    section->clear();
    current.data = bio::makeGrid(current.volume);
    refreshMesh();
}

void MainWindow::redoEdit()
{
    editCage->setChecked(false);
    history.redo();
    section->clear();
    current.data = bio::makeGrid(current.volume);
    refreshMesh();
}

void MainWindow::updateModified()
{
    setWindowModified(!history.isClean());
}

bool MainWindow::confirmReplacement()
{
    if (history.isClean())
        return true;
    const auto answer = QMessageBox::question(this, "Unsaved geometry",
        "Export the edited geometry and IDs before continuing?",
        QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel, QMessageBox::Cancel);
    return answer == QMessageBox::Discard || (answer == QMessageBox::Save && exportMesh());
}

void MainWindow::closeEvent(QCloseEvent* event)
{
    if (confirmReplacement())
        event->accept();
    else
        event->ignore();
}

void MainWindow::toggleCage(bool enabled)
{
    if (enabled)
    {
        if (!cage.bind(current.volume.points, start->value(), end->value(), selectedRegion()))
        {
            editCage->setChecked(false);
            statusBar()->showMessage("Choose a Z interval containing movable nodes", 5000);
            return;
        }
        table->clearSelection();
        controls = cage.plane(1);
        cageView.show(cage);
        renderer->ResetCameraClippingRange();
        statusBar()->showMessage("Drag a white control. Release to check quality and commit.");
    }
    else
    {
        cageView.hide();
        cage = {};
        statusBar()->clearMessage();
    }
    start->setDisabled(enabled);
    end->setDisabled(enabled);
    region->setDisabled(enabled);
    detect->setDisabled(enabled);
    reduction->setDisabled(enabled);
    apply->setDisabled(enabled);
    table->setDisabled(enabled);
    renderWindow->Render();
}

void MainWindow::previewCage()
{
    // Only update the display copy during dragging. The core mesh remains the last valid state.
    const auto& points = cage.deform(cageView.readControls());
    auto* display = current.data->GetPoints();
    for (auto i : cage.activeNodes())
        display->SetPoint(i, points[i].data());
    display->Modified();
    renderer->ResetCameraClippingRange();
}

void MainWindow::finishCage()
{
    const auto proposed = cageView.readControls();
    const auto& points = cage.deform(proposed);
    if (points == current.volume.points)
    {
        cageView.setControls(controls);
        return;
    }
    const auto error = bio::checkDeformation(current.volume, points, limit->value());
    if (!error.empty())
    {
        cageView.setControls(controls);
        current.data = bio::makeGrid(current.volume);
        refreshMesh();
        statusBar()->showMessage("Rejected: " + QString::fromStdString(error));
        return;
    }
    controls = proposed;
    commitPoints(points);
}

bool MainWindow::exportMesh()
{
    const auto path = QFileDialog::getSaveFileName(this, "Export geometry and IDs only", "mesh.vtu", "VTU (*.vtu)");
    if (path.isEmpty())
        return false;
    if (!path.endsWith(".vtu", Qt::CaseInsensitive))
    {
        QMessageBox::warning(this, "Export", "Choose a file ending in .vtu");
        return false;
    }
    return saveGeometry(path);
}

bool MainWindow::saveGeometry(const QString& path)
{
    if (current.volume.cells.empty())
        return false;
    vtkNew<vtkXMLUnstructuredGridWriter> writer;
    writer->SetInputData(bio::makeGrid(current.volume));
    writer->WriteToOutputStringOn();
    if (!writer->Write() || writer->GetErrorCode())
    {
        QMessageBox::warning(this, "Export", "Could not encode mesh");
        return false;
    }
    const auto bytes = writer->GetOutputString();
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly) || file.write(bytes.data(), bytes.size()) != qint64(bytes.size())
        || !file.commit())
    {
        QMessageBox::warning(this, "Export", file.errorString());
        return false;
    }
    history.setClean();
    statusBar()->showMessage("Exported geometry and IDs to " + path, 5000);
    return true;
}
