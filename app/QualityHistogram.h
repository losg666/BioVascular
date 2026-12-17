#pragma once
#include "QtCompat.h"
#include <QWidget>
#include <array>

class QualityHistogram : public QWidget
{
public:
    using Bins = std::array<std::size_t, 5>;
    explicit QualityHistogram(QWidget* parent = nullptr);
    void setBins(const Bins& bins, const Bins& baseline);

protected:
    void paintEvent(QPaintEvent*) override;

private:
    Bins current{};
    Bins original{};
};
