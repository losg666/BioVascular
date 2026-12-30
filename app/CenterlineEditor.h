#pragma once
#include "QtCompat.h"
#include "CenterlineVessel.h"
#include <QCoreApplication>
#include <QDialog>

class QCheckBox;
class QDoubleSpinBox;
class QLabel;
class QLineEdit;
class QPlainTextEdit;
class QSpinBox;

class CenterlineEditor final : public QDialog
{
    Q_DECLARE_TR_FUNCTIONS(CenterlineEditor)
public:
    explicit CenterlineEditor(QWidget* parent);
    void setDimensions(double radius, double thickness, double viscosity);
    bio::CenterlineVessel takeVessel();

private:
    bio::Positions readCenterline() const;
    std::vector<bio::VesselLesion> readLesions() const;
    void createVessel();
    void scan();

    QPlainTextEdit *centerline, *lesions;
    QSpinBox* lesionIndex;
    QLineEdit* scales;
    QCheckBox* steadyFlow;
    QDoubleSpinBox* pressureDrop;
    QLabel* error;
    double radius = 1, thickness = 0.2, viscosity = 0.0035;
    bio::CenterlineVessel vessel{};
};
