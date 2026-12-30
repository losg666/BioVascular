#include "SolidPages.h"
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QFileDialog>
#include <QFormLayout>
#include <QGroupBox>
#include <QLineEdit>
#include <QLabel>
#include <QHeaderView>
#include <QMessageBox>
#include <QPushButton>
#include <QSaveFile>
#include <QSpinBox>
#include <QTabWidget>
#include <QTableWidget>
#include <QTextStream>
#include <cmath>
#include <set>

void SolidPages::createBoundaries(QFormLayout* form)
{
    arteryTable = new QTableWidget(0, 5);
    arteryTable->setObjectName("arteries");
    arteryTable->setHorizontalHeaderLabels({"1D", "L (mm)", "r (mm)", "c (m/s)", "N"});
    arteryTable->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    arteryTable->setMinimumHeight(110);
    form->addRow(new QLabel(tr("1D outlets (enable RCR first)")));
    form->addRow(arteryTable);
    connect(arteryTable, &QTableWidget::cellChanged, this, &SolidPages::invalidate);
    inletType = new QComboBox;
    inletType->setObjectName("inletType");
    inletType->addItems({tr("Sine pressure"), tr("CSV pressure (mmHg)"), tr("CSV flow (mL/min)")});
    form->insertRow(0, tr("Inlet"), inletType);
    wavePath = new QLineEdit;
    wavePath->setObjectName("wavePath");
    browseWave = new QPushButton(tr("Open CSV"));
    form->insertRow(1, browseWave, wavePath);
    connect(inletType, qOverload<int>(&QComboBox::currentIndexChanged), this, &SolidPages::updateMode);
    connect(browseWave, &QPushButton::clicked, this, &SolidPages::chooseWaveform);
    connect(wavePath, &QLineEdit::textChanged, this, &SolidPages::invalidate);
    for (int j = 0; j < 2; ++j)
    {
        rcr[j] = new QGroupBox(j ? tr("RCR outlet 2 (right)") : tr("RCR outlet 1 (single / left)"));
        rcr[j]->setObjectName(QString("rcr%1").arg(j));
        rcr[j]->setCheckable(true);
        rcr[j]->setChecked(false);
        auto* layout = new QFormLayout(rcr[j]);
        layout->setRowWrapPolicy(QFormLayout::WrapLongRows);
        proximal[j] = new QDoubleSpinBox;
        distal[j] = new QDoubleSpinBox;
        compliance[j] = new QDoubleSpinBox;
        for (auto* input : {proximal[j], distal[j], compliance[j]})
        {
            input->setDecimals(6);
            input->setRange(0.000001, 1e6);
            input->setSingleStep(0.01);
        }
        proximal[j]->setMinimum(0);
        proximal[j]->setValue(0.05);
        distal[j]->setValue(0.25);
        compliance[j]->setValue(0.4);
        for (auto* input : {proximal[j], distal[j], compliance[j]})
            connect(input, qOverload<double>(&QDoubleSpinBox::valueChanged), this, &SolidPages::invalidate);
        layout->addRow("R1 (mmHg s/mL)", proximal[j]);
        layout->addRow("R2 (mmHg s/mL)", distal[j]);
        layout->addRow("C (mL/mmHg)", compliance[j]);
        form->addRow(rcr[j]);
        connect(rcr[j], &QGroupBox::toggled, this, &SolidPages::updateMode);
    }
}

void SolidPages::chooseWaveform()
{
    const auto path = QFileDialog::getOpenFileName(tabs, tr("Open CSV"), {}, "CSV (*.csv)");
    if (!path.isEmpty())
        wavePath->setText(path);
}

bio::PulseSettings SolidPages::pulseSettings() const
{
    bio::PulseSettings pulse{heartRate->value(), amplitude->value()*pascalsPerMmHg,
                             maxStep->value(), cycles->value(), saveEvery->value()};
    const double factor = pascalsPerMmHg*1e6;
    if (!source.vessel.empty())
    {
        pulse.rcr.resize(portTable->rowCount());
        for (int i = 0; i < portTable->rowCount(); ++i)
        {
            if (portTable->item(i, 1)->checkState() != Qt::Checked)
                continue;
            double parameters[3];
            for (int j = 0; j < 3; ++j)
            {
                bool ok = false;
                parameters[j] = portTable->item(i, j+2)->text().toDouble(&ok);
                if (!ok)
                    throw std::invalid_argument("Invalid Windkessel parameters");
            }
            pulse.rcr[i] = bio::Windkessel{parameters[0]*factor, parameters[1]*factor, parameters[2]/factor};
        }
    }
    else
    {
        for (int j = 0; j < (source.branchPorts.empty() ? 1 : 2); ++j)
            if (rcr[j]->isChecked())
                pulse.rcr[j] = bio::Windkessel{proximal[j]->value()*factor, distal[j]->value()*factor,
                                               compliance[j]->value()/factor};
    }
    pulse.arteries.resize(arteryTable->rowCount());
    for (int i = 0; i < arteryTable->rowCount(); ++i)
    {
        if (arteryTable->item(i,0)->checkState() != Qt::Checked)
            continue;
        if (i >= int(pulse.rcr.size()) || !pulse.rcr[i])
            throw std::invalid_argument("1D artery requires a matching RCR outlet");
        pulse.arteries[i] = bio::Artery{arteryTable->item(i,1)->text().toDouble()*1e-3,
            arteryTable->item(i,2)->text().toDouble()*1e-3, arteryTable->item(i,3)->text().toDouble(),
            arteryTable->item(i,4)->text().toInt()};
    }
    if (!inletType->currentIndex())
        return pulse;
    if (inletType->currentIndex() == 3)
    {
        pulse.prescribeFlow = true;
        pulse.waveform = caseWave;
        return pulse;
    }
    pulse.prescribeFlow = inletType->currentIndex() == 2;
    QFile input(wavePath->text());
    if (!input.open(QIODevice::ReadOnly | QIODevice::Text))
        throw std::invalid_argument("Cannot open waveform CSV");
    QTextStream stream(&input);
    const auto header = pulse.prescribeFlow ? "time_s,flow_ml_min" : "time_s,pressure_mmHg";
    if (stream.readLine().trimmed() != header)
        throw std::invalid_argument("Wrong waveform CSV header");
    while (!stream.atEnd())
    {
        const auto line = stream.readLine().trimmed();
        if (line.isEmpty())
            continue;
        const auto fields = line.split(',');
        bool timeOk = false, valueOk = false;
        const double time = fields.value(0).toDouble(&timeOk);
        const double value = fields.value(1).toDouble(&valueOk);
        if (fields.size() != 2 || !timeOk || !valueOk)
            throw std::invalid_argument("Invalid waveform samples");
        pulse.waveform.emplace_back(time, pulse.prescribeFlow ? value/60e6 : value*pascalsPerMmHg);
    }
    if (pulse.waveform.empty() || input.error() != QFileDevice::NoError)
        throw std::invalid_argument("Invalid waveform samples");
    return pulse;
}

void SolidPages::exportPulse()
{
    const auto path = QFileDialog::getSaveFileName(tabs, tr("Export sections and wall indices (CSV)"),
                                                   "pulse.csv", "CSV (*.csv)");
    if (path.isEmpty() || frames.empty())
        return;
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text))
    {
        QMessageBox::warning(tabs, tr("Export failed"), file.errorString());
        return;
    }
    QTextStream out(&file);
    out.setRealNumberPrecision(15);
    out << "kind,time_s,port_or_node,area_mm2,flow_ml_min,mean_mmHg,boundary_mmHg,"
           "x_mm,y_mm,z_mm,TAWSS_Pa,OSI,RRT_per_Pa,cycle_flow_error,cycle_pressure_error\n";
    for (const auto& frame : frames)
    {
        for (std::size_t j = 0; j < frame.sections.size(); ++j)
        {
            const auto& section = frame.sections[j];
            if (section.area == 0)
                continue;
            out << "section," << frame.time << ',' << section.tag << ',' << section.area << ',' << section.flow
                << ',' << section.pressure << ',' << frame.boundaryPressure[j] << ",,,,,,,,\n";
        }
        for (std::size_t j = 0; j < frame.arteries.size(); ++j)
        {
            const auto& line = frame.arteries[j];
            for (std::size_t k = 0; k < line.pressure.size(); ++k)
                out << "artery_" << k+1 << ',' << frame.time << ',' << frame.sections[j+1].tag
                    << ",," << line.flow[k+1]*60e6 << ",," << (line.reference + line.pressure[k])/pascalsPerMmHg << ",,,,,,,,\n";
        }
    }
    const auto& last = frames.back();
    std::set<int> nodes;
    for (const auto& face : last.wettedFaces)
        nodes.insert(face.begin(), face.end());
    for (int node : nodes)
    {
        const auto& x = last.lumen.points[node];
        out << "wall,," << node << ",,,,," << x.x() << ',' << x.y() << ',' << x.z() << ','
            << last.cycle.tawss[node] << ',' << last.cycle.osi[node] << ',' << last.cycle.rrt[node] << ',';
        if (last.cycle.relativeFlowError)
            out << *last.cycle.relativeFlowError << ',' << *last.cycle.relativePressureError;
        else
            out << ',';
        out << '\n';
    }
    out.flush();
    if (out.status() != QTextStream::Ok || !file.commit())
        QMessageBox::warning(tabs, tr("Export failed"), file.errorString());
}
