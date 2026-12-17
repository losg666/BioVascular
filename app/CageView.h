#pragma once
#include "FfdCage.h"
#include <vtkNew.h>

class vtkActor;
class vtkHandleWidget;
class vtkPoints;
class vtkRenderer;
class vtkRenderWindowInteractor;

class CageView
{
public:
    CageView();
    ~CageView();
    void setup(vtkRenderer* renderer, vtkRenderWindowInteractor* interactor);
    void show(const bio::FfdCage& cage);
    void hide();
    void setControls(const bio::ControlPlane& controls);
    bio::ControlPlane readControls();

    std::array<vtkNew<vtkHandleWidget>, 4> handles;

private:
    vtkNew<vtkPoints> points;
    vtkNew<vtkActor> wire;
};
