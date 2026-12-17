#include "MainWindow.h"
#include <QApplication>
#include <QSurfaceFormat>
#include <QVTKOpenGLNativeWidget.h>

int main(int argc, char* argv[])
{
    QSurfaceFormat::setDefaultFormat(QVTKOpenGLNativeWidget::defaultFormat());
    QApplication app(argc, argv);
    MainWindow window;
    window.show();
    const auto args = app.arguments();
    if (args.size() > 1)
        window.loadFile(args.at(1));
    else
        window.loadSample();
    return app.exec();
}
