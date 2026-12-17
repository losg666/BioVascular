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

int main(int argc, char** argv)
{
    QSurfaceFormat::setDefaultFormat(QVTKOpenGLNativeWidget::defaultFormat());
    QApplication app(argc, argv);
    testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
