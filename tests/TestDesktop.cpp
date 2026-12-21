#include "MainWindow.h"
#include <QAction>
#include <QApplication>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QDialog>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QStatusBar>
#include <QSurfaceFormat>
#include <QTableWidget>
#include <QTemporaryDir>
#include <QTimer>
#include <QVTKOpenGLNativeWidget.h>
#include <vtkRenderWindow.h>
#include <vtkRenderWindowInteractor.h>
#include <vtkRenderer.h>
#include <vtkRendererCollection.h>
#include <gtest/gtest.h>

TEST(Desktop, NarrowAndRestore)
{
    MainWindow window;
    window.show();
    window.loadSample();
    QApplication::processEvents();
    auto* view = window.findChild<QVTKOpenGLNativeWidget*>();
    auto* table = window.findChild<QTableWidget*>();
    auto* filter = window.findChild<QDoubleSpinBox*>("qualityThreshold");
    auto* summary = window.findChild<QLabel*>("qualitySummary");
    auto* apply = window.findChild<QPushButton*>("applyReduction");
    QAction* undo = nullptr;
    QAction* redo = nullptr;
    for (auto* action : window.findChildren<QAction*>())
    {
        if (action->text() == "Undo")
            undo = action;
        if (action->text() == "Redo")
            redo = action;
    }
    ASSERT_TRUE(view && table && filter && summary && apply && undo && redo);
    EXPECT_TRUE(window.statusBar()->currentMessage().contains("768 cells"));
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
    EXPECT_EQ(summary->text().section("original", 0, 0), twice.section("original", 0, 0));
    window.loadSample();
    EXPECT_FALSE(undo->isEnabled());
    EXPECT_FALSE(redo->isEnabled());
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
        if (action->text() == "Edit cage")
            edit = action;
        if (action->text() == "Undo")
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
            EXPECT_TRUE(window.statusBar()->currentMessage().startsWith("Rejected"));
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
    for (auto* action : window.findChildren<QAction*>())
        if (action->text() == "Branch sample")
            action->trigger();
    QApplication::processEvents();
    auto* region = window.findChild<QComboBox*>();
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
TEST(Desktop, CompareHollowTube)
{
    MainWindow window;
    window.show();
    window.loadSample();
    window.findChild<QAction*>("tubePressure")->trigger();
    QApplication::processEvents();
    auto* setup = window.findChild<QDialog*>("solidDialog");
    ASSERT_TRUE(setup);
    setup->findChild<QPushButton*>("editHollowTube")->click();
    QApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    QApplication::processEvents();
    auto* solve = window.findChild<QAction*>("solidAnalysis");
    ASSERT_TRUE(solve && solve->isEnabled());
    window.findChild<QPushButton*>("applyReduction")->click();
    QApplication::processEvents();
    ASSERT_TRUE(window.isWindowModified());
    EXPECT_TRUE(window.findChild<QLabel*>("sectionArea")->text().contains("Wall Area"));
    const auto capture = qEnvironmentVariable("BIOVASCULAR_CAPTURE");
    if (!capture.isEmpty())
        EXPECT_TRUE(window.grab().save(capture + ".narrow.png"));
    for (auto* action : window.findChildren<QAction*>())
        if (action->text() == "Edit cage")
            action->trigger();
    QApplication::processEvents();
    if (!capture.isEmpty())
        EXPECT_TRUE(window.grab().save(capture + ".hollow-cage.png"));
    solve->trigger();
    QApplication::processEvents();
    auto* dialog = window.findChild<QDialog*>("solidDialog");
    ASSERT_TRUE(dialog);
    auto* choice = dialog->findChild<QComboBox*>("resultGeometry");
    auto* view = dialog->findChild<QVTKOpenGLNativeWidget*>();
    ASSERT_TRUE(choice && view);
    dialog->findChild<QPushButton*>("runSolid")->click();
    ASSERT_TRUE(choice->isEnabled());
    dialog->findChild<QComboBox*>("solidField")->setCurrentIndex(1);
    QApplication::processEvents();
    const auto current = view->grabFramebuffer();
    if (!capture.isEmpty())
        EXPECT_TRUE(dialog->grab().save(capture + ".current.png"));
    choice->setCurrentIndex(1);
    QApplication::processEvents();
    EXPECT_NE(current, view->grabFramebuffer());
    if (!capture.isEmpty())
        EXPECT_TRUE(dialog->grab().save(capture + ".original.png"));
    dialog->findChild<QDoubleSpinBox*>("traction")->setValue(3);
    EXPECT_FALSE(choice->isEnabled());
    dialog->close();
    QApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    for (auto* action : window.findChildren<QAction*>())
        if (action->text() == "Undo")
            action->trigger();
    EXPECT_FALSE(window.isWindowModified());
    solve->trigger();
    QApplication::processEvents();
    dialog = window.findChild<QDialog*>("solidDialog");
    ASSERT_TRUE(dialog);
    dialog->findChild<QPushButton*>("runSolid")->click();
    view = dialog->findChild<QVTKOpenGLNativeWidget*>();
    choice = dialog->findChild<QComboBox*>("resultGeometry");
    ASSERT_TRUE(choice && choice->isEnabled());
    const auto restored = view->grabFramebuffer();
    choice->setCurrentIndex(1);
    EXPECT_EQ(restored, view->grabFramebuffer());
    dialog->close();
}

TEST(Desktop, HollowTubePressure)
{
    MainWindow window;
    window.show();
    window.loadSample();
    auto* action = window.findChild<QAction*>("tubePressure");
    ASSERT_TRUE(action);
    action->trigger();
    QApplication::processEvents();
    auto* dialog = window.findChild<QDialog*>("solidDialog");
    ASSERT_TRUE(dialog && dialog->isVisible());
    auto* radius = dialog->findChild<QDoubleSpinBox*>("innerRadius");
    auto* thickness = dialog->findChild<QDoubleSpinBox*>("wallThickness");
    auto* run = dialog->findChild<QPushButton*>("runSolid");
    auto* field = dialog->findChild<QComboBox*>("solidField");
    auto* play = dialog->findChild<QPushButton*>("playSolid");
    auto* summary = dialog->findChild<QLabel*>("solidSummary");
    ASSERT_TRUE(radius && thickness && run && field && play && summary);
    run->click();
    ASSERT_TRUE(field->isEnabled()) << summary->text().toStdString();
    const auto first = summary->text();
    if (qEnvironmentVariableIsSet("BIOVASCULAR_CAPTURE"))
        EXPECT_TRUE(dialog->grab().save(qEnvironmentVariable("BIOVASCULAR_CAPTURE") + ".pressure.png"));
    field->setCurrentIndex(1);
    play->click();
    thickness->setValue(0.3);
    EXPECT_FALSE(play->isChecked());
    EXPECT_FALSE(field->isEnabled());
    radius->setValue(1.2);
    run->click();
    ASSERT_TRUE(field->isEnabled()) << summary->text().toStdString();
    EXPECT_NE(first, summary->text());
    dialog->close();
    EXPECT_FALSE(window.isWindowModified());
}

TEST(Desktop, TubeResults)
{
    MainWindow window;
    window.show();
    window.loadSample();
    QApplication::processEvents();
    auto* action = window.findChild<QAction*>("solidAnalysis");
    ASSERT_TRUE(action && action->isEnabled());
    window.findChild<QPushButton*>("applyReduction")->click();
    ASSERT_TRUE(window.isWindowModified());
    action->trigger();
    QApplication::processEvents();
    auto* dialog = window.findChild<QDialog*>("solidDialog");
    ASSERT_TRUE(dialog && dialog->isVisible());
    auto* view = dialog->findChild<QVTKOpenGLNativeWidget*>();
    auto* run = dialog->findChild<QPushButton*>("runSolid");
    auto* field = dialog->findChild<QComboBox*>("solidField");
    auto* play = dialog->findChild<QPushButton*>("playSolid");
    auto* load = dialog->findChild<QDoubleSpinBox*>("traction");
    auto* summary = dialog->findChild<QLabel*>("solidSummary");
    ASSERT_TRUE(view && run && field && play && load && summary);
    const auto original = view->grabFramebuffer();
    run->click();
    ASSERT_TRUE(field->isEnabled()) << summary->text().toStdString();
    const auto displacement = view->grabFramebuffer();
    EXPECT_NE(original, displacement);
    if (qEnvironmentVariableIsSet("BIOVASCULAR_CAPTURE"))
        EXPECT_TRUE(dialog->grab().save(qEnvironmentVariable("BIOVASCULAR_CAPTURE") + ".displacement.png"));
    field->setCurrentIndex(1);
    const auto stress = view->grabFramebuffer();
    EXPECT_NE(stress, displacement);
    if (qEnvironmentVariableIsSet("BIOVASCULAR_CAPTURE"))
        EXPECT_TRUE(dialog->grab().save(qEnvironmentVariable("BIOVASCULAR_CAPTURE") + ".solid.png"));
    play->click();
    const auto start = view->grabFramebuffer();
    EXPECT_NE(stress, start);
    QEventLoop loop;
    QTimer::singleShot(250, &loop, &QEventLoop::quit);
    loop.exec();
    EXPECT_NE(start, view->grabFramebuffer());
    load->setValue(0);
    EXPECT_FALSE(play->isChecked());
    EXPECT_FALSE(field->isEnabled());
    EXPECT_EQ(original, view->grabFramebuffer());
    run->click();
    EXPECT_TRUE(summary->text().contains("0 (stress)"));
    dialog->close();
    QApplication::processEvents();
    EXPECT_TRUE(window.isWindowModified());
    for (auto* item : window.findChildren<QAction*>())
        if (item->text() == "Undo")
            item->trigger();
    EXPECT_FALSE(window.isWindowModified());
}
#endif

int main(int argc, char** argv)
{
    QSurfaceFormat::setDefaultFormat(QVTKOpenGLNativeWidget::defaultFormat());
    QApplication app(argc, argv);
    testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
