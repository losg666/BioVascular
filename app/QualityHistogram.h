#pragma once
#include "QtCompat.h"
#include <QCoreApplication>
#include <QWidget>
#include <array>

class QualityHistogram : public QWidget
{
    Q_DECLARE_TR_FUNCTIONS(QualityHistogram)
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
