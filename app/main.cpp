#include "TetrahedronGeometry.h"

#include <QtGlobal>
#if defined(_MSC_VER) && _MSC_VER >= 1950 && QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
// Qt 5.14 uses stdext iterators removed in VS 2026. Use Qt's pointer fallback.
#undef QT_MAKE_CHECKED_ARRAY_ITERATOR
#undef QT_MAKE_UNCHECKED_ARRAY_ITERATOR
#define QT_MAKE_CHECKED_ARRAY_ITERATOR(x, n) (x)
#define QT_MAKE_UNCHECKED_ARRAY_ITERATOR(x) (x)
#endif

#include <QApplication>
#include <QMainWindow>
#include <QStatusBar>
#include <QSurfaceFormat>
#include <QVTKOpenGLNativeWidget.h>

#include <vtkActor.h>
#include <vtkCamera.h>
#include <vtkDataSetMapper.h>
#include <vtkGenericOpenGLRenderWindow.h>
#include <vtkNew.h>
#include <vtkPoints.h>
#include <vtkProperty.h>
#include <vtkRenderer.h>
#include <vtkUnstructuredGrid.h>

int main(int argc, char* argv[])
{
    QSurfaceFormat::setDefaultFormat(QVTKOpenGLNativeWidget::defaultFormat());
    QApplication app(argc, argv);
    QMainWindow window;
    window.setWindowTitle("BioVascular");
    window.resize(1100, 760);
    auto* view = new QVTKOpenGLNativeWidget(&window);
    window.setCentralWidget(view);

    vtkNew<vtkGenericOpenGLRenderWindow> renderWindow;
    view->setRenderWindow(renderWindow);
    vtkNew<vtkRenderer> renderer;
    renderWindow->AddRenderer(renderer);
    renderer->SetBackground(0.06, 0.10, 0.16);

    // Keep the original node order for both rendering and signed volume.
    const bio::Tetrahedron sample = {{
        {0, 0, 0}, {1, 0, 0}, {0, 1, 0}, {0, 0, 1}
    }};
    vtkNew<vtkPoints> points;
    points->SetDataTypeToDouble();
    for (const auto& point : sample)
        points->InsertNextPoint(point.data());

    vtkNew<vtkUnstructuredGrid> grid;
    grid->SetPoints(points);
    grid->Allocate(1);
    const vtkIdType ids[] = {0, 1, 2, 3};
    grid->InsertNextCell(VTK_TETRA, 4, ids);
    vtkNew<vtkDataSetMapper> mapper;
    mapper->SetInputData(grid);
    vtkNew<vtkActor> actor;
    actor->SetMapper(mapper);
    actor->GetProperty()->SetColor(0.20, 0.76, 0.73);
    actor->GetProperty()->EdgeVisibilityOn();
    actor->GetProperty()->SetEdgeColor(0.78, 0.97, 1.0);
    actor->GetProperty()->SetLineWidth(2.0);
    renderer->AddActor(actor);
    renderer->GetActiveCamera()->SetPosition(1.5, -2.0, 1.2);
    renderer->GetActiveCamera()->SetViewUp(0, 0, 1);
    renderer->ResetCamera();

    window.statusBar()->showMessage(
        QString("Sample tetrahedron    |    4 nodes    |    Signed volume  %1")
            .arg(bio::signedVolume(sample), 0, 'g', 8));
    window.show();
    renderWindow->Render();
    return app.exec();
}
