#include "CageView.h"
#include <vtkActor.h>
#include <vtkCellArray.h>
#include <vtkHandleWidget.h>
#include <vtkPoints.h>
#include <vtkPolyData.h>
#include <vtkPolyDataMapper.h>
#include <vtkProperty.h>
#include <vtkRenderer.h>
#include <vtkSphereHandleRepresentation.h>

CageView::CageView() = default;
CageView::~CageView() = default;

void CageView::setup(vtkRenderer* renderer, vtkRenderWindowInteractor* interactor)
{
    points->SetDataTypeToDouble();
    points->SetNumberOfPoints(12);
    vtkNew<vtkCellArray> lines;
    for (vtkIdType i = 0; i < 12; ++i)
    {
        const vtkIdType edge[] = {i, (i / 4) * 4 + (i + 1) % 4};
        lines->InsertNextCell(2, edge);
        if (i < 8)
        {
            const vtkIdType vertical[] = {i, i + 4};
            lines->InsertNextCell(2, vertical);
        }
    }

    vtkNew<vtkPolyData> data;
    data->SetPoints(points);
    data->SetLines(lines);
    vtkNew<vtkPolyDataMapper> mapper;
    mapper->SetInputData(data);
    wire->SetMapper(mapper);
    wire->GetProperty()->SetColor(0.35, 0.82, 1);
    wire->GetProperty()->SetLineWidth(2);
    wire->PickableOff();
    wire->VisibilityOff();
    renderer->AddActor(wire);

    for (auto& handle : handles)
    {
        vtkNew<vtkSphereHandleRepresentation> sphere;
        sphere->SetHandleSize(15);
        sphere->GetProperty()->SetColor(0.95, 0.98, 1);
        sphere->GetSelectedProperty()->SetColor(1, 0.45, 0.1);
        handle->SetRepresentation(sphere);
        handle->SetInteractor(interactor);
        handle->SetDefaultRenderer(renderer);
        handle->AllowHandleResizeOff();
    }
}

void CageView::show(const bio::FfdCage& cage)
{
    for (int layer : {0, 2})
        for (int i = 0; i < 4; ++i)
            points->SetPoint(4 * layer + i, cage.plane(layer)[i].data());
    setControls(cage.plane(1));
    wire->VisibilityOn();
    for (auto& handle : handles)
        handle->On();
}

void CageView::hide()
{
    wire->VisibilityOff();
    for (auto& handle : handles)
        handle->Off();
}

void CageView::setControls(const bio::ControlPlane& controls)
{
    for (int i = 0; i < 4; ++i)
    {
        auto position = controls[i];
        points->SetPoint(4 + i, position.data());
        handles[i]->GetHandleRepresentation()->SetWorldPosition(position.data());
    }
    points->Modified();
}

bio::ControlPlane CageView::readControls()
{
    bio::ControlPlane controls;
    for (int i = 0; i < 4; ++i)
    {
        handles[i]->GetHandleRepresentation()->GetWorldPosition(controls[i].data());
        points->SetPoint(4 + i, controls[i].data());
    }
    points->Modified();
    return controls;
}
