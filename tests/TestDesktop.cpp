#include "MainWindow.h"
#include <QAction>
#include <QApplication>
#include <QDoubleSpinBox>
#include <QLabel>
#include <QPushButton>
#include <QStatusBar>
#include <QSurfaceFormat>
#include <QTableWidget>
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

int main(int argc, char** argv)
{
    QSurfaceFormat::setDefaultFormat(QVTKOpenGLNativeWidget::defaultFormat());
    QApplication app(argc, argv);
    testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
