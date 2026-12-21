#ifdef BIOVASCULAR_BUILD_MFEM
#include <mfem.hpp>
#endif
#include "MainWindow.h"
#include "Translation.h"
#include <QApplication>
#include <QSurfaceFormat>
#include <QVTKOpenGLNativeWidget.h>

int main(int argc, char* argv[])
{
#ifdef MFEM_USE_OPENMP
    mfem::Device device("omp");
#endif
    QSurfaceFormat::setDefaultFormat(QVTKOpenGLNativeWidget::defaultFormat());
    QApplication app(argc, argv);
    installChinese(app);
    MainWindow window;
    window.show();
    const auto args = app.arguments();
    if (args.size() > 1)
        window.loadFile(args.at(1));
    else
        window.loadSample();
    return app.exec();
}
