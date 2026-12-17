#include "MainWindow.h"
#include <QAction>
#include <QApplication>
#include <QComboBox>
#include <QDoubleSpinBox>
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
    QApplication::processEvents();
    const auto changed = summary->text();
    EXPECT_NE(baseline, changed);
    EXPECT_TRUE(undo->isEnabled());
    EXPECT_NE(original, view->grabFramebuffer());
    if (qEnvironmentVariableIsSet("BIOVASCULAR_CAPTURE"))
        EXPECT_TRUE(window.grab().save(qEnvironmentVariable("BIOVASCULAR_CAPTURE")));
    undo->trigger();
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

int main(int argc, char** argv)
{
    QSurfaceFormat::setDefaultFormat(QVTKOpenGLNativeWidget::defaultFormat());
    QApplication app(argc, argv);
    testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
