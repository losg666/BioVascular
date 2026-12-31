#include "MainWindow.h"
#include "Translation.h"
#include <QTabWidget>
#include <QScrollArea>
#include <QTabBar>
#include <QStackedWidget>
#include <QStyle>
#include <QPushButton>
#include "MoveNodes.h"
#include "BranchSample.h"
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
    resize(1440, 900);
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
    model->GetProperty()->EdgeVisibilityOff();
    model->GetProperty()->SetSpecular(0.18);
    model->GetProperty()->SetSpecularPower(24);
    model->GetProperty()->SetEdgeColor(0.09, 0.18, 0.23);
    renderer->AddActor(model);
    highlight->GetProperty()->SetColor(1, 0.85, 0.1);
    highlight->GetProperty()->EdgeVisibilityOn();
    highlight->GetProperty()->SetLineWidth(3);
    highlight->VisibilityOff();
    renderer->AddActor(highlight);
    auto* header = new QWidget;
    header->setObjectName("header");
    auto* rows = new QVBoxLayout(header);
    rows->setContentsMargins(0, 0, 0, 0);
    rows->setSpacing(0);
    auto* strip = new QHBoxLayout;
    strip->addWidget(new QLabel("   BioVascular    "));
    ribbon = new QTabBar;
    ribbon->setObjectName("ribbon");
    ribbon->setDrawBase(false);
    strip->addWidget(ribbon);
    strip->addStretch();
    rows->addLayout(strip);
    auto* bar = new QToolBar;
    bar->setIconSize(QSize(18, 18));
    bar->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    auto* actions = new QHBoxLayout;
    actions->setSpacing(0);
    actions->addWidget(bar);
    rows->addLayout(actions);
    setMenuWidget(header);
    header->setStyleSheet(R"(
        #header { background:#142c44 }
        #header QLabel { color:#70e1cf; font-weight:bold; font-size:16px }
        QTabBar::tab { background:#142c44; color:#d9e6f0; padding:8px 24px }
        QTabBar::tab:hover { background:#254968 }
        QTabBar::tab:disabled { color:#879cac }
        QTabBar::tab:selected { background:#f5f8fb; color:#135b69; border-top:3px solid #23bbab }
        QToolBar { background:#f5f8fb; border:0; spacing:4px; padding:3px }
        QToolButton { color:#19354b; padding:6px 9px; border:0; border-radius:4px }
        QToolButton:disabled { color:#94a4b4 }
        QToolButton:hover, QToolButton:checked { background:#d4eeec; color:#006c68 }
        QToolBar::separator { background:#cbd6df; width:1px; margin:5px }
    )");
    bar->addAction(style()->standardIcon(QStyle::SP_DirOpenIcon), tr("Open..."), this, &MainWindow::openFile)->setShortcut(QKeySequence::Open);
    save = bar->addAction(style()->standardIcon(QStyle::SP_DialogSaveButton), tr("Export VTU..."), this, &MainWindow::exportMesh);
    bar->addSeparator();
    auto* undo = bar->addAction(style()->standardIcon(QStyle::SP_ArrowBack), tr("Undo"), this, &MainWindow::undoEdit);
    auto* redo = bar->addAction(style()->standardIcon(QStyle::SP_ArrowForward), tr("Redo"), this, &MainWindow::redoEdit);
    undo->setEnabled(false);
    redo->setEnabled(false);
    connect(&history, &QUndoStack::canUndoChanged, undo, &QAction::setEnabled);
    connect(&history, &QUndoStack::canRedoChanged, redo, &QAction::setEnabled);
    connect(&history, &QUndoStack::cleanChanged, this, &MainWindow::updateModified);
    undo->setShortcut(QKeySequence::Undo);
    redo->setShortcut(QKeySequence::Redo);
    bar->addAction(tr("Reset view"), this, &MainWindow::resetView);
    bar->addSeparator();
    commands = new QToolBar;
    commands->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    actions->addWidget(commands, 1);
    dock = new QDockWidget(tr("Tetrahedral mesh"), this);
    dock->setFeatures(QDockWidget::DockWidgetClosable);
    dock->setMaximumWidth(460);
    dock->setStyleSheet(R"(
        QDockWidget::title { background:#e1ebf2; color:#15334c; padding:7px }
        QTabWidget::pane { border:0 }
        QScrollArea { border:0; background:#f5f8fb }
        QPushButton { padding:6px; border:1px solid #c7d5df; border-radius:4px; background:white; color:#183750 }
        QPushButton:hover { border-color:#14958d }
        QPushButton#createModel, QPushButton#runSolid, QPushButton#applyReduction { background:#087e79; color:white }
        QPushButton:disabled { color:#9eaeba }
        QComboBox, QDoubleSpinBox { min-height:25px }
    )");
    auto* panel = dock->toggleViewAction();
    panel->setIconText(tr("Parameters"));
    bar->addAction(panel);
    addDockWidget(Qt::RightDockWidgetArea, dock);
    tools = new QWidget;
    tools->setFont(QFont("Microsoft YaHei UI", 9));
    auto* layout = new QVBoxLayout(tools);
    dock->setWindowTitle(tr("Parameters"));
    tabs = new QTabWidget;
    tabs->setObjectName("workflow");
    dock->setWidget(tabs);
    auto* scroll = new QScrollArea;
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setWidget(tools);
    layout->setSpacing(5);
    meshPages = new QStackedWidget;
    auto* geometry = new QWidget;
    auto* form = new QVBoxLayout(geometry);
    meshPages->addWidget(geometry);
    meshPages->addWidget(scroll);
    tabs->addTab(meshPages, tr("Mesh"));
    tabs->tabBar()->hide();

    // Plugins register pages in load order. Keep their page indices stable
    // when the mesh page swaps between geometry and quality controls.
    auto* type = new QComboBox;
    type->setObjectName("modelType");
    type->addItems({tr("Solid straight tube"), tr("Solid bifurcation")});
    form->addWidget(new QLabel(tr("Create geometry")));
    form->addWidget(type);
    auto* create = new QPushButton(tr("Create model"));
    create->setObjectName("createModel");
    connect(create, &QPushButton::clicked, this, [this, type] {
        if (type->currentIndex() == 0)
            loadSample();
        else if (type->currentIndex() == 1)
            loadBranch();
    });
    plugins.load({*this, tabs, form, renderer, current.volume, statusBar(), commands, areaFormat, type, create, simulation});
    commands->clear();
    commands->addActions(meshPages->actions());
    form->addWidget(create);
    form->addStretch();
    auto* edges = commands->addAction(tr("Mesh edges"));
    edges->setCheckable(true);
    connect(edges, &QAction::toggled, this, [this](bool checked) {
        model->GetProperty()->SetEdgeVisibility(checked || inspect->isChecked());
        renderWindow->Render();
    });
    thinVolume = commands->addAction(tr("Thin volume mesh"));
    thinVolume->setObjectName("thinVolume");
    thinVolume->setToolTip(tr("Open a triangle STL or VTP surface first"));
    thinVolume->setEnabled(false);
    connect(thinVolume, &QAction::triggered, this, &MainWindow::createThinVolume);
    inspect = commands->addAction(tr("Mesh quality"));
    inspect->setObjectName("meshQuality");
    inspect->setCheckable(true);
    meshPages->addActions(commands->actions());
    connect(inspect, &QAction::toggled, this, [this, edges](bool checked) {
        meshPages->setCurrentIndex(checked ? 1 : 0);
        dock->setWindowTitle(checked ? tr("Mesh quality") : tr("Parameters"));
        resizeDocks({dock}, {checked ? 450 : 360}, Qt::Horizontal);
        mapper->SetScalarVisibility(checked);
        model->GetProperty()->SetEdgeVisibility(checked || edges->isChecked());
        table->clearSelection();
        renderWindow->Render();
    });
    for (int i = 0; i < tabs->count(); ++i)
    {
        ribbon->addTab(tabs->tabText(i));
        ribbon->setTabEnabled(i, tabs->isTabEnabled(i));
        tabs->widget(i)->installEventFilter(this);
    }
    connect(ribbon, &QTabBar::currentChanged, tabs, &QTabWidget::setCurrentIndex);
    connect(ribbon, &QTabBar::tabBarClicked, dock, &QWidget::show);
    connect(inspect, &QAction::triggered, dock, &QWidget::show);
    summary = new QLabel;
    summary->setWordWrap(true);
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
    count->setWordWrap(true);
    layout->addWidget(count);
    table = new QTableWidget(0, 4);
    table->setObjectName("qualityCells");
    table->setHorizontalHeaderLabels({tr("ID"), tr("Scaled J"), tr("Volume"), tr("Edge ratio")});
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table->setSelectionBehavior(QAbstractItemView::SelectRows);
    table->setSelectionMode(QAbstractItemView::SingleSelection);
    table->verticalHeader()->hide();
    table->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    table->horizontalHeader()->setStretchLastSection(true);
    table->setMinimumWidth(290);
    layout->addWidget(table, 1);

    connect(threshold, qOverload<double>(&QDoubleSpinBox::valueChanged), this, &MainWindow::filterCells);
    connect(table, &QTableWidget::itemSelectionChanged, this, &MainWindow::locateCell);
    resizeDocks({dock}, {360}, Qt::Horizontal);
    connect(&history, &QUndoStack::indexChanged, &plugins, &PluginManager::meshEdited);
    connect(tabs, &QTabWidget::currentChanged, this, &MainWindow::changePage);
}

bool MainWindow::eventFilter(QObject* watched, QEvent* event)
{
    if (event->type() == QEvent::EnabledChange)
    {
        const int page = tabs->indexOf(qobject_cast<QWidget*>(watched));
        if (page >= 0)
            ribbon->setTabEnabled(page, tabs->isTabEnabled(page));
    }
    return QMainWindow::eventFilter(watched, event);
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
    ribbon->setCurrentIndex(page);
    inspect->setChecked(false);
    commands->clear();
    commands->addActions(tabs->widget(page)->actions());
    dock->setWindowTitle(tabs->tabText(page));
    dock->show();
    resizeDocks({dock}, {page == 0 ? 360 : 450}, Qt::Horizontal);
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
    auto filter = tr("Meshes (*.vtu *.vtp *.stl)");
    if (simulation)
        filter += ";;SimVascular (case.json)";
    const auto path = QFileDialog::getOpenFileName(this, tr("Open mesh"), {}, filter);
    if (!path.isEmpty())
        loadFile(path);
}

void MainWindow::loadFile(const QString& path)
{
    if (simulation && QFileInfo(path).fileName().compare("case.json", Qt::CaseInsensitive) == 0)
    {
        simulation->loadCase(path);
        if (!current.data)
            loadSample();
        return;
    }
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
    thinVolume->setEnabled(!volume && current.data->IsA("vtkPolyData"));
    inspect->setEnabled(volume);
    inspect->setChecked(false);
    dock->show();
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
    mapper->SetScalarVisibility(inspect->isChecked());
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
    current.data = current.geometryGrid();
    refreshMesh();
}

void MainWindow::commitPoints(bio::Positions points)
{
    if (points.size() != current.volume.points.size())
        return;
    history.push(new MoveNodes(current.volume.points, std::move(points)));
    current.data = current.geometryGrid();
    refreshMesh();
}

void MainWindow::undoEdit()
{
    tabs->setCurrentIndex(0);
    history.undo();
    current.data = current.geometryGrid();
    refreshMesh();
}

void MainWindow::redoEdit()
{
    tabs->setCurrentIndex(0);
    history.redo();
    current.data = current.geometryGrid();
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
    writer->SetInputData(current.geometryGrid());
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
