#pragma once
#include "QtCompat.h"
#include <QDialog>
#include <QCoreApplication>
#include <array>
#include <vector>

class QTableWidget;
class QComboBox;
class ScanPlot;

class MagneticScan final : public QDialog
{
    Q_DECLARE_TR_FUNCTIONS(MagneticScan)
public:
    using Row = std::array<double, 9>;
    MagneticScan(const std::vector<Row>& rows, QWidget* parent);
    bool saveCsv(const QString& path) const;

private:
    void exportCsv();
    void updatePlot();
    std::vector<Row> values;
    QTableWidget* table;
    QComboBox* metric;
    ScanPlot* plot;
};
