#include "MeshValidation.h"
#include "MorphPage.h"
#include "TubeMorph.h"
#include "SectionArea.h"
#include "Translation.h"
#include <QAction>
#include <QCheckBox>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QGroupBox>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QScrollArea>
#include <QStatusBar>
#include <QTabWidget>
#include <QToolBar>
#include <QToolButton>
#include <QWheelEvent>
#include <vtkCommand.h>
#include <vtkHandleWidget.h>
#include <vtkRenderer.h>
#include <vtkRenderWindow.h>
#include <algorithm>

// Let the surrounding scroll area handle the wheel without changing the edit interval.
class IntervalSpinBox final : public QDoubleSpinBox
{
    void wheelEvent(QWheelEvent* event) override { event->ignore(); }
};

MorphPage::MorphPage(const WorkbenchContext& context) : context(context)
{
    auto* scroll = new QScrollArea;
    scroll->setWidgetResizable(true);
    auto* tools = new QWidget;
    scroll->setWidget(tools);
    page = context.tabs->addTab(scroll, tr("Morph"));
    auto* layout = new QVBoxLayout(tools);
    auto* renderer = context.renderer;
    auto* renderWindow = renderer->GetRenderWindow();
    auto* bar = context.toolbar;
    cageView.setup(renderer, renderWindow->GetInteractor());
    for (auto& handle : cageView.handles)
    {
        handle->AddObserver(vtkCommand::InteractionEvent, this, &MorphPage::previewCage);
        handle->AddObserver(vtkCommand::EndInteractionEvent, this, &MorphPage::finishCage);
    }
    editCage = bar->addAction(tr("Edit cage"));
    editCage->setObjectName("editCage");
    editCage->setCheckable(true);
    scroll->addAction(editCage);
    layout->addWidget(new QLabel(tr("<b>Local narrowing along Z</b>")));
    auto* form = new QFormLayout;
    start = new IntervalSpinBox;
    end = new IntervalSpinBox;
    start->setObjectName("startZ");
    end->setObjectName("endZ");
    for (auto* box : {start, end})
    {
        box->setDecimals(8);
        box->setRange(-1e12, 1e12);
        box->setKeyboardTracking(false);
        connect(box, qOverload<double>(&QDoubleSpinBox::valueChanged), this, &MorphPage::clearRegions);
    }
    region = new QComboBox;
    region->setObjectName("meshRegion");
    region->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    region->setMinimumContentsLength(18);
    detect = new QPushButton(tr("Find regions"));
    connect(detect, &QPushButton::clicked, this, &MorphPage::findRegions);
    reduction = new QDoubleSpinBox;
    reduction->setObjectName("reduction");
    reduction->setRange(0.01, 100);
    reduction->setValue(25);
    reduction->setSuffix(" %");
    limit = new QDoubleSpinBox;
    limit->setObjectName("minimumQuality");
    limit->setRange(0, 1);
    limit->setDecimals(4);
    limit->setSingleStep(0.01);
    form->addRow(tr("Start Z"), start);
    form->addRow(tr("End Z"), end);
    auto* full = new QPushButton(tr("Use full Z range"));
    full->setObjectName("fullRange");
    form->addRow(full);
    connect(full, &QPushButton::clicked, this, &MorphPage::useFullRange);
    connect(editCage, &QAction::toggled, full, &QPushButton::setDisabled);
    form->addRow(detect, region);
    form->addRow(tr("Radius reduction"), reduction);
    form->addRow(tr("Minimum |scaled J|"), limit);
    layout->addLayout(form);
    apply = new QPushButton(tr("Apply narrowing"));
    apply->setObjectName("applyReduction");
    layout->addWidget(apply);
    section = new QLabel;
    section->setObjectName("sectionArea");
    layout->addWidget(section);
    connect(region, qOverload<int>(&QComboBox::currentIndexChanged), section, &QLabel::clear);
    connect(apply, &QPushButton::clicked, this, &MorphPage::applyReduction);

    auto* edit = new QToolButton;
    edit->setDefaultAction(editCage);
    edit->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    layout->addWidget(edit);
    auto* group = new QGroupBox(tr("Control displacement"));
    auto* move = new QFormLayout(group);
    target = new QComboBox;
    target->setObjectName("moveTarget");
    target->addItem(tr("Middle plane"));
    for (int i = 0; i < 4; ++i)
        target->addItem(tr("Point %1 (%2)").arg(i + 1).arg(QStringList{"-X -Y", "+X -Y", "+X +Y", "-X +Y"}[i]));
    move->addRow(tr("Move"), target);
    for (int i = 0; i < 3; ++i)
    {
        const QString name = QString("XYZ").mid(i, 1);
        axes[i] = new QCheckBox(name);
        axes[i]->setObjectName("axis" + name);
        axes[i]->setChecked(true);
        offsets[i] = new IntervalSpinBox;
        offsets[i]->setObjectName("delta" + name);
        offsets[i]->setDecimals(8);
        offsets[i]->setRange(-1e12, 1e12);
        offsets[i]->setSingleStep(0.01);
        connect(axes[i], &QCheckBox::toggled, offsets[i], &QDoubleSpinBox::setEnabled);
        move->addRow(axes[i], offsets[i]);
    }
    move->addRow(new QLabel(tr("Unchecked axes stay fixed during drag and move.")));
    auto* shift = new QPushButton(tr("Apply displacement"));
    shift->setObjectName("moveControls");
    connect(shift, &QPushButton::clicked, this, &MorphPage::moveControls);
    move->addRow(shift);
    group->setEnabled(false);
    connect(editCage, &QAction::toggled, group, &QGroupBox::setEnabled);
    layout->addWidget(group);
    connect(editCage, &QAction::toggled, this, &MorphPage::toggleCage);
    layout->addStretch();
    editCage->setEnabled(false);
    context.tabs->setTabEnabled(page, false);
}

MorphPage::~MorphPage()
{
    cageView.hide();
}

void MorphPage::meshReplaced(MeshOrigin origin)
{
    editCage->setChecked(false);
    const bool enabled = !context.mesh.cells.empty();
    editCage->setEnabled(enabled);
    context.tabs->setTabEnabled(page, enabled);
    if (!enabled)
        return;
    useFullRange();
    for (auto* offset : offsets)
        offset->setValue(0);
    if (origin == MeshOrigin::Branch)
    {
        start->setValue(0);
        findRegions();
        region->setCurrentIndex(1);
    }
}

void MorphPage::meshEdited()
{
    // Our own commits keep the original FFD binding for subsequent drags.
    if (!committing)
    {
        editCage->setChecked(false);
        section->clear();
    }
}

bool MorphPage::activatePage(int active)
{
    if (active != page)
        editCage->setChecked(false);
    return false;
}

void MorphPage::clearRegions()
{
    regions.clear();
    region->clear();
    region->addItem(tr("All nodes in interval"));
}

void MorphPage::findRegions()
{
    clearRegions();
    regions = bio::connectedRegions(context.mesh, start->value(), end->value());
    for (const auto& nodes : regions)
    {
        double x = 0;
        for (auto index : nodes)
            x += context.mesh.points[index].x();
        region->addItem(tr("%1: X=%2 (%3)").arg(region->count()).arg(x / nodes.size(), 0, 'g', 4)
                        .arg(nodes.size()));
    }
    context.status->showMessage(tr("Found %1 connected regions in the open Z interval").arg(regions.size()), 5000);
}

std::span<const std::size_t> MorphPage::selectedRegion() const
{
    const int index = region->currentIndex();
    if (index <= 0)
        return {};
    return regions.at(index - 1);
}

void MorphPage::useFullRange()
{
    const auto bounds = std::minmax_element(context.mesh.points.begin(), context.mesh.points.end(),
        [](const auto& a, const auto& b) { return a.z() < b.z(); });
    start->setValue(bounds.first->z());
    end->setValue(bounds.second->z());
    clearRegions();
}

void MorphPage::applyReduction()
{
    const bio::TubeMorph settings{start->value(), end->value(), reduction->value() / 100,
                                  limit->value(), selectedRegion()};
    bio::MeshData next;
    const auto error = bio::narrowTube(context.mesh, settings, next);
    if (!error.empty())
    {
        QMessageBox::warning(context.tabs, tr("Change rejected"), translatedError(error));
        return;
    }
    commitPoints(std::move(next.points));
}

void MorphPage::commitPoints(bio::Positions points)
{
    const double z = (start->value() + end->value()) / 2;
    const auto nodes = selectedRegion();
    const double before = bio::sectionArea(context.mesh, context.mesh.points, z, nodes);
    const double after = bio::sectionArea(context.mesh, points, z, nodes);
    const QString change = before > 0 ? QString::number(100 * (after / before - 1), 'f', 2) + "%" : tr("N/A");
    section->setText(tr("Area at Z=%1 (units^2)\n%2 -> %3  (%4)")
        .arg(z).arg(before).arg(after).arg(change));
    if (!context.areaFormat.isEmpty())
        section->setText(context.areaFormat.arg(section->text()));

    committing = true;
    context.host.commitPoints(std::move(points));
    committing = false;
}

void MorphPage::toggleCage(bool enabled)
{
    if (enabled)
    {
        if (!cage.bind(context.mesh.points, start->value(), end->value(), selectedRegion()))
        {
            editCage->setChecked(false);
            context.status->showMessage(tr("Choose a Z interval containing movable nodes"), 5000);
            return;
        }
        context.tabs->setCurrentIndex(page);
        controls = cage.plane(1);
        cageView.show(cage);
        context.renderer->ResetCameraClippingRange();
        context.status->showMessage(tr("Drag a white control. Release to check quality and commit."));
    }
    else
    {
        if (previewing)
            context.host.cancelPreview();
        previewing = false;
        cageView.hide();
        cage = {};
        context.status->clearMessage();
    }
    start->setDisabled(enabled);
    end->setDisabled(enabled);
    region->setDisabled(enabled);
    detect->setDisabled(enabled);
    reduction->setDisabled(enabled);
    apply->setDisabled(enabled);
    context.renderer->GetRenderWindow()->Render();
}

void MorphPage::moveControls()
{
    auto proposed = controls;
    const int selected = target->currentIndex();
    for (int i = 0; i < 4; ++i)
        if (selected == 0 || selected == i + 1)
            for (int axis = 0; axis < 3; ++axis)
                if (axes[axis]->isChecked())
                    proposed[i][axis] += offsets[axis]->value();
    cageView.setControls(proposed);
    finishCage();
}

void MorphPage::previewCage()
{
    auto proposed = cageView.readControls();
    for (int axis = 0; axis < 3; ++axis)
        if (!axes[axis]->isChecked())
            for (int i = 0; i < 4; ++i)
                proposed[i][axis] = controls[i][axis];
    cageView.setControls(proposed);
    context.host.previewPoints(cage.deform(proposed), cage.activeNodes());
    previewing = true;
}

void MorphPage::finishCage()
{
    previewing = false;
    const auto proposed = cageView.readControls();
    const auto& points = cage.deform(proposed);
    if (points == context.mesh.points)
    {
        cageView.setControls(controls);
        return;
    }
    const auto error = bio::checkDeformation(context.mesh, points, limit->value());
    if (!error.empty())
    {
        cageView.setControls(controls);
        context.host.cancelPreview();
        context.status->showMessage(tr("Rejected: %1").arg(translatedError(error)));
        return;
    }
    controls = proposed;
    commitPoints(points);
}
