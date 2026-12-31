#include "MainWindow.h"
#include <QElapsedTimer>
#include <QSlider>
#include <QGroupBox>
#include <QSpinBox>
#ifdef BIOVASCULAR_BUILD_MFEM
#include "MagneticScan.h"
#include <QLineEdit>
#include <QFileInfo>
#include <QFileDialog>
#include <QListWidget>
#endif
#include "Translation.h"
#include <QAction>
#include <QCheckBox>
#include "TubeSample.h"
#include <QApplication>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QTabWidget>
#include <QTabBar>
#include <QScrollArea>
#include <QScrollBar>
#include <vtkCamera.h>
#include <vtkActor.h>
#include <vtkActorCollection.h>
#include <vtkProperty.h>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QStatusBar>
#include <QSurfaceFormat>
#include <QTableWidget>
#include <QTemporaryDir>
#include <QTimer>
#include <QWheelEvent>
#include <QVTKOpenGLNativeWidget.h>
#include <vtkRenderWindow.h>
#include <vtkRenderWindowInteractor.h>
#include <vtkRenderer.h>
#include <vtkRendererCollection.h>
#include <gtest/gtest.h>

#include <QFile>
#include <QDialog>
#include <QMouseEvent>
#include <filesystem>
#include <vtkPointSet.h>
#include <vtkCellData.h>

TEST(Desktop, ThinSurfacePreview)
{
    QTemporaryDir dir;
    QFile file(dir.filePath("patch.stl"));
    ASSERT_TRUE(file.open(QIODevice::WriteOnly));
    file.write("solid patch\nfacet normal 0 0 1\nouter loop\nvertex 0 0 0\nvertex 1 0 0\n"
               "vertex 1 1 0\nendloop\nendfacet\nfacet normal 0 0 1\nouter loop\n"
               "vertex 0 0 0\nvertex 1 1 0\nvertex 0 1 0\nendloop\nendfacet\nendsolid patch\n");
    file.close();
    MainWindow window;
    window.show();
    window.loadFile(file.fileName());
    auto* action = window.findChild<QAction*>("thinVolume");
    ASSERT_TRUE(action && action->isEnabled());
    QTimer::singleShot(100,&window,[] {
        auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
        ASSERT_TRUE(dialog);
        auto* apply = dialog->findChild<QPushButton*>("thinApply");
        auto* preview = dialog->findChild<QPushButton*>("thinPreview");
        auto* layers = dialog->findChild<QSpinBox*>("thinLayers");
        EXPECT_FALSE(apply->isEnabled());
        auto* view = dialog->findChild<QVTKOpenGLNativeWidget*>();
        QMouseEvent click(QEvent::MouseButtonPress,view->rect().center(),Qt::LeftButton,Qt::LeftButton,Qt::ShiftModifier);
        QApplication::sendEvent(view,&click);
        EXPECT_TRUE(dialog->findChild<QLabel*>("thinSummary")->text().contains("1 / 2"));
        preview->click();
        EXPECT_TRUE(apply->isEnabled());
        layers->setValue(3);
        EXPECT_FALSE(apply->isEnabled());
        dialog->reject();
    });
    action->trigger();
    ASSERT_TRUE(action->isEnabled());
    const auto tube = std::filesystem::path(__FILE__).parent_path().parent_path() / "docs/ThinTube.vtp";
    window.loadFile(QString::fromStdWString(tube.wstring()));
    QTimer::singleShot(100,&window,[] {
        auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
        ASSERT_TRUE(dialog);
        dialog->findChild<QComboBox*>("thinMode")->setCurrentIndex(2);
        dialog->findChild<QPushButton*>("thinPreview")->click();
        QApplication::processEvents();
        EXPECT_EQ(dialog->findChild<QScrollArea*>()->horizontalScrollBar()->maximum(),0);
        if (qEnvironmentVariableIsSet("BIOVASCULAR_CAPTURE"))
            dialog->grab().save(qEnvironmentVariable("BIOVASCULAR_CAPTURE") + ".thin.png");
        auto* apply = dialog->findChild<QPushButton*>("thinApply");
        if (apply->isEnabled()) apply->click();
        else dialog->reject();
    });
    action->trigger();
    ASSERT_FALSE(action->isEnabled());
    const auto path = dir.filePath("wall.vtu");
    ASSERT_TRUE(window.saveGeometry(path));
    bio::VtkMesh wall;
    ASSERT_EQ(bio::readMesh(path.toStdString(),wall),"");
    EXPECT_EQ(wall.volume.cells.size(),3360);
    EXPECT_TRUE(wall.data->GetCellData()->HasArray("ThinFaceTags"));
}

TEST(Desktop, WorkbenchPerWindow)
{
    MainWindow first;
    auto* tabs = first.findChild<QTabWidget*>("workflow");
    ASSERT_TRUE(tabs);
#ifdef BIOVASCULAR_BUILD_MFEM
    ASSERT_EQ(tabs->count(), 4);
    EXPECT_FALSE(tabs->isTabEnabled(2));
    {
        MainWindow second;
        second.loadSample();
        auto* other = second.findChild<QTabWidget*>("workflow");
        ASSERT_TRUE(other);
        EXPECT_TRUE(other->isTabEnabled(2));
        EXPECT_FALSE(tabs->isTabEnabled(2));
    }
    first.loadSample();
    EXPECT_TRUE(tabs->isTabEnabled(2));
#else
    EXPECT_EQ(tabs->count(), 2);
    EXPECT_EQ(first.findChild<QComboBox*>("modelType")->count(), 2);
#endif
}

TEST(Desktop, ChineseErrors)
{
    EXPECT_EQ(translatedError("Degenerate cell 9007199254740993"), QStringLiteral("单元 9007199254740993 已退化"));
    EXPECT_EQ(translatedError("unknown error"), QStringLiteral("unknown error"));
}

TEST(Desktop, NarrowAndRestore)
{
    MainWindow window;
    window.show();
    window.loadSample();
    QApplication::processEvents();
    auto* view = window.findChild<QVTKOpenGLNativeWidget*>();
    auto* table = window.findChild<QTableWidget*>("qualityCells");
    auto* filter = window.findChild<QDoubleSpinBox*>("qualityThreshold");
    auto* summary = window.findChild<QLabel*>("qualitySummary");
    auto* apply = window.findChild<QPushButton*>("applyReduction");
    QAction* undo = nullptr;
    QAction* redo = nullptr;
    for (auto* action : window.findChildren<QAction*>())
    {
        if (action->text() == "撤销")
            undo = action;
        if (action->text() == "重做")
            redo = action;
    }
    ASSERT_TRUE(view && table && filter && summary && apply && undo && redo);
    EXPECT_TRUE(window.statusBar()->currentMessage().contains("768 个单元"));
    EXPECT_FALSE(undo->isEnabled());
    const auto baseline = summary->text();
    const auto original = view->grabFramebuffer();
    ASSERT_FALSE(original.isNull());
    EXPECT_NE(original.pixel(0, 0), original.pixel(original.width()/2, original.height()/2));
    filter->setValue(1);
    ASSERT_EQ(table->rowCount(), 100);
    table->selectRow(0);
    QApplication::processEvents();
    EXPECT_NE(original, view->grabFramebuffer());
    filter->setValue(0);
    EXPECT_EQ(table->rowCount(), 0);
    filter->setValue(0.3);
    apply->click();
    auto* section = window.findChild<QLabel*>("sectionArea");
    ASSERT_TRUE(section);
    EXPECT_TRUE(section->text().contains("-43.75%"));
    QApplication::processEvents();
    const auto changed = summary->text();
    EXPECT_NE(baseline, changed);
    EXPECT_TRUE(undo->isEnabled());
    EXPECT_NE(original, view->grabFramebuffer());
    if (qEnvironmentVariableIsSet("BIOVASCULAR_CAPTURE"))
        EXPECT_TRUE(window.grab().save(qEnvironmentVariable("BIOVASCULAR_CAPTURE")));
    undo->trigger();
    EXPECT_TRUE(section->text().isEmpty());
    EXPECT_EQ(baseline, summary->text());
    EXPECT_TRUE(redo->isEnabled());
    redo->trigger();
    EXPECT_EQ(changed, summary->text());
    EXPECT_TRUE(window.isWindowModified());
    apply->click();
    const auto twice = summary->text();
    EXPECT_NE(changed, twice);
    undo->trigger();
    EXPECT_EQ(changed, summary->text());
    undo->trigger();
    EXPECT_EQ(baseline, summary->text());
    EXPECT_FALSE(window.isWindowModified());
    redo->trigger();
    EXPECT_EQ(changed, summary->text());
    EXPECT_TRUE(redo->isEnabled());
    apply->click();
    EXPECT_FALSE(redo->isEnabled());
    QTimer::singleShot(0, [] {
        if (auto* box = qobject_cast<QMessageBox*>(QApplication::activeModalWidget()))
            box->button(QMessageBox::Cancel)->click();
    });
    EXPECT_FALSE(window.close());
    EXPECT_TRUE(window.isWindowModified());

    QTemporaryDir temp;
    ASSERT_TRUE(temp.isValid());
    const auto path = temp.filePath(QString::fromUtf8("tube-\xe8\xa1\x80\xe7\xae\xa1.vtu"));
    ASSERT_TRUE(window.saveGeometry(path));
    EXPECT_FALSE(window.isWindowModified());
    undo->trigger();
    EXPECT_TRUE(window.isWindowModified());
    redo->trigger();
    EXPECT_FALSE(window.isWindowModified());
    bio::VtkMesh restored;
    ASSERT_EQ(bio::readMesh(path.toStdString(), restored), "");
    ASSERT_EQ(restored.volume.cells.size(), 768);
    EXPECT_DOUBLE_EQ(restored.volume.points[8 * 17 + 1].x(), 0.5625);
    window.loadFile(path);
    EXPECT_EQ(summary->text().section("初始值", 0, 0), twice.section("初始值", 0, 0));
    window.loadSample();
    EXPECT_FALSE(undo->isEnabled());
    EXPECT_FALSE(redo->isEnabled());
}

TEST(Desktop, MorphDisplacement)
{
    MainWindow window;
    window.show();
    window.loadSample();
    auto* tabs = window.findChild<QTabWidget*>("workflow");
    ASSERT_EQ(tabs->tabText(1), QStringLiteral("变形"));
    tabs->setCurrentIndex(1);
    auto* edit = window.findChild<QAction*>("editCage");
    auto* move = window.findChild<QPushButton*>("moveControls");
    auto* x = window.findChild<QDoubleSpinBox*>("deltaX");
    auto* axis = window.findChild<QCheckBox*>("axisX");
    auto* target = window.findChild<QComboBox*>("moveTarget");
    ASSERT_TRUE(edit && move && x && axis && target);
    edit->trigger();
    x->setValue(0.08);
    axis->setChecked(false);
    move->click();
    EXPECT_FALSE(window.isWindowModified());
    axis->setChecked(true);
    move->click();
    ASSERT_TRUE(window.isWindowModified());
    EXPECT_EQ(tabs->currentIndex(), 1);
    EXPECT_TRUE(edit->isChecked());
    QTemporaryDir temp;
    const auto path = temp.filePath("shift.vtu");
    ASSERT_TRUE(window.saveGeometry(path));
    bio::VtkMesh shifted;
    ASSERT_EQ(bio::readMesh(path.toStdString(), shifted), "");
    const auto original = bio::makeTubeSample();
    ASSERT_EQ(original.points.size(), shifted.volume.points.size());
    for (size_t i = 0; i < original.points.size(); ++i)
    {
        const double w = original.points[i].z() / 6;
        EXPECT_NEAR(shifted.volume.points[i].x() - original.points[i].x(), 0.16*w*(1-w), 1e-10);
    }
    target->setCurrentIndex(1);
    move->click();
    EXPECT_TRUE(window.isWindowModified());
    tabs->setCurrentIndex(0);
    EXPECT_FALSE(edit->isChecked());
}

TEST(Desktop, DragCageAndRejectBelowLimit)
{
    MainWindow window;
    window.show();
    window.loadSample();
    QApplication::processEvents();
    auto* view = window.findChild<QVTKOpenGLNativeWidget*>();
    auto* summary = window.findChild<QLabel*>("qualitySummary");
    auto* limit = window.findChild<QDoubleSpinBox*>("minimumQuality");
    QAction* edit = nullptr;
    QAction* undo = nullptr;
    for (auto* action : window.findChildren<QAction*>())
    {
        if (action->text() == "编辑控制笼")
            edit = action;
        if (action->text() == "撤销")
            undo = action;
    }
    ASSERT_TRUE(edit && undo && view && limit && summary);
    const auto baseline = summary->text();
    edit->trigger();
    QApplication::processEvents();
    ASSERT_TRUE(edit->isChecked());
    auto* renderWindow = view->renderWindow();
    auto* renderer = renderWindow->GetRenderers()->GetFirstRenderer();
    auto* interactor = renderWindow->GetInteractor();
    renderer->SetWorldPoint(1, -1, 3, 1);
    renderer->WorldToDisplay();
    const int x = qRound(renderer->GetDisplayPoint()[0]);
    const int y = qRound(renderer->GetDisplayPoint()[1]);
    for (double minimum : {1.0, 0.0})
    {
        limit->setValue(minimum);
        interactor->SetEventPosition(x, y);
        interactor->MouseMoveEvent();
        interactor->LeftButtonPressEvent();
        for (int i = 1; i <= 4; ++i)
        {
            interactor->SetEventPosition(x + i * 8, y);
            interactor->MouseMoveEvent();
        }
        interactor->LeftButtonReleaseEvent();
        QApplication::processEvents();
        if (minimum == 1)
        {
            EXPECT_TRUE(window.statusBar()->currentMessage().startsWith("修改已撤回"));
            EXPECT_EQ(summary->text(), baseline);
            EXPECT_FALSE(undo->isEnabled());
        }
    }
    EXPECT_TRUE(undo->isEnabled());
    EXPECT_NE(baseline, summary->text());
    if (qEnvironmentVariableIsSet("BIOVASCULAR_CAPTURE"))
        EXPECT_TRUE(window.grab().save(qEnvironmentVariable("BIOVASCULAR_CAPTURE") + ".cage.png"));
    undo->trigger();
    EXPECT_FALSE(edit->isChecked());
    EXPECT_EQ(summary->text(), baseline);
}

TEST(Desktop, EditAndExportOneOutlet)
{
    MainWindow window;
    window.show();
    window.findChild<QComboBox*>("modelType")->setCurrentIndex(1);
    window.findChild<QPushButton*>("createModel")->click();
    QApplication::processEvents();
    auto* region = window.findChild<QComboBox*>("meshRegion");
    auto* apply = window.findChild<QPushButton*>("applyReduction");
    ASSERT_TRUE(region && apply);
    ASSERT_EQ(region->count(), 3);
    ASSERT_EQ(region->currentIndex(), 1);
    QTemporaryDir temp;
    ASSERT_TRUE(temp.isValid());
    const auto path = temp.filePath("branch.vtu");
    ASSERT_TRUE(window.saveGeometry(path));
    bio::VtkMesh original;
    ASSERT_EQ(bio::readMesh(path.toStdString(), original), "");
    apply->click();
    QApplication::processEvents();
    if (qEnvironmentVariableIsSet("BIOVASCULAR_CAPTURE"))
        EXPECT_TRUE(window.grab().save(qEnvironmentVariable("BIOVASCULAR_CAPTURE") + ".branch.png"));
    ASSERT_TRUE(window.saveGeometry(path));
    bio::VtkMesh changed;
    ASSERT_EQ(bio::readMesh(path.toStdString(), changed), "");
    EXPECT_EQ(original.volume.cells, changed.volume.cells);
    EXPECT_EQ(original.volume.cellIds, changed.volume.cellIds);
    EXPECT_EQ(original.volume.nodeIds, changed.volume.nodeIds);
    EXPECT_NE(original.volume.points, changed.volume.points);
    for (std::size_t i = 0; i < original.volume.points.size(); ++i)
    {
        const auto& point = original.volume.points[i];
        if (point.x() > 0 || point.z() <= 0 || point.z() == 3)
            ASSERT_EQ(point, changed.volume.points[i]);
    }
}

#ifdef BIOVASCULAR_BUILD_MFEM
TEST(Desktop, HollowFullLengthReduction)
{
    MainWindow window;
    window.show();
    window.loadSample();
    window.findChild<QPushButton*>("createModel")->click();
    auto* end = window.findChild<QDoubleSpinBox*>("endZ");
    ASSERT_EQ(end->value(), 6);
    QWheelEvent scroll(QPointF(2,2), QPointF(2,2), QPoint(), QPoint(0,-360),
                       Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
    QApplication::sendEvent(end, &scroll);
    EXPECT_EQ(end->value(), 6);
    window.findChild<QPushButton*>("applyReduction")->click();
    QTemporaryDir temp;
    const auto path = temp.filePath("narrow.vtu");
    ASSERT_TRUE(window.saveGeometry(path));
    bio::VtkMesh edited;
    ASSERT_EQ(bio::readMesh(path.toStdString(), edited), "");
    ASSERT_EQ(edited.volume.points.size(), 1224);
    for (std::size_t i = 0; i < edited.volume.points.size(); ++i)
    {
        const auto& point = edited.volume.points[i];
        const double z = double(i/72)/16;
        EXPECT_NEAR(point.z(), 6*z, 1e-12);
        EXPECT_NEAR(point.head<2>().norm(), (1+0.1*(i%3))*(1-z*(1-z)), 1e-12);
    }
    end->setValue(3);
    window.findChild<QPushButton*>("fullRange")->click();
    ASSERT_EQ(end->value(), 6);
    EXPECT_EQ(window.findChild<QComboBox*>("meshRegion")->currentIndex(), 0);
}

TEST(Desktop, MagneticScanReference)
{
    // Verify that the published four-point example survives a table/CSV round trip.
    QFile reference(QFileInfo(QString::fromUtf8(__FILE__)).absolutePath() + "/../docs/pressure/magnetic-scan.csv");
    ASSERT_TRUE(reference.open(QIODevice::ReadOnly | QIODevice::Text));
    const auto header = reference.readLine();
    std::vector<MagneticScan::Row> rows;
    while (!reference.atEnd())
    {
        const auto fields = reference.readLine().trimmed().split(',');
        MagneticScan::Row row{};
        ASSERT_EQ(fields.size(), row.size());
        for (int i = 0; i < fields.size(); ++i)
        {
            bool ok = false;
            row[i] = fields[i].toDouble(&ok);
            ASSERT_TRUE(ok);
        }
        rows.push_back(row);
    }
    ASSERT_EQ(rows.size(), 4);
    MainWindow window;
    MagneticScan chart(rows, &window);
    chart.show();
    QApplication::processEvents();
    const auto capture = qEnvironmentVariable("BIOVASCULAR_CAPTURE");
    if (!capture.isEmpty())
        EXPECT_TRUE(chart.grab().save(capture + ".reference.png"));
    auto* metric = chart.findChild<QComboBox*>();
    const auto first = chart.grab();
    metric->setCurrentIndex(4);
    EXPECT_NE(first, chart.grab());
    QTemporaryDir temp;
    QFile csv(temp.filePath("reference.csv"));
    ASSERT_TRUE(chart.saveCsv(csv.fileName()));
    ASSERT_TRUE(csv.open(QIODevice::ReadOnly | QIODevice::Text));
    EXPECT_EQ(csv.readLine(), header);
    for (const auto& row : rows)
    {
        const auto fields = csv.readLine().trimmed().split(',');
        ASSERT_EQ(fields.size(), row.size());
        for (int i = 0; i < fields.size(); ++i)
            EXPECT_DOUBLE_EQ(fields[i].toDouble(), row[i]);
    }
}

TEST(Desktop, MagneticWorkflow)
{
    MainWindow window;
    window.show();
    window.loadSample();
    window.findChild<QPushButton*>("createModel")->click();
    window.findChild<QPushButton*>("applyReduction")->click();
    auto* tabs = window.findChild<QTabWidget*>("workflow");
    tabs->setCurrentIndex(2);
    window.findChild<QComboBox*>("solveMode")->setCurrentIndex(3);
    auto* run = window.findChild<QPushButton*>("runSolid");
    auto* scan = window.findChild<QPushButton*>("scanField");
    auto* label = window.findChild<QLabel*>("solveMessage");
    auto* strengths = window.findChild<QLineEdit*>("scanStrengths");
    const auto capture = qEnvironmentVariable("BIOVASCULAR_CAPTURE");
    QApplication::processEvents();
    ASSERT_TRUE(scan->isVisible());
    if (!capture.isEmpty())
        EXPECT_TRUE(window.grab().save(capture + ".magnet.png"));
    QTimer::singleShot(100, &window, [&window] {
        if (auto* cancel = window.findChild<QPushButton*>("cancelSolve"))
            cancel->click();
    });
    run->click();
    EXPECT_FALSE(tabs->isTabEnabled(3));
    EXPECT_TRUE(label->text().contains(QStringLiteral("取消")));
    strengths->setText("-1");
    scan->click();
    EXPECT_TRUE(label->text().contains("100"));
    const bool full = qEnvironmentVariableIsSet("BIOVASCULAR_FULL_SCAN");
    strengths->setText(full ? "0,1.5,3,7" : "3,3");
    if (!full)
        window.findChild<QDoubleSpinBox*>("young")->setValue(100000);
    scan->click();
    QApplication::processEvents();
    auto* table = window.findChild<QTableWidget*>("scanTable");
    ASSERT_TRUE(table) << label->text().toStdString();
    auto* dialog = dynamic_cast<MagneticScan*>(table->window());
    ASSERT_TRUE(dialog);
    EXPECT_EQ(table->rowCount(), full ? 4 : 2);
    EXPECT_EQ(table->item(0,2)->text().toDouble(), 0);
    EXPECT_LT(table->item(1,2)->text().toDouble(), 0);
    EXPECT_GT(table->item(1,6)->text().toDouble(), 0);
    QTemporaryDir temp;
    const auto path = temp.filePath("scan.csv");
    ASSERT_TRUE(dialog->saveCsv(path));
    QFile csv(path);
    ASSERT_TRUE(csv.open(QIODevice::ReadOnly));
    EXPECT_EQ(csv.readAll().count('\n'), table->rowCount()+1);
    if (!capture.isEmpty())
    {
        EXPECT_TRUE(dialog->grab().save(capture + ".scan.png"));
        EXPECT_TRUE(dialog->saveCsv(capture + ".scan.csv"));
    }
    dialog->close();
    if (!full)
        window.findChild<QDoubleSpinBox*>("traction")->setValue(89.99);
    run->click();
    ASSERT_EQ(tabs->currentIndex(), 3) << label->text().toStdString();
    EXPECT_EQ(window.findChild<QComboBox*>("solidField")->count(), 10);
    EXPECT_FALSE(window.findChild<QPushButton*>("solveElectric")->isVisible());
    if (!capture.isEmpty())
        EXPECT_TRUE(window.grab().save(capture + ".feedback.png"));
}

TEST(Desktop, ImportedDomains)
{
    MainWindow window;
    window.show();
    const auto paths = QFileInfo(QString::fromUtf8(__FILE__)).absolutePath() + "/../docs/pressure/";
    auto* tabs = window.findChild<QTabWidget*>("workflow");
    auto* mode = window.findChild<QComboBox*>("solveMode");
    auto* ports = window.findChild<QTableWidget*>("vesselPorts");
    auto* field = window.findChild<QComboBox*>("solidField");
    auto* run = window.findChild<QPushButton*>("runSolid");
    const auto capture = qEnvironmentVariable("BIOVASCULAR_CAPTURE");
    ASSERT_TRUE(ports && mode && field && run);
    for (const QString file : {"fluid10.vtu", "coupled10.vtu", "triple10.vtu"})
    {
        window.loadFile(paths + file);
        ASSERT_TRUE(tabs->isTabEnabled(2));
        ASSERT_EQ(ports->rowCount(), 3);
        EXPECT_EQ(ports->verticalHeaderItem(2)->text(), "700");
        for (int model : {1, 2, 4})
        {
            tabs->setCurrentIndex(2);
            mode->setCurrentIndex(model);
            ASSERT_TRUE(ports->isVisible());
            ports->item(2, 0)->setText("89.991");
            ports->item(2, 1)->setCheckState(Qt::Checked);
            QApplication::processEvents();
            if (!capture.isEmpty() && model == 4)
                EXPECT_TRUE(window.grab().save(capture + ".ports.png"));
            run->click();
            ASSERT_EQ(tabs->currentIndex(), 3) << window.findChild<QLabel*>("solveMessage")->text().toStdString();
            for (int i = 0; i < field->count(); ++i)
                field->setCurrentIndex(i);
            EXPECT_TRUE(window.findChild<QLabel*>("solidSummary")->text().contains("700"));
            if (!capture.isEmpty() && model == 4)
            {
                field->setCurrentIndex(3);
                QApplication::processEvents();
                EXPECT_TRUE(window.grab().save(capture + ".import.png"));
            }
        }
    }
    window.loadSample();
    tabs->setCurrentIndex(2);
    EXPECT_FALSE(ports->isVisible());
}

TEST(Desktop, CenterlineScanAndPrestressedWall)
{
    MainWindow window;
    window.show();
    window.findChild<QComboBox*>("modelType")->setCurrentIndex(2);
    auto* open = window.findChild<QPushButton*>("openCenterline");
    ASSERT_TRUE(open);
    QTemporaryDir dir;
    const QString path = dir.filePath("vessel.csv");
    QApplication::setAttribute(Qt::AA_DontUseNativeDialogs);
    bool scanned = false;
    QTimer::singleShot(0, &window, [&] {
        auto* editor = window.findChild<QDialog*>("centerlineEditor");
        editor->findChild<QSpinBox*>("vesselScanLesion")->setValue(2);
        editor->findChild<QLineEdit*>("vesselScanScales")->setText("0, 1, 5");
        editor->findChild<QCheckBox*>("vesselScanFlow")->setChecked(true);
        QTimer watcher;
        QObject::connect(&watcher, &QTimer::timeout, editor, [&] {
            auto* table = editor->findChild<QTableWidget*>("vesselScanResults");
            if (!table)
                return;
            watcher.stop();
            auto* dialog = qobject_cast<QDialog*>(table->window());
            EXPECT_EQ(table->rowCount(), 3);
            if (table->rowCount() == 3)
            {
                EXPECT_GT(table->item(0, 6)->text().toDouble(), table->item(1, 6)->text().toDouble());
                EXPECT_GT(table->item(1, 6)->text().toDouble(), 0);
                EXPECT_TRUE(table->item(2, 6)->text().isEmpty());
            }
            QTimer::singleShot(100, dialog, [&, dialog] {
                auto* file = qobject_cast<QFileDialog*>(QApplication::activeModalWidget());
                if (file)
                {
                    const QFileInfo destination(path);
                    file->setDirectory(destination.absolutePath());
                    auto* filename = file->findChild<QLineEdit*>("fileNameEdit");
                    if (filename)
                    {
                        filename->setText(destination.fileName());
                        static_cast<QDialog*>(file)->accept();
                    }
                }
                dialog->reject();
            });
            scanned = true;
            dialog->findChild<QPushButton*>("exportVesselScan")->click();
        });
        watcher.start(25);
        editor->findChild<QPushButton*>("runVesselScan")->click();
        editor->findChild<QPushButton*>("acceptCenterline")->click();
        if (editor->isVisible())
        {
            ADD_FAILURE() << editor->findChild<QLabel*>("centerlineError")->text().toStdString();
            editor->reject();
        }
    });
    open->click();
    QApplication::setAttribute(Qt::AA_DontUseNativeDialogs, false);
    ASSERT_TRUE(scanned);
    QFile exported(path);
    ASSERT_TRUE(exported.open(QIODevice::ReadOnly));
    const auto csv = exported.readAll().trimmed().split('\n');
    ASSERT_EQ(csv.size(), 4);
    EXPECT_TRUE(csv[0].contains("min_area_mm2"));
    EXPECT_TRUE(csv[3].startsWith("5,-175,,,,,,"));

    auto* tabs = window.findChild<QTabWidget*>("workflow");
    ASSERT_TRUE(tabs->isTabEnabled(2));
    tabs->setCurrentIndex(2);
    ASSERT_EQ(window.findChild<QComboBox*>("solveMode")->currentIndex(), 0);
    window.findChild<QComboBox*>("wallMaterial")->setCurrentIndex(1);
    window.findChild<QDoubleSpinBox*>("wallReferencePressure")->setValue(90);
    window.findChild<QPushButton*>("runSolid")->click();
    EXPECT_EQ(tabs->currentIndex(), 3) << window.findChild<QLabel*>("solveMessage")->text().toStdString();
}

TEST(Desktop, PulsatileFlow)
{
    MainWindow window;
    window.show();
    window.loadSample();
    window.findChild<QPushButton*>("createModel")->click();
    window.findChild<QPushButton*>("applyReduction")->click();
    auto* tabs = window.findChild<QTabWidget*>("workflow");
    tabs->setCurrentIndex(2);
    auto* mode = window.findChild<QComboBox*>("solveMode");
    mode->setCurrentIndex(4);
    auto* field = window.findChild<QComboBox*>("solidField");
    ASSERT_EQ(field->count(), 6);
    auto* blood = window.findChild<QGroupBox*>("carreauYasuda");
    auto* wallModel = window.findChild<QGroupBox*>("dynamicWall");
    ASSERT_TRUE(blood && wallModel && wallModel->isEnabled());
    blood->setChecked(true);
    EXPECT_EQ(field->count(), 8);
    wallModel->setChecked(true);
    EXPECT_EQ(field->count(), 9);
    wallModel->setChecked(false);
    blood->setChecked(false);
    EXPECT_EQ(field->count(), 6);
    window.findChild<QPushButton*>("runSolid")->click();
    ASSERT_EQ(tabs->currentIndex(), 3) << window.findChild<QLabel*>("solveMessage")->text().toStdString();
    auto* slider = window.findChild<QSlider*>("pulseTime");
    auto* play = window.findChild<QPushButton*>("playSolid");
    auto* summary = window.findChild<QLabel*>("solidSummary");
    ASSERT_EQ(slider->maximum(), 15);
    EXPECT_TRUE(summary->text().contains("0.05 s"));
    slider->setValue(5);
    EXPECT_TRUE(summary->text().contains("0.3 s"));
    QApplication::processEvents();
    const auto capture = qEnvironmentVariable("BIOVASCULAR_CAPTURE");
    if (!capture.isEmpty())
        EXPECT_TRUE(window.grab().save(capture + ".pulse.png"));
    field->setCurrentIndex(1);
    field->setCurrentIndex(2);
    play->click();
    ASSERT_TRUE(play->isChecked());
    QElapsedTimer elapsed;
    elapsed.start();
    while (slider->value() == 5 && elapsed.elapsed() < 2000)
        QApplication::processEvents();
    EXPECT_NE(slider->value(), 5);
    for (int i = 3; i <= 5; ++i)
        field->setCurrentIndex(i);
    window.findChild<QDoubleSpinBox*>("pulseAmplitude")->setValue(0);
    EXPECT_FALSE(play->isChecked());
    EXPECT_FALSE(tabs->isTabEnabled(3));
    QTemporaryDir dir;
    QFile wave(dir.filePath("flow.csv"));
    ASSERT_TRUE(wave.open(QIODevice::WriteOnly));
    wave.write("time_s,flow_ml_min\n0,0.4\n0.1,0.6\n0.2,0.4\n");
    wave.close();
    window.findChild<QComboBox*>("inletType")->setCurrentIndex(2);
    window.findChild<QLineEdit*>("wavePath")->setText(wave.fileName());
    window.findChild<QGroupBox*>("rcr0")->setChecked(true);
    window.findChild<QSpinBox*>("pulseCycles")->setValue(2);
    if (!capture.isEmpty())
        EXPECT_TRUE(window.grab().save(capture + ".inlet.png"));
    window.findChild<QPushButton*>("runSolid")->click();
    ASSERT_EQ(tabs->currentIndex(), 3) << window.findChild<QLabel*>("solveMessage")->text().toStdString();
    EXPECT_EQ(slider->maximum(), 7);
    EXPECT_TRUE(summary->text().contains("0.5"));
    EXPECT_TRUE(summary->text().contains(QStringLiteral("端口周期未收敛")));
    field->setCurrentIndex(3);
    QApplication::processEvents();
    if (!capture.isEmpty())
        EXPECT_TRUE(window.grab().save(capture + ".tawss.png"));
    const QString path = dir.filePath("pulse.csv");
    QApplication::setAttribute(Qt::AA_DontUseNativeDialogs);
    QTimer::singleShot(100, [&path] {
        auto* dialog = qobject_cast<QFileDialog*>(QApplication::activeModalWidget());
        ASSERT_TRUE(dialog);
        dialog->selectFile(path);
        static_cast<QDialog*>(dialog)->accept();
    });
    window.findChild<QPushButton*>("exportPulse")->click();
    QApplication::setAttribute(Qt::AA_DontUseNativeDialogs, false);
    QFile exported(path);
    ASSERT_TRUE(exported.open(QIODevice::ReadOnly | QIODevice::Text));
    const auto rows = exported.readAll().trimmed().split('\n');
    ASSERT_GT(rows.size(), 17);
    EXPECT_EQ(rows.at(1).split(',').size(), 15);
    EXPECT_TRUE(rows.at(17).startsWith("wall,"));
    const auto wall = rows.at(17).split(',');
    ASSERT_EQ(wall.size(), 15);
    EXPECT_LT(wall[13].toDouble(), 0.01);
    EXPECT_GT(wall[14].toDouble(), 0.01);

    window.findChild<QSpinBox*>("pulseCycles")->setValue(1);
    auto* arteries = window.findChild<QTableWidget*>("arteries");
    ASSERT_TRUE(arteries);
    ASSERT_EQ(arteries->rowCount(),1);
    arteries->item(0,0)->setCheckState(Qt::Checked);
    blood->setChecked(true);
    wallModel->setChecked(true);
    window.findChild<QPushButton*>("runSolid")->click();
    ASSERT_EQ(tabs->currentIndex(), 3) << window.findChild<QLabel*>("solveMessage")->text().toStdString();
    ASSERT_EQ(slider->maximum(), 3);
    for (int i = 6; i <= 8; ++i)
    {
        field->setCurrentIndex(i);
        slider->setValue(i-5);
        QApplication::processEvents();
    }
    EXPECT_TRUE(summary->text().contains(QStringLiteral("管壁峰值位移")));
    EXPECT_TRUE(summary->text().contains("1D"));
    QTimer projectCheck;
    bool added = false;
    QObject::connect(&projectCheck,&QTimer::timeout,&window,[&] {
        auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
        if (!dialog)
            return;
        auto* table = dialog->findChild<QTableWidget*>("scenarios");
        if (table && !added)
        {
            added = true;
            dialog->findChild<QPushButton*>("projectAction2")->click();
            return;
        }
        EXPECT_TRUE(table && table->rowCount() == 1);
        dialog->reject();
    });
    projectCheck.start(100);
    window.findChild<QPushButton*>("pulseProject")->click();
    projectCheck.stop();
    EXPECT_TRUE(added);
    mode->setCurrentIndex(2);
    EXPECT_EQ(field->count(), 5);
}

TEST(Desktop, SimVascularCase)
{
    const auto path = qEnvironmentVariable("BIOVASCULAR_CASE_0159");
    if (path.isEmpty())
        GTEST_SKIP() << "Set BIOVASCULAR_CASE_0159 to the local 0159 case.json";
    MainWindow window;
    window.show();
    window.loadSample();
    auto* page = window.findChild<QTabWidget*>("workflow")->widget(0);
    auto actions = page->actions();
    auto action = std::find_if(actions.begin(),actions.end(),[](QAction* a) {
        return a->objectName() == "importSimVascular";
    });
    ASSERT_NE(action,actions.end());
    window.loadFile(path);
    auto* list = window.findChild<QListWidget*>("caseBoundaries");
    ASSERT_TRUE(list && list->isVisible());
    ASSERT_EQ(list->count(),9);
    EXPECT_FALSE(window.findChild<QGroupBox*>("dynamicWall")->isEnabled());
    EXPECT_TRUE(window.findChild<QGroupBox*>("carreauYasuda")->isEnabled());
    auto* ports = window.findChild<QTableWidget*>("vesselPorts");
    ASSERT_EQ(ports->rowCount(),4);
    EXPECT_EQ(ports->item(0,1)->checkState(),Qt::Checked);
    EXPECT_NEAR(ports->item(0,2)->text().toDouble()*133.322387415*10,2056.615935,1e-5);
    EXPECT_EQ(window.findChild<QComboBox*>("inletType")->currentIndex(),3);
    list->setCurrentRow(4);
    EXPECT_TRUE(ports->item(0,0)->isSelected());
    list->setCurrentRow(6);
    QApplication::processEvents();
    auto* view = window.findChild<QVTKOpenGLNativeWidget*>();
    ASSERT_TRUE(view);
    auto* render = view->renderWindow();
    auto* renderer = render->GetRenderers()->GetFirstRenderer();
    auto* actors = renderer->GetActors();
    actors->InitTraversal();
    vtkActor* inlet = nullptr;
    while (auto* part = actors->GetNextActor())
    {
        const double* rgb = part->GetProperty()->GetColor();
        if (part->GetVisibility() && rgb[0] > 0.99 && rgb[1] > 0.8 && rgb[2] < 0.01)
            inlet = part;
    }
    ASSERT_TRUE(inlet);
    const double* center = inlet->GetCenter();
    renderer->SetWorldPoint(center[0],center[1],center[2],1);
    renderer->WorldToDisplay();
    auto* interactor = render->GetInteractor();
    interactor->SetEventPosition(qRound(renderer->GetDisplayPoint()[0]),qRound(renderer->GetDisplayPoint()[1]));
    list->setCurrentRow(-1);
    interactor->LeftButtonPressEvent();
    interactor->LeftButtonReleaseEvent();
    EXPECT_EQ(list->currentRow(),6);
    const auto capture = qEnvironmentVariable("BIOVASCULAR_CASE_CAPTURE");
    if (!capture.isEmpty())
        EXPECT_TRUE(window.grab().save(capture));
    window.loadSample();
    EXPECT_EQ(list->count(),0);
}

TEST(Desktop, TwoWayFlow)
{
    MainWindow window;
    window.show();
    window.loadSample();
    window.findChild<QPushButton*>("createModel")->click();
    window.findChild<QPushButton*>("applyReduction")->click();
    auto* tabs = window.findChild<QTabWidget*>("workflow");
    tabs->setCurrentIndex(2);
    auto* mode = window.findChild<QComboBox*>("solveMode");
    mode->setCurrentIndex(1);
    mode->setCurrentIndex(2);
    auto* field = window.findChild<QComboBox*>("solidField");
    ASSERT_EQ(field->count(), 5);
    EXPECT_DOUBLE_EQ(window.findChild<QDoubleSpinBox*>("young")->value(), 1.2);
    EXPECT_DOUBLE_EQ(window.findChild<QDoubleSpinBox*>("poisson")->value(), 0.45);
    EXPECT_DOUBLE_EQ(window.findChild<QDoubleSpinBox*>("traction")->value(), 90);
    EXPECT_DOUBLE_EQ(window.findChild<QDoubleSpinBox*>("outletPressure")->value(), 89.99);
    EXPECT_DOUBLE_EQ(window.findChild<QDoubleSpinBox*>("density")->value(), 1050);
    EXPECT_DOUBLE_EQ(window.findChild<QDoubleSpinBox*>("viscosity")->value(), 0.0035);
    const auto capture = qEnvironmentVariable("BIOVASCULAR_CAPTURE");
    QApplication::processEvents();
    if (!capture.isEmpty())
        EXPECT_TRUE(window.grab().save(capture + ".two-way.png"));
    window.findChild<QPushButton*>("runSolid")->click();
    ASSERT_EQ(tabs->currentIndex(), 3) << window.findChild<QLabel*>("solveMessage")->text().toStdString();
    auto* summary = window.findChild<QLabel*>("solidSummary");
    EXPECT_TRUE(summary->text().contains(QStringLiteral("残差")));
    EXPECT_TRUE(summary->text().contains("mL/min"));
    EXPECT_TRUE(summary->text().contains("kPa"));
    EXPECT_TRUE(summary->text().contains("mm"));
    // Check the displayed mL/min scale, including the rigid-to-elastic change.
    const auto flowRow = summary->text().section('\n', 4, 4);
    EXPECT_NEAR(flowRow.section(")", 1).section(QStringLiteral("→"), 0, 0).toDouble(), 0.6415, 0.001);
    EXPECT_NEAR(flowRow.section(QStringLiteral("→"), -1).toDouble(), 0.7700, 0.001);
    for (int index : {4, 2, 3, 1})
    {
        field->setCurrentIndex(index);
        QApplication::processEvents();
        if (!capture.isEmpty())
            EXPECT_TRUE(window.grab().save(capture + ".field" + QString::number(index) + ".png"));
    }
    window.findChild<QPushButton*>("solveElectric")->click();
    ASSERT_EQ(field->count(), 10);
    EXPECT_EQ(field->currentIndex(), 5);
    if (!capture.isEmpty())
        EXPECT_TRUE(window.grab().save(capture + ".two-way-electric.png"));
    window.findChild<QComboBox*>("resultGeometry")->setCurrentIndex(1);
    tabs->setCurrentIndex(2);
    window.findChild<QDoubleSpinBox*>("density")->setValue(2);
    EXPECT_FALSE(tabs->isTabEnabled(3));
}

TEST(Desktop, CoupledFlow)
{
    MainWindow window;
    window.show();
    window.loadSample();
    window.findChild<QPushButton*>("createModel")->click();
    window.findChild<QPushButton*>("applyReduction")->click();
    auto* tabs = window.findChild<QTabWidget*>("workflow");
    tabs->setCurrentIndex(2);
    auto* mode = window.findChild<QComboBox*>("solveMode");
    auto* field = window.findChild<QComboBox*>("solidField");
    auto* play = window.findChild<QPushButton*>("playSolid");
    auto* geometry = window.findChild<QComboBox*>("resultGeometry");
    mode->setCurrentIndex(1);
    window.findChild<QPushButton*>("runSolid")->click();
    ASSERT_EQ(tabs->currentIndex(), 3);
    EXPECT_TRUE(window.findChild<QLabel*>("solidSummary")->text().contains(QStringLiteral("流量")));
    play->click();
    field->setCurrentIndex(2);
    EXPECT_FALSE(play->isEnabled());
    EXPECT_FALSE(play->isChecked());
    auto* view = window.findChild<QVTKOpenGLNativeWidget*>();
    QApplication::processEvents();
    const auto capture = qEnvironmentVariable("BIOVASCULAR_CAPTURE");
    if (!capture.isEmpty())
        EXPECT_TRUE(window.grab().save(capture + ".speed.png"));
    const auto speed = view->grabFramebuffer();
    geometry->setCurrentIndex(1);
    EXPECT_NE(speed, view->grabFramebuffer());
    field->setCurrentIndex(3);
    geometry->setCurrentIndex(0);
    if (!capture.isEmpty())
        EXPECT_TRUE(window.grab().save(capture + ".fluid-pressure.png"));
    EXPECT_NE(speed, view->grabFramebuffer());
    auto* compute = window.findChild<QPushButton*>("solveElectric");
    auto* magneticX = window.findChild<QDoubleSpinBox*>("magneticX");
    auto* electric = window.findChild<QLabel*>("electricSummary");
    ASSERT_TRUE(compute->isVisible());
    EXPECT_GT(view->width(), window.width()/3);
    EXPECT_DOUBLE_EQ(magneticX->value(), 3);
    const auto flowSummary = window.findChild<QLabel*>("solidSummary")->text();
    compute->click();
    ASSERT_EQ(field->count(), 9) << electric->text().toStdString();
    const auto narrowed = electric->text();
    EXPECT_TRUE(narrowed.contains(QStringLiteral("μV")));
    geometry->setCurrentIndex(1);
    EXPECT_NE(electric->text(), narrowed);
    if (!capture.isEmpty())
        EXPECT_TRUE(window.grab().save(capture + ".em-original.png"));
    geometry->setCurrentIndex(0);
    for (int index = 4; index < 9; ++index)
    {
        field->setCurrentIndex(index);
        QApplication::processEvents();
        EXPECT_FALSE(play->isEnabled());
        if (!capture.isEmpty())
            EXPECT_TRUE(window.grab().save(capture + ".em" + QString::number(index) + ".png"));
    }
    magneticX->setValue(-3);
    EXPECT_EQ(field->count(), 4);
    compute->click();
    EXPECT_EQ(electric->text(), narrowed);
    magneticX->setValue(0);
    EXPECT_EQ(field->count(), 4);
    compute->click();
    EXPECT_TRUE(electric->text().contains("0 W"));
    EXPECT_EQ(window.findChild<QLabel*>("solidSummary")->text(), flowSummary);
    field->setCurrentIndex(1);
    EXPECT_TRUE(play->isEnabled());
    tabs->setCurrentIndex(2);
    window.findChild<QDoubleSpinBox*>("viscosity")->setValue(0.5);
    EXPECT_FALSE(tabs->isTabEnabled(3));
    mode->setCurrentIndex(0);
    EXPECT_EQ(field->count(), 2);
}

TEST(Desktop, CompareHollowTube)
{
    MainWindow window;
    window.show();
    window.loadSample();
    auto* tabs = window.findChild<QTabWidget*>("workflow");
    ASSERT_TRUE(tabs);
    ASSERT_EQ(tabs->count(), 4);
    EXPECT_EQ(tabs->tabText(0), QStringLiteral("网格"));
    EXPECT_EQ(tabs->tabText(2), QStringLiteral("计算"));
    EXPECT_EQ(tabs->tabText(3), QStringLiteral("结果"));
    EXPECT_EQ(tabs->currentIndex(), 0);
    EXPECT_FALSE(tabs->isTabEnabled(3));
    window.findChild<QPushButton*>("createModel")->click();
    ASSERT_TRUE(tabs->isTabEnabled(2));
    window.findChild<QPushButton*>("applyReduction")->click();
    QApplication::processEvents();
    tabs->setCurrentIndex(1);
    auto* scroll = qobject_cast<QScrollArea*>(tabs->widget(1));
    ASSERT_TRUE(scroll);
    scroll->ensureWidgetVisible(window.findChild<QLabel*>("sectionArea"));
    QApplication::processEvents();
    ASSERT_TRUE(window.isWindowModified());
    EXPECT_TRUE(window.findChild<QLabel*>("sectionArea")->text().contains("管壁"));
    const auto capture = qEnvironmentVariable("BIOVASCULAR_CAPTURE");
    if (!capture.isEmpty())
        EXPECT_TRUE(window.grab().save(capture + ".narrow.png"));
    for (auto* action : window.findChildren<QAction*>())
        if (action->text() == "编辑控制笼")
            action->trigger();
    QApplication::processEvents();
    if (!capture.isEmpty())
        EXPECT_TRUE(window.grab().save(capture + ".hollow-cage.png"));
    ASSERT_EQ(window.findChildren<QVTKOpenGLNativeWidget*>().size(), 1);
    auto* view = window.findChild<QVTKOpenGLNativeWidget*>();
    auto* scene = view->renderWindow()->GetRenderers()->GetFirstRenderer();
    auto* camera = scene->GetActiveCamera();
    camera->Azimuth(12);
    double position[3];
    camera->GetPosition(position);
    tabs->setCurrentIndex(2);
    QApplication::processEvents();
    if (!capture.isEmpty())
        EXPECT_TRUE(window.grab().save(capture + ".calculation.png"));
    auto* choice = window.findChild<QComboBox*>("resultGeometry");
    ASSERT_TRUE(choice);
    window.findChild<QPushButton*>("runSolid")->click();
    ASSERT_EQ(tabs->currentIndex(), 3);
    EXPECT_EQ(scene->GetActiveCamera(), camera);
    for (int i = 0; i < 3; ++i)
        EXPECT_DOUBLE_EQ(camera->GetPosition()[i], position[i]);
    window.findChild<QComboBox*>("solidField")->setCurrentIndex(1);
    QApplication::processEvents();
    const auto current = view->grabFramebuffer();
    if (!capture.isEmpty())
        EXPECT_TRUE(window.grab().save(capture + ".current.png"));
    choice->setCurrentIndex(1);
    QApplication::processEvents();
    EXPECT_NE(current, view->grabFramebuffer());
    if (!capture.isEmpty())
        EXPECT_TRUE(window.grab().save(capture + ".original.png"));
    tabs->setCurrentIndex(0);
    EXPECT_TRUE(tabs->isTabEnabled(3));
    tabs->setCurrentIndex(3);
    EXPECT_EQ(choice->currentIndex(), 1);
    for (auto* action : window.findChildren<QAction*>())
        if (action->text() == "撤销")
            action->trigger();
    EXPECT_FALSE(window.isWindowModified());
    EXPECT_EQ(tabs->currentIndex(), 0);
    EXPECT_FALSE(tabs->isTabEnabled(3));
    tabs->setCurrentIndex(2);
    window.findChild<QPushButton*>("runSolid")->click();
    ASSERT_EQ(tabs->currentIndex(), 3);
    choice->setCurrentIndex(0);
    const auto restored = view->grabFramebuffer();
    choice->setCurrentIndex(1);
    EXPECT_EQ(restored, view->grabFramebuffer());
}

TEST(Desktop, CreateModels)
{
    MainWindow window;
    window.show();
    auto* type = window.findChild<QComboBox*>("modelType");
    auto* create = window.findChild<QPushButton*>("createModel");
    auto* profile = window.findChild<QComboBox*>("vesselProfile");
    auto* radius = window.findChild<QDoubleSpinBox*>("branchRadius");
    auto* angle = window.findChild<QDoubleSpinBox*>("branchAngle");
    auto* tabs = window.findChild<QTabWidget*>("workflow");
    ASSERT_TRUE(type && create && profile && radius && angle && tabs);
    ASSERT_EQ(type->count(), 4);
    EXPECT_EQ(type->currentIndex(), 2);
    create->click();
    const int solve = tabs->count() - 2;
    ASSERT_TRUE(tabs->isTabEnabled(solve));
    type->setCurrentIndex(3);
    EXPECT_TRUE(tabs->isTabEnabled(solve));
    EXPECT_FALSE(profile->isVisible());
    EXPECT_TRUE(radius->isVisible() && angle->isVisible());
    radius->setValue(0.8);
    angle->setValue(90);
    create->click();
    QApplication::processEvents();
    EXPECT_TRUE(tabs->isTabEnabled(solve));
    EXPECT_FALSE(tabs->isTabEnabled(solve + 1));
    if (qEnvironmentVariableIsSet("BIOVASCULAR_CAPTURE"))
        EXPECT_TRUE(window.grab().save(qEnvironmentVariable("BIOVASCULAR_CAPTURE") + ".hollow-branch.png"));
    QTemporaryDir temp;
    const auto path = temp.filePath("hollow-branch.vtu");
    ASSERT_TRUE(window.saveGeometry(path));
    bio::VtkMesh saved;
    ASSERT_EQ(bio::readMesh(path.toStdString(), saved), "");
    ASSERT_FALSE(saved.volume.cells.empty());
    // The upper inner point of the right outlet lies on its 45-degree axis in XZ.
    const double center = 1.2 + 2.4 / std::sqrt(2.);
    bool found = false;
    for (const auto& point : saved.volume.points)
        if (point.isApprox(Eigen::Vector3d(center, 0.8, center), 1e-6))
            found = true;
    EXPECT_TRUE(found);
    type->setCurrentIndex(0);
    EXPECT_FALSE(profile->isVisible() || radius->isVisible() || angle->isVisible());
    create->click();
    EXPECT_TRUE(tabs->isTabEnabled(solve));
    type->setCurrentIndex(2);
    EXPECT_TRUE(profile->isVisible());
    EXPECT_FALSE(radius->isVisible() || angle->isVisible());
}

TEST(Desktop, BranchSolvers)
{
    MainWindow window;
    window.show();
    auto* type = window.findChild<QComboBox*>("modelType");
    auto* create = window.findChild<QPushButton*>("createModel");
    auto* tabs = window.findChild<QTabWidget*>("workflow");
    auto* mode = window.findChild<QComboBox*>("solveMode");
    auto* right = window.findChild<QDoubleSpinBox*>("rightOutletPressure");
    auto* field = window.findChild<QComboBox*>("solidField");
    auto* summary = window.findChild<QLabel*>("solidSummary");
    ASSERT_TRUE(type && create && tabs && mode && right && field && summary);
    const int solve = tabs->count() - 2;
    const auto capture = qEnvironmentVariable("BIOVASCULAR_CAPTURE");
    type->setCurrentIndex(3);
    create->click();
    for (int model : {0, 1, 2, 3, 4})
    {
        tabs->setCurrentIndex(solve);
        mode->setCurrentIndex(model);
        EXPECT_EQ(right->isVisible(), model != 0);
        right->setValue(89.991);
        QApplication::processEvents();
        if (!capture.isEmpty() && model == 1)
            EXPECT_TRUE(window.grab().save(capture + ".branch-input.png"));
        window.findChild<QPushButton*>("runSolid")->click();
        ASSERT_EQ(tabs->currentIndex(), solve + 1)
            << model << " " << window.findChild<QLabel*>("solveMessage")->text().toStdString();
        if (model)
        {
            EXPECT_TRUE(summary->text().contains(QStringLiteral("左出口流量")));
            EXPECT_TRUE(summary->text().contains(QStringLiteral("右出口流量")));
        }
        for (int i = 0; i < field->count(); ++i)
        {
            field->setCurrentIndex(i);
            QApplication::processEvents();
            if (!capture.isEmpty() && (i == 2 || (model == 3 && i >= 4)))
                EXPECT_TRUE(window.grab().save(capture + QString(".branch-%1-%2.png").arg(model).arg(i)));
        }
    }
    tabs->setCurrentIndex(0);
    type->setCurrentIndex(2);
    create->click();
    tabs->setCurrentIndex(solve);
    mode->setCurrentIndex(1);
    EXPECT_FALSE(right->isVisible());
}

TEST(Desktop, VesselRibbon)
{
    MainWindow window;
    window.show();
    auto* ribbon = window.findChild<QTabBar*>("ribbon");
    auto* profile = window.findChild<QComboBox*>("vesselProfile");
    auto* create = window.findChild<QPushButton*>("createModel");
    auto* inspect = window.findChild<QAction*>("meshQuality");
    auto* quality = window.findChild<QLabel*>("qualitySummary");
    ASSERT_TRUE(ribbon && profile && create && inspect && quality);
    ASSERT_EQ(profile->count(), 5);
    const int solve = ribbon->count() - 2;
    const auto capture = qEnvironmentVariable("BIOVASCULAR_CAPTURE");
    for (int i = 0; i < profile->count(); ++i)
    {
        ribbon->setCurrentIndex(0);
        profile->setCurrentIndex(i);
        create->click();
        QApplication::processEvents();
        ASSERT_TRUE(ribbon->isTabEnabled(solve));
        EXPECT_FALSE(ribbon->isTabEnabled(solve + 1));
        EXPECT_FALSE(quality->isVisible());
        if (!capture.isEmpty())
            EXPECT_TRUE(window.grab().save(capture + QString(".vessel%1.png").arg(i)));
        inspect->trigger();
        QApplication::processEvents();
        EXPECT_TRUE(quality->isVisible());
        if (i == 2 && !capture.isEmpty())
            EXPECT_TRUE(window.grab().save(capture + ".quality.png"));
        ribbon->setCurrentIndex(solve);
        window.findChild<QPushButton*>("runSolid")->click();
        ASSERT_EQ(ribbon->currentIndex(), solve + 1) << i;
    }
}

TEST(Desktop, HollowTubePressure)
{
    MainWindow window;
    window.show();
    window.loadSample();
    auto* tabs = window.findChild<QTabWidget*>("workflow");
    auto* create = window.findChild<QPushButton*>("createModel");
    ASSERT_TRUE(tabs && create);
    // This workflow also runs from a deployment containing only Multiphysics.
    const int calculation = window.findChild<QAction*>("editCage") ? 2 : 1;
    const int results = calculation + 1;
    ASSERT_EQ(tabs->tabText(calculation), QStringLiteral("计算"));
    ASSERT_EQ(tabs->tabText(results), QStringLiteral("结果"));
    create->click();
    QApplication::processEvents();
    if (qEnvironmentVariableIsSet("BIOVASCULAR_CAPTURE"))
        EXPECT_TRUE(window.grab().save(qEnvironmentVariable("BIOVASCULAR_CAPTURE") + ".setup.png"));
    tabs->setCurrentIndex(calculation);
    auto* radius = window.findChild<QDoubleSpinBox*>("innerRadius");
    auto* thickness = window.findChild<QDoubleSpinBox*>("wallThickness");
    auto* run = window.findChild<QPushButton*>("runSolid");
    auto* field = window.findChild<QComboBox*>("solidField");
    auto* play = window.findChild<QPushButton*>("playSolid");
    auto* summary = window.findChild<QLabel*>("solidSummary");
    ASSERT_TRUE(radius && thickness && run && field && play && summary);
    run->click();
    ASSERT_EQ(tabs->currentIndex(), results) << summary->text().toStdString();
    const auto first = summary->text();
    QApplication::processEvents();
    if (qEnvironmentVariableIsSet("BIOVASCULAR_CAPTURE"))
        EXPECT_TRUE(window.grab().save(qEnvironmentVariable("BIOVASCULAR_CAPTURE") + ".pressure.png"));
    field->setCurrentIndex(1);
    play->click();
    tabs->setCurrentIndex(0);
    EXPECT_FALSE(play->isChecked());
    EXPECT_TRUE(tabs->isTabEnabled(results));
    auto* layers = window.findChild<QSpinBox*>("wallLayers");
    auto* growth = window.findChild<QDoubleSpinBox*>("wallGrowth");
    auto* direction = window.findChild<QComboBox*>("wallDirection");
    ASSERT_TRUE(layers && growth && direction);
    EXPECT_EQ(layers->value(), 2);
    EXPECT_EQ(direction->itemText(1), QStringLiteral("由外向内"));
    layers->setValue(4);
    growth->setValue(1.2);
    direction->setCurrentIndex(1);
    thickness->setValue(0.3);
    radius->setValue(1.2);
    create->click();
    EXPECT_FALSE(tabs->isTabEnabled(results));
    tabs->setCurrentIndex(calculation);
    run->click();
    ASSERT_EQ(tabs->currentIndex(), results) << summary->text().toStdString();
    EXPECT_NE(first, summary->text());
    EXPECT_FALSE(window.isWindowModified());
}

TEST(Desktop, TubeResults)
{
    MainWindow window;
    window.show();
    window.loadSample();
    QApplication::processEvents();
    auto* tabs = window.findChild<QTabWidget*>("workflow");
    ASSERT_TRUE(tabs && tabs->isTabEnabled(2));
    window.findChild<QPushButton*>("applyReduction")->click();
    ASSERT_TRUE(window.isWindowModified());
    tabs->setCurrentIndex(2);
    QApplication::processEvents();
    auto* view = window.findChild<QVTKOpenGLNativeWidget*>();
    auto* run = window.findChild<QPushButton*>("runSolid");
    auto* field = window.findChild<QComboBox*>("solidField");
    auto* play = window.findChild<QPushButton*>("playSolid");
    auto* load = window.findChild<QDoubleSpinBox*>("traction");
    auto* summary = window.findChild<QLabel*>("solidSummary");
    ASSERT_TRUE(view && run && field && play && load && summary);
    const auto original = view->grabFramebuffer();
    run->click();
    ASSERT_EQ(tabs->currentIndex(), 3) << summary->text().toStdString();
    const auto displacement = view->grabFramebuffer();
    EXPECT_NE(original, displacement);
    if (qEnvironmentVariableIsSet("BIOVASCULAR_CAPTURE"))
        EXPECT_TRUE(window.grab().save(qEnvironmentVariable("BIOVASCULAR_CAPTURE") + ".displacement.png"));
    field->setCurrentIndex(1);
    const auto stress = view->grabFramebuffer();
    EXPECT_NE(stress, displacement);
    if (qEnvironmentVariableIsSet("BIOVASCULAR_CAPTURE"))
        EXPECT_TRUE(window.grab().save(qEnvironmentVariable("BIOVASCULAR_CAPTURE") + ".solid.png"));
    play->click();
    const auto start = view->grabFramebuffer();
    EXPECT_NE(stress, start);
    QEventLoop loop;
    QTimer::singleShot(250, &loop, &QEventLoop::quit);
    loop.exec();
    EXPECT_NE(start, view->grabFramebuffer());
    tabs->setCurrentIndex(2);
    load->setValue(0);
    EXPECT_FALSE(play->isChecked());
    EXPECT_FALSE(tabs->isTabEnabled(3));
    EXPECT_EQ(original, view->grabFramebuffer());
    run->click();
    EXPECT_TRUE(summary->text().contains("0（应力单位）"));
    QApplication::processEvents();
    EXPECT_TRUE(window.isWindowModified());
    for (auto* item : window.findChildren<QAction*>())
        if (item->text() == "撤销")
            item->trigger();
    EXPECT_FALSE(window.isWindowModified());
}
#endif

int main(int argc, char** argv)
{
    QSurfaceFormat::setDefaultFormat(QVTKOpenGLNativeWidget::defaultFormat());
    QApplication app(argc, argv);
    installChinese(app);
    testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
