#include "MainWindow.h"
#include "Translation.h"
#include <QTabWidget>
#include <QScrollArea>
#include <QScrollBar>
#include "MoveNodes.h"
#include "BranchSample.h"
#include "TubeSample.h"

#include <QAction>
#include <QCloseEvent>
#include <QDockWidget>
#include <QDoubleSpinBox>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QFont>
#include <QHeaderView>
#include <QLabel>
#include <QMessageBox>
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
    dock = new QDockWidget(tr("Tetrahedral mesh"), this);
    dock->setFeatures(QDockWidget::NoDockWidgetFeatures);
    addDockWidget(Qt::RightDockWidgetArea, dock);
    tools = new QWidget;
    auto* layout = new QVBoxLayout(tools);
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

    plugins.load({*this, tabs, layout, renderer, current.volume, statusBar(), bar, areaFormat});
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

    connect(threshold, qOverload<double>(&QDoubleSpinBox::valueChanged), this, &MainWindow::filterCells);
    connect(table, &QTableWidget::itemSelectionChanged, this, &MainWindow::locateCell);
    scroll->setMinimumWidth(tools->minimumSizeHint().width() + scroll->verticalScrollBar()->sizeHint().width());
    connect(&history, &QUndoStack::indexChanged, &plugins, &PluginManager::meshEdited);
    connect(tabs, &QTabWidget::currentChanged, this, &MainWindow::changePage);
}

MainWindow::~MainWindow()
{
    // QUndoStack clears itself after the VTK members have been destroyed.
    // Its final index change must not switch pages or render a frame.
    history.disconnect();
}

void MainWindow::loadSample()
{
    bio::VtkMesh sample;
    sample.volume = bio::makeTubeSample();
    sample.data = bio::makeGrid(sample.volume);
    installMesh(std::move(sample), tr("Synthetic tube"), MeshOrigin::Tube);
}

bool MainWindow::replaceGeometry(bio::MeshData mesh, const QString& title, const QString& format)
{
    bio::VtkMesh sample;
    sample.volume = std::move(mesh);
    sample.data = bio::makeGrid(sample.volume);
    if (!installMesh(std::move(sample), title))
        return false;
    areaFormat = format;
    renderer->GetActiveCamera()->ParallelProjectionOn();
    resetView();
    return true;
}

void MainWindow::changePage(int page)
{
    if (page != 0)
        table->clearSelection();
    model->SetVisibility(!plugins.activatePage(page));
    renderer->ResetCameraClippingRange();
    renderWindow->Render();
}

void MainWindow::loadBranch()
{
    bio::VtkMesh sample;
    sample.volume = bio::makeBranchSample();
    sample.data = bio::makeGrid(sample.volume);
    if (!installMesh(std::move(sample), tr("Synthetic bifurcation"), MeshOrigin::Branch))
        return;
    renderer->GetActiveCamera()->SetPosition(0, -10, 1);
    renderer->GetActiveCamera()->SetFocalPoint(0, 0, 0);
    renderer->ResetCamera();
    renderWindow->Render();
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

bool MainWindow::installMesh(bio::VtkMesh mesh, const QString& name, MeshOrigin origin)
{
    if (!confirmReplacement())
        return false;
    history.clear();
    tabs->setCurrentIndex(0);
    current = std::move(mesh);
    areaFormat.clear();
    plugins.meshReplaced(origin);
    setWindowTitle(name + "[*] - BioVascular");
    // Keep at most 32 steps and target a 256 MiB coordinate history budget.
    const auto bytes = current.volume.points.size() * sizeof(Eigen::Vector3d);
    history.setUndoLimit(bytes ? int(std::clamp<std::size_t>((256u << 20) / bytes, 1, 32)) : 1);
    const bool volume = !current.volume.cells.empty();
    dock->setVisible(volume);
    save->setEnabled(volume);
    renderer->GetActiveCamera()->ParallelProjectionOff();
    refreshMesh(true);
    resetView();
    return true;
}

void MainWindow::refreshMesh(bool initial)
{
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

void MainWindow::previewPoints(const bio::Positions& points, std::span<const std::size_t> nodes)
{
    // Keep transient coordinates out of the solver mesh and undo history.
    if (points.size() != current.volume.points.size())
        return;
    auto* display = current.data->GetPoints();
    for (auto i : nodes)
        if (i < points.size())
            display->SetPoint(i, points[i].data());
    display->Modified();
    renderer->ResetCameraClippingRange();
}

void MainWindow::cancelPreview()
{
    current.data = bio::makeGrid(current.volume);
    refreshMesh();
}

void MainWindow::commitPoints(bio::Positions points)
{
    if (points.size() != current.volume.points.size())
        return;
    history.push(new MoveNodes(current.volume.points, std::move(points)));
    current.data = bio::makeGrid(current.volume);
    refreshMesh();
}

void MainWindow::undoEdit()
{
    tabs->setCurrentIndex(0);
    history.undo();
    current.data = bio::makeGrid(current.volume);
    refreshMesh();
}

void MainWindow::redoEdit()
{
    tabs->setCurrentIndex(0);
    history.redo();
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
