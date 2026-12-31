#include "MainWindow.h"
#include "ThinVolume.h"
#include "Translation.h"
#include <QComboBox>
#include <QDialog>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QMouseEvent>
#include <QPushButton>
#include <QSpinBox>
#include <QScrollArea>
#include <QVTKOpenGLNativeWidget.h>
#include <vtkActor.h>
#include <vtkCamera.h>
#include <vtkCellData.h>
#include <vtkCellPicker.h>
#include <vtkDataSetMapper.h>
#include <vtkGenericOpenGLRenderWindow.h>
#include <vtkPolyData.h>
#include <vtkProperty.h>
#include <vtkRenderer.h>
#include <vtkUnsignedCharArray.h>
#include <algorithm>

namespace
{
class ThinDialog final : public QDialog
{
    Q_DECLARE_TR_FUNCTIONS(ThinDialog)
public:
    ThinDialog(vtkPolyData* input, QWidget* parent);
    bio::VtkMesh result;

private:
    bool eventFilter(QObject* object, QEvent* event) override;
    void showSource();
    void preview();
    void selectAll();
    void clearSelection();
    vtkNew<vtkPolyData> source;
    vtkNew<vtkGenericOpenGLRenderWindow> window;
    vtkNew<vtkRenderer> renderer;
    vtkNew<vtkDataSetMapper> mapper;
    vtkNew<vtkActor> actor;
    std::vector<bool> selected;
    QVTKOpenGLNativeWidget* view;
    QComboBox *side, *mode, *order;
    QDoubleSpinBox *thickness, *endThickness, *growth, *limit;
    QSpinBox *layers, *smooth;
    QLabel *summary;
    QPushButton *apply;
};

ThinDialog::ThinDialog(vtkPolyData* input, QWidget* parent) : QDialog(parent)
{
    setWindowTitle(tr("Thin volume mesh"));
    resize(1120,760);
    auto* row = new QHBoxLayout(this);
    view = new QVTKOpenGLNativeWidget;
    view->setMinimumSize(360,360);
    row->addWidget(view,1);
    view->setRenderWindow(window);
    window->AddRenderer(renderer);
    renderer->SetBackground(0.06,0.10,0.16);
    renderer->AddActor(actor);
    actor->SetMapper(mapper);
    actor->GetProperty()->EdgeVisibilityOn();
    actor->GetProperty()->SetEdgeColor(0.05,0.15,0.2);
    actor->GetProperty()->SetColor(0.22,0.78,0.73);
    source->ShallowCopy(input);
    selected.resize(source->GetNumberOfCells(),true);
    view->installEventFilter(this);

    auto* panel = new QWidget;
    auto* form = new QFormLayout(panel);
    form->setContentsMargins(0,0,0,0);
    form->setVerticalSpacing(7);
    auto* scroll = new QScrollArea;
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setMinimumWidth(444);
    scroll->setWidget(panel);
    row->addWidget(scroll);
    auto* hint = new QLabel(tr("Shift + click toggles a triangle. Open surfaces follow the first selected normal."));
    hint->setWordWrap(true);
    hint->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);
    hint->setMinimumHeight(3*hint->fontMetrics().lineSpacing());
    form->addRow(hint);
    auto* all = new QPushButton(tr("Select all"));
    auto* clear = new QPushButton(tr("Clear selection"));
    connect(all,&QPushButton::clicked,this,&ThinDialog::selectAll);
    connect(clear,&QPushButton::clicked,this,&ThinDialog::clearSelection);
    form->addRow(all,clear);
    side = new QComboBox;
    side->addItems({tr("Outward"),tr("Inward"),tr("Both sides")});
    mode = new QComboBox;
    mode->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    mode->setObjectName("thinMode");
    mode->addItems({tr("Uniform"),tr("Linear along Z"),tr("VTP Thickness")});
    form->addRow(tr("Extrusion"),side);
    form->addRow(tr("Thickness mode"),mode);
    thickness = new QDoubleSpinBox;
    endThickness = new QDoubleSpinBox;
    for (auto* box : {thickness,endThickness})
    {
        box->setDecimals(5);
        box->setRange(0.00001,10000);
        box->setSingleStep(0.05);
        box->setValue(0.2);
        box->setSuffix(" mm");
    }
    form->addRow(tr("Thickness / Z min"),thickness);
    form->addRow(tr("Thickness at Z max"),endThickness);
    layers = new QSpinBox;
    layers->setObjectName("thinLayers");
    layers->setRange(1,16);
    layers->setValue(2);
    growth = new QDoubleSpinBox;
    growth->setRange(1,2);
    growth->setSingleStep(0.05);
    order = new QComboBox;
    order->addItems({tr("Inside out"),tr("Outside in")});
    smooth = new QSpinBox;
    smooth->setRange(0,20);
    smooth->setValue(1);
    limit = new QDoubleSpinBox;
    limit->setRange(0,100);
    limit->setSingleStep(0.1);
    limit->setSpecialValueText(tr("Off"));
    form->addRow(tr("Layers"),layers);
    form->addRow(tr("Growth"),growth);
    form->addRow(tr("Growth direction"),order);
    form->addRow(tr("Normal smoothing"),smooth);
    form->addRow(tr("Limit / min edge"),limit);
    summary = new QLabel;
    summary->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);
    summary->setMinimumHeight(5*summary->fontMetrics().lineSpacing());
    summary->setWordWrap(true);
    summary->setObjectName("thinSummary");
    form->addRow(summary);
    auto* back = new QPushButton(tr("Source"));
    auto* check = new QPushButton(tr("Preview"));
    check->setObjectName("thinPreview");
    apply = new QPushButton(tr("Generate"));
    apply->setObjectName("thinApply");
    auto* cancel = new QPushButton(tr("Cancel"));
    check->setDefault(true);
    form->addRow(back,check);
    form->addRow(cancel,apply);
    connect(back,&QPushButton::clicked,this,&ThinDialog::showSource);
    connect(check,&QPushButton::clicked,this,&ThinDialog::preview);
    connect(apply,&QPushButton::clicked,this,&QDialog::accept);
    connect(cancel,&QPushButton::clicked,this,&QDialog::reject);
    for (auto* box : {side,mode,order})
        connect(box,qOverload<int>(&QComboBox::currentIndexChanged),this,&ThinDialog::showSource);
    for (auto* box : {layers,smooth})
        connect(box,qOverload<int>(&QSpinBox::valueChanged),this,&ThinDialog::showSource);
    for (auto* box : {thickness,endThickness,growth,limit})
        connect(box,qOverload<double>(&QDoubleSpinBox::valueChanged),this,&ThinDialog::showSource);
    scroll->setFixedWidth(std::max(444,form->minimumSize().width()+24));
    showSource();
    renderer->ResetCamera();
    renderer->GetActiveCamera()->Azimuth(34);
    renderer->GetActiveCamera()->Elevation(32);
    renderer->ResetCameraClippingRange();
}

void ThinDialog::selectAll()
{
    std::fill(selected.begin(),selected.end(),true);
    showSource();
}

void ThinDialog::clearSelection()
{
    std::fill(selected.begin(),selected.end(),false);
    showSource();
}

bool ThinDialog::eventFilter(QObject* object, QEvent* event)
{
    if (object == view && event->type() == QEvent::MouseButtonPress && !apply->isEnabled())
    {
        auto* mouse = static_cast<QMouseEvent*>(event);
        if (mouse->button() == Qt::LeftButton && mouse->modifiers().testFlag(Qt::ShiftModifier))
        {
            vtkNew<vtkCellPicker> picker;
            picker->SetTolerance(0.0001);
            const double scale = view->devicePixelRatioF();
            if (picker->Pick(mouse->pos().x()*scale,(view->height()-1-mouse->pos().y())*scale,0,renderer))
            {
                const auto id = picker->GetCellId();
                if (id >= 0 && std::size_t(id) < selected.size())
                    selected[id] = !selected[id];
                showSource();
            }
            return true;
        }
    }
    return QDialog::eventFilter(object,event);
}

void ThinDialog::showSource()
{
    // Never apply a preview after a parameter or selection has changed.
    apply->setEnabled(false);
    result = {};
    thickness->setEnabled(mode->currentIndex() != 2);
    endThickness->setEnabled(mode->currentIndex() == 1);
    vtkNew<vtkUnsignedCharArray> colors;
    colors->SetNumberOfComponents(3);
    for (bool pick : selected)
        if (pick) colors->InsertNextTuple3(52,194,187);
        else colors->InsertNextTuple3(114,123,135);
    source->GetCellData()->SetScalars(colors);
    mapper->SetInputData(source);
    mapper->SetScalarModeToUseCellData();
    mapper->ScalarVisibilityOn();
    summary->setText(tr("Selected %1 / %2").arg(std::count(selected.begin(),selected.end(),true)).arg(selected.size()));
    renderer->ResetCameraClippingRange();
    if (isVisible()) window->Render();
}

void ThinDialog::preview()
{
    bio::ThinOptions settings;
    for (std::size_t i = 0; i < selected.size(); ++i)
        if (selected[i]) settings.selection.push_back(i);
    if (settings.selection.empty())
    {
        summary->setText(tr("Select at least one triangle."));
        return;
    }
    settings.side = static_cast<bio::OffsetSide>(side->currentIndex());
    settings.mode = static_cast<bio::ThicknessMode>(mode->currentIndex());
    settings.thickness = thickness->value();
    settings.endThickness = endThickness->value();
    settings.layers = {layers->value(),growth->value(),order->currentIndex() == 1};
    settings.smoothing = smooth->value();
    settings.edgeLimit = limit->value();
    try
    {
        auto preview = bio::extrudeSurface(source,settings);
        result = std::move(preview.mesh);
        mapper->SetInputData(result.data);
        mapper->ScalarVisibilityOff();
        renderer->ResetCamera();
        window->Render();
        summary->setText(tr("%1 Tet4\nMin J %2\nMax edge ratio %3\nThickness %4 – %5 mm\nLimited nodes %6")
            .arg(result.volume.cells.size()).arg(preview.minJacobian,0,'g',4).arg(preview.maxEdgeRatio,0,'g',4)
            .arg(preview.minThickness,0,'g',5).arg(preview.maxThickness,0,'g',5).arg(preview.limited));
        apply->setEnabled(true);
    }
    catch (const std::exception& error)
    {
        showSource();
        summary->setText(translatedError(error.what()));
    }
}
}

void MainWindow::createThinVolume()
{
    auto* source = vtkPolyData::SafeDownCast(current.data);
    if (!source) return;
    ThinDialog dialog(source,this);
    if (dialog.exec() == QDialog::Accepted && dialog.result.data)
        installMesh(std::move(dialog.result),tr("Thin volume mesh"));
}
