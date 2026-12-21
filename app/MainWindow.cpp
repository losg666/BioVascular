#include "MainWindow.h"
#include "Translation.h"
#ifdef BIOVASCULAR_BUILD_MFEM
#include "SolidPages.h"
#include <QTabWidget>
#include <QScrollArea>
#include <QScrollBar>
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
#include <QWheelEvent>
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

// Let the surrounding scroll area handle the wheel without changing the edit interval.
class IntervalSpinBox final : public QDoubleSpinBox
{
    void wheelEvent(QWheelEvent* event) override { event->ignore(); }
};

MainWindow::MainWindow()
{
    resize(1240, 800);
#ifdef Q_OS_WIN
    setFont(QFont("Microsoft YaHei UI", 10));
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

    auto* bar = addToolBar(tr("Mesh"));
    bar->setMovable(false);
    bar->addAction(tr("Open..."), this, &MainWindow::openFile)->setShortcut(QKeySequence::Open);
    bar->addAction(tr("Tube sample"), this, &MainWindow::loadSample);
    bar->addAction(tr("Branch sample"), this, &MainWindow::loadBranch);
    save = bar->addAction(tr("Export VTU..."), this, &MainWindow::exportMesh);
    bar->addSeparator();
    auto* undo = bar->addAction(tr("Undo"), this, &MainWindow::undoEdit);
    auto* redo = bar->addAction(tr("Redo"), this, &MainWindow::redoEdit);
    undo->setEnabled(false);
    redo->setEnabled(false);
    connect(&history, &QUndoStack::canUndoChanged, undo, &QAction::setEnabled);
    connect(&history, &QUndoStack::canRedoChanged, redo, &QAction::setEnabled);
    connect(&history, &QUndoStack::cleanChanged, this, &MainWindow::updateModified);
    undo->setShortcut(QKeySequence::Undo);
    redo->setShortcut(QKeySequence::Redo);
    bar->addAction(tr("Reset view"), this, &MainWindow::resetView);
    editCage = bar->addAction(tr("Edit cage"));
    editCage->setCheckable(true);
    connect(editCage, &QAction::toggled, this, &MainWindow::toggleCage);
    dock = new QDockWidget(tr("Tetrahedral mesh"), this);
    dock->setFeatures(QDockWidget::NoDockWidgetFeatures);
    addDockWidget(Qt::RightDockWidgetArea, dock);
    tools = new QWidget;
    auto* layout = new QVBoxLayout(tools);
#ifdef BIOVASCULAR_BUILD_MFEM
    dock->setTitleBarWidget(new QWidget);
    tabs = new QTabWidget;
    tabs->setObjectName("workflow");
    dock->setWidget(tabs);
    auto* scroll = new QScrollArea;
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setWidget(tools);
    layout->setSpacing(5);
    scroll->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOn);
    tabs->addTab(scroll, tr("Mesh"));

    auto* tube = new QFormLayout;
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
    tube->addRow(tr("Inner radius"), radius);
    tube->addRow(tr("Wall thickness"), thickness);
    layout->addLayout(tube);
    auto* create = new QPushButton(tr("Create hollow tube"));
    create->setObjectName("createHollowTube");
    layout->addWidget(create);
    connect(create, &QPushButton::clicked, this, &MainWindow::createHollowTube);
#else
    dock->setWidget(tools);
#endif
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
    filter->addRow(tr("Show scaled J below"), threshold);
    layout->addLayout(filter);
    count = new QLabel;
    layout->addWidget(count);
    table = new QTableWidget(0, 4);
    table->setHorizontalHeaderLabels({tr("ID"), tr("Scaled J"), tr("Volume"), tr("Edge ratio")});
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table->setSelectionBehavior(QAbstractItemView::SelectRows);
    table->setSelectionMode(QAbstractItemView::SingleSelection);
    table->verticalHeader()->hide();
    table->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    table->setMinimumWidth(365);
    layout->addWidget(table, 1);

    layout->addWidget(new QLabel(tr("<b>Local narrowing along Z</b>")));
    auto* form = new QFormLayout;
    start = new IntervalSpinBox;
    end = new IntervalSpinBox;
    start->setObjectName("startZ");
    end->setObjectName("endZ");
    for (auto* box : {start, end})
    {
        box->setDecimals(8);
        box->setRange(-1e12, 1e12);
        box->setKeyboardTracking(false);
        connect(box, qOverload<double>(&QDoubleSpinBox::valueChanged), this, &MainWindow::clearRegions);
    }
    region = new QComboBox;
    region->setObjectName("meshRegion");
    region->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    region->setMinimumContentsLength(18);
    detect = new QPushButton(tr("Find regions"));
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
    form->addRow(tr("Start Z"), start);
    form->addRow(tr("End Z"), end);
    auto* full = new QPushButton(tr("Use full Z range"));
    full->setObjectName("fullRange");
    form->addRow(full);
    connect(full, &QPushButton::clicked, this, &MainWindow::useFullRange);
    connect(editCage, &QAction::toggled, full, &QPushButton::setDisabled);
    form->addRow(detect, region);
    form->addRow(tr("Radius reduction"), reduction);
    form->addRow(tr("Minimum |scaled J|"), limit);
    layout->addLayout(form);
    apply = new QPushButton(tr("Apply narrowing"));
    apply->setObjectName("applyReduction");
    layout->addWidget(apply);
    section = new QLabel;
    section->setObjectName("sectionArea");
    layout->addWidget(section);
    connect(region, qOverload<int>(&QComboBox::currentIndexChanged), section, &QLabel::clear);
    connect(apply, &QPushButton::clicked, this, &MainWindow::applyReduction);
    connect(threshold, qOverload<double>(&QDoubleSpinBox::valueChanged), this, &MainWindow::filterCells);
    connect(table, &QTableWidget::itemSelectionChanged, this, &MainWindow::locateCell);
#ifdef BIOVASCULAR_BUILD_MFEM
    solid = new SolidPages(tabs, renderer, current.volume);
    scroll->setMinimumWidth(tools->minimumSizeHint().width() + scroll->verticalScrollBar()->sizeHint().width());
    connect(&history, &QUndoStack::indexChanged, solid, &SolidPages::invalidate);
    tabs->setTabEnabled(SolidPages::Calculation, false);
    connect(tabs, &QTabWidget::currentChanged, this, &MainWindow::changePage);
#endif
}

MainWindow::~MainWindow()
{
    // QUndoStack clears itself after the VTK members have been destroyed.
    // Its final index change must not switch pages or render a frame.
    history.disconnect();
    cageView.hide();
}

void MainWindow::loadSample()
{
    bio::VtkMesh sample;
    sample.volume = bio::makeTubeSample();
    sample.data = bio::makeGrid(sample.volume);
    if (!installMesh(std::move(sample), tr("Synthetic tube")))
        return;
#ifdef BIOVASCULAR_BUILD_MFEM
    solid->configure(0);
#endif
}

#ifdef BIOVASCULAR_BUILD_MFEM
void MainWindow::createHollowTube()
{
    bio::VtkMesh sample;
    sample.volume = bio::makeHollowTube(radius->value(), thickness->value());
    sample.data = bio::makeGrid(sample.volume);
    if (installMesh(std::move(sample), tr("Hollow tube")))
    {
        solid->configure(radius->value());
        // Equal radii should have the same apparent width at either end.
        renderer->GetActiveCamera()->ParallelProjectionOn();
        resetView();
    }
}

void MainWindow::changePage(int page)
{
    const bool editing = page == SolidPages::Mesh;
    if (!editing)
    {
        editCage->setChecked(false);
        table->clearSelection();
    }
    editCage->setEnabled(editing && !current.volume.cells.empty());
    model->SetVisibility(page != SolidPages::Results);
    solid->displayResults(page == SolidPages::Results);
    renderer->ResetCameraClippingRange();
    renderWindow->Render();
}
#endif

void MainWindow::loadBranch()
{
    bio::VtkMesh sample;
    sample.volume = bio::makeBranchSample();
    sample.data = bio::makeGrid(sample.volume);
    if (!installMesh(std::move(sample), tr("Synthetic bifurcation")))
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
    region->addItem(tr("All nodes in interval"));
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
        region->addItem(tr("%1: X=%2 (%3)").arg(region->count()).arg(x / nodes.size(), 0, 'g', 4)
                        .arg(nodes.size()));
    }
    statusBar()->showMessage(tr("Found %1 connected regions in the open Z interval").arg(regions.size()), 5000);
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
    const auto path = QFileDialog::getOpenFileName(this, tr("Open mesh"), {}, tr("Meshes (*.vtu *.vtp *.stl)"));
    if (!path.isEmpty())
        loadFile(path);
}

void MainWindow::loadFile(const QString& path)
{
    bio::VtkMesh mesh;
    const auto error = bio::readMesh(path.toStdString(), mesh);
    if (!error.empty())
    {
        QMessageBox::warning(this, tr("Open mesh"), translatedError(error));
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
    editCage->setChecked(false);
    history.clear();
#ifdef BIOVASCULAR_BUILD_MFEM
    tabs->setCurrentIndex(SolidPages::Mesh);
    tabs->setTabEnabled(SolidPages::Calculation, false);
    solid->invalidate();
#endif
    current = std::move(mesh);
    setWindowTitle(name + "[*] - BioVascular");
    // Keep at most 32 steps and target a 256 MiB coordinate history budget.
    const auto bytes = current.volume.points.size() * sizeof(Eigen::Vector3d);
    history.setUndoLimit(bytes ? int(std::clamp<std::size_t>((256u << 20) / bytes, 1, 32)) : 1);
    const bool volume = !current.volume.cells.empty();
    dock->setVisible(volume);
    save->setEnabled(volume);
    editCage->setEnabled(volume);
    useFullRange();
    renderer->GetActiveCamera()->ParallelProjectionOff();
    refreshMesh(true);
    resetView();
    return true;
}

void MainWindow::refreshMesh(bool initial)
{
#ifdef BIOVASCULAR_BUILD_MFEM
    tabs->setCurrentIndex(SolidPages::Mesh);
#endif
    mapper->SetInputData(current.data);
    model->VisibilityOn();
    statusBar()->showMessage(tr("%1 nodes   |   %2 cells   |   %3")
        .arg(current.data->GetNumberOfPoints()).arg(current.data->GetNumberOfCells())
        .arg(current.volume.cells.empty() ? tr("Surface") : tr("Tetrahedra")));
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
    summary->setText(tr("<b>Min scaled J &nbsp; %1</b><br><font color='#d54545'>Negative %2</font> &nbsp; <font color='#9762cc'>Degenerate %3</font><br>Volume &nbsp; %4 &nbsp; (original %5)")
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
    count->setText(tr("%1 matched    |    Worst %2 shown").arg(hits.size()).arg(rows));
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

void MainWindow::useFullRange()
{
    const auto* bounds = current.data->GetBounds();
    start->setValue(bounds[4]);
    end->setValue(bounds[5]);
    clearRegions();
}

void MainWindow::applyReduction()
{
    const bio::TubeMorph settings{start->value(), end->value(), reduction->value() / 100,
                                  limit->value(), selectedRegion()};
    bio::MeshData next;
    const auto error = bio::narrowTube(current.volume, settings, next);
    if (!error.empty())
    {
        QMessageBox::warning(this, tr("Change rejected"), translatedError(error));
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
    const QString change = before > 0 ? QString::number(100 * (after / before - 1), 'f', 2) + "%" : tr("N/A");
    section->setText(tr("Area at Z=%1 (units^2)\n%2 -> %3  (%4)")
        .arg(z).arg(before).arg(after).arg(change));
#ifdef BIOVASCULAR_BUILD_MFEM
    if (solid->isHollow() && tabs->isTabEnabled(SolidPages::Calculation))
        section->setText(tr("Wall %1").arg(section->text()));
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
    const auto answer = QMessageBox::question(this, tr("Unsaved geometry"),
        tr("Export the edited geometry and IDs before continuing?"),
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
            statusBar()->showMessage(tr("Choose a Z interval containing movable nodes"), 5000);
            return;
        }
        table->clearSelection();
        controls = cage.plane(1);
        cageView.show(cage);
        renderer->ResetCameraClippingRange();
        statusBar()->showMessage(tr("Drag a white control. Release to check quality and commit."));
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
        statusBar()->showMessage(tr("Rejected: %1").arg(translatedError(error)));
        return;
    }
    controls = proposed;
    commitPoints(points);
}

bool MainWindow::exportMesh()
{
    const auto path = QFileDialog::getSaveFileName(this, tr("Export geometry and IDs only"), "mesh.vtu", "VTU (*.vtu)");
    if (path.isEmpty())
        return false;
    if (!path.endsWith(".vtu", Qt::CaseInsensitive))
    {
        QMessageBox::warning(this, tr("Export"), tr("Choose a file ending in .vtu"));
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
        QMessageBox::warning(this, tr("Export"), tr("Could not encode mesh"));
        return false;
    }
    const auto bytes = writer->GetOutputString();
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly) || file.write(bytes.data(), bytes.size()) != qint64(bytes.size())
        || !file.commit())
    {
        QMessageBox::warning(this, tr("Export"), file.errorString());
        return false;
    }
    history.setClean();
    statusBar()->showMessage(tr("Exported geometry and IDs to %1").arg(path), 5000);
    return true;
}
