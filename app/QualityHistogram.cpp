#include "QualityHistogram.h"
#include <QPainter>
#include <algorithm>

QualityHistogram::QualityHistogram(QWidget* parent) : QWidget(parent)
{
    setFixedHeight(6 * (fontMetrics().height() + 2));
}

void QualityHistogram::setBins(const Bins& bins, const Bins& baseline)
{
    current = bins;
    original = baseline;
    update();
}

void QualityHistogram::paintEvent(QPaintEvent*)
{
    QPainter painter(this);
    const int line = height() / 6;
    const int left = fontMetrics().horizontalAdvance("0.0 - 0.2  ");
    const int right = width() - fontMetrics().horizontalAdvance(" 99999999");
    const auto peak = std::max({std::size_t(1), *std::max_element(current.begin(), current.end()),
                                *std::max_element(original.begin(), original.end())});
    painter.setPen(palette().windowText().color());
    painter.drawText(0, 0, width(), line, Qt::AlignVCenter, tr("Positive scaled J    |    Tick = original"));
    for (int i = 0; i < 5; ++i)
    {
        const int y = (i + 1) * line;
        const int middle = y + line / 2;
        const auto interval = QString("%1 - %2").arg(i * 0.2, 0, 'f', 1).arg((i + 1) * 0.2, 0, 'f', 1);
        painter.drawText(0, y, left, line, Qt::AlignVCenter, interval);
        painter.drawText(right, y, width() - right, line, Qt::AlignRight | Qt::AlignVCenter,
                         QString::number(current[i]));
        const double scale = double(right - left) / peak;
        painter.fillRect(left, middle - 4, right - left, 8, palette().midlight());
        painter.fillRect(left, middle - 4, int(current[i] * scale), 8,
                         QColor(228 - i * 44, 157 + i * 9, 64 + i * 27));
        const int x = left + int(original[i] * scale);
        painter.drawLine(x, middle - 7, x, middle + 7);
    }
}
