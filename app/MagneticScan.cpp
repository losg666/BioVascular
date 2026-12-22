#include "MagneticScan.h"
#include <QComboBox>
#include <QFileDialog>
#include <QHeaderView>
#include <QLabel>
#include <QMessageBox>
#include <QPainter>
#include <QPushButton>
#include <QSaveFile>
#include <QTableWidget>
#include <QVBoxLayout>
#include <cmath>
#include <algorithm>

class ScanPlot final : public QWidget
{
public:
    QVector<QPointF> samples;
    void paintEvent(QPaintEvent*) override
    {
        QPainter pen(this);
        pen.setRenderHint(QPainter::Antialiasing);
        pen.fillRect(rect(), QColor("#101e30"));
        if (samples.isEmpty())
        {
            pen.setPen(Qt::white);
            pen.drawText(rect(), Qt::AlignCenter, "N/A");
            return;
        }
        const QRectF area(182, 22, width()-232, height()-72);
        double low = samples.first().y(), high = low;
        for (const auto& p : samples)
        {
            low = std::min(low, p.y());
            high = std::max(high, p.y());
        }
        if (low == high)
        {
            const double pad = low == 0 ? 1 : std::abs(low)*0.05;
            low -= pad;
            high += pad;
        }
        for (int i = 0; i <= 4; ++i)
        {
            const double y = area.bottom()-area.height()*i/4;
            pen.setPen(QColor("#33465e"));
            pen.drawLine(QPointF(area.left(),y), QPointF(area.right(),y));
            pen.setPen(Qt::white);
            pen.drawText(QRectF(0,y-16,168,32), Qt::AlignRight | Qt::AlignVCenter,
                         QString::number(low+(high-low)*i/4, 'g', 7));
        }
        QPolygonF curve;
        for (const auto& p : samples)
        {
            const double x = area.left()+area.width()*p.x()/samples.last().x();
            curve << QPointF(x, area.bottom()-area.height()*(p.y()-low)/(high-low));
            pen.drawText(QRectF(x-45,area.bottom()+5,90,36), Qt::AlignCenter, QString::number(p.x())+" T");
        }
        pen.setPen(QPen(QColor("#47dec8"), 3));
        pen.drawPolyline(curve);
        pen.setBrush(Qt::white);
        for (const auto& point : curve)
            pen.drawEllipse(point, 5, 5);
    }
};

MagneticScan::MagneticScan(const std::vector<Row>& rows, QWidget* parent)
    : QDialog(parent), values(rows)
{
    setWindowTitle(tr("Magnetic scan - current geometry"));
    setFont(parent->font());
    resize(1240, 740);
    auto* layout = new QVBoxLayout(this);
    table = new QTableWidget(int(rows.size()), 9);
    table->setObjectName("scanTable");
    auto tableFont = font();
    tableFont.setPixelSize(16);
    table->setFont(tableFont);
    table->verticalHeader()->setMinimumSectionSize(30);
    table->verticalHeader()->setDefaultSectionSize(35);
    table->setMinimumHeight(206);
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    const QStringList columns = {"B (T)", tr("Flow (mL/min)"), tr("Flow change (%)"), tr("Peak u (mm)"),
        tr("Peak stress (kPa)"), tr("Span (uV)"), tr("Power (W)"), tr("Wall residual"), tr("Force residual")};
    table->setHorizontalHeaderLabels(columns);
    for (int r = 0; r < table->rowCount(); ++r)
        for (int c = 0; c < table->columnCount(); ++c)
        {
            const double x = values[r][c];
            table->setItem(r,c,new QTableWidgetItem(std::isfinite(x) ? QString::number(x,'g',8) : "-"));
        }
    table->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    table->horizontalHeader()->setStretchLastSection(true);
    table->verticalHeader()->hide();
    layout->addWidget(table);
    metric = new QComboBox;
    metric->addItems(columns.mid(1));
    if (std::isfinite(rows.front()[2]))
        metric->setCurrentIndex(1);
    layout->addWidget(metric);
    plot = new ScanPlot;
    plot->setMinimumSize(540, 260);
    layout->addWidget(plot, 2);
    layout->addWidget(new QLabel(tr("Relative to 0 T. A dash indicates zero baseline flow. Small differences may be numerical.")));
    auto* save = new QPushButton(tr("Export CSV"));
    layout->addWidget(save);
    connect(save, &QPushButton::clicked, this, &MagneticScan::exportCsv);
    connect(metric, qOverload<int>(&QComboBox::currentIndexChanged), this, &MagneticScan::updatePlot);
    updatePlot();
}

void MagneticScan::updatePlot()
{
    plot->samples.clear();
    for (const auto& row : values)
    {
        const double y = row[metric->currentIndex()+1];
        if (std::isfinite(y))
            plot->samples.append(QPointF(row[0],y));
    }
    plot->update();
}

bool MagneticScan::saveCsv(const QString& path) const
{
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly))
        return false;
    QByteArray csv = "B_T,flow_mL_min,change_percent,peak_displacement_mm,peak_stress_kPa,span_uV,power_W,wall_residual,force_residual\n";
    for (const auto& row : values)
    {
        for (std::size_t i = 0; i < row.size(); ++i)
        {
            if (i)
                csv += ',';
            if (std::isfinite(row[i]))
                csv += QByteArray::number(row[i], 'g', 16);
        }
        csv += '\n';
    }
    return file.write(csv) == csv.size() && file.commit();
}

void MagneticScan::exportCsv()
{
    const auto path = QFileDialog::getSaveFileName(this, tr("Export CSV"), "magnetic-scan.csv", "CSV (*.csv)");
    if (!path.isEmpty() && !saveCsv(path))
        QMessageBox::warning(this, tr("Export CSV"), tr("Cannot save CSV."));
}
