#pragma once
#include "QtCompat.h"
#include "TubeElasticity.h"
#include "PressureSample.h"
#include <QDialog>
#include <QTimer>
#include <vtkNew.h>
#include <vtkSmartPointer.h>

class QComboBox;
class QDoubleSpinBox;
class QLabel;
class QPushButton;
class vtkDataSetMapper;
class vtkGenericOpenGLRenderWindow;
class vtkPointSet;
class vtkRenderer;
class vtkScalarBarActor;

class SolidDialog final : public QDialog
{
public:
    // Without a source mesh, create the independent hollow-tube pressure sample.
    explicit SolidDialog(QWidget* parent, const bio::MeshData* mesh = nullptr,
                         const PressureSample* sample = nullptr);
    PressureSample pressureSample() const;
    ~SolidDialog() override;

private:
    void invalidate();
    void rebuildTube();
    void solve();
    void showField();
    void showFrame();
    void animate(bool playing);
    void advance();

    bio::MeshData source;
    bio::ElasticResult result;
    bio::MeshData original;
    bio::ElasticResult baseline;
    QComboBox* geometry = nullptr;
    double initialRadius = 0;
    vtkSmartPointer<vtkPointSet> grid;
    vtkNew<vtkGenericOpenGLRenderWindow> window;
    vtkNew<vtkRenderer> renderer;
    vtkNew<vtkDataSetMapper> mapper;
    vtkNew<vtkScalarBarActor> legend;
    QDoubleSpinBox *young, *poisson, *traction, *scale;
    QDoubleSpinBox *radius = nullptr, *thickness = nullptr;
    QComboBox *clamp = nullptr, *field;
    QLabel* summary;
    QPushButton* play;
    QTimer timer;
    int frame = 0;
};
