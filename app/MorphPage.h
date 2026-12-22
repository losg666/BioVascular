#pragma once
#include "Workbench.h"
#include "CageView.h"
#include "MeshRegions.h"

class QAction;
class QCheckBox;
class QComboBox;
class QDoubleSpinBox;
class QLabel;
class QPushButton;

class MorphPage final : public QObject, public Workbench
{
    Q_OBJECT
public:
    explicit MorphPage(const WorkbenchContext& context);
    ~MorphPage() override;
    void meshReplaced(MeshOrigin origin) override;
    void meshEdited() override;
    bool activatePage(int page) override;

private:
    void findRegions();
    void clearRegions();
    std::span<const std::size_t> selectedRegion() const;
    void useFullRange();
    void applyReduction();
    void toggleCage(bool enabled);
    void previewCage();
    void finishCage();
    void moveControls();
    void commitPoints(bio::Positions points);

    WorkbenchContext context;
    int page;
    CageView cageView;
    bio::FfdCage cage;
    bio::ControlPlane controls;
    bool committing = false;
    bool previewing = false;
    QAction* editCage;
    QPushButton* apply;
    QLabel* section;
    QDoubleSpinBox* start;
    QDoubleSpinBox* end;
    QDoubleSpinBox* reduction;
    QDoubleSpinBox* limit;
    QComboBox* region;
    QPushButton* detect;
    std::vector<bio::MeshRegion> regions;
    QComboBox* target;
    std::array<QCheckBox*, 3> axes;
    std::array<QDoubleSpinBox*, 3> offsets;
};
