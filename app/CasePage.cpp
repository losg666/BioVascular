#include "SolidPages.h"
#include "CaseLoader.h"
#include <QComboBox>
#include <QCoreApplication>
#include <QDoubleSpinBox>
#include <QFileDialog>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPainter>
#include <QPluginLoader>
#include <QSpinBox>
#include <QTableWidget>
#include <QTabWidget>
#include <QStyledItemDelegate>
#include <vtkActor.h>
#include <vtkCellArray.h>
#include <vtkCellPicker.h>
#include <vtkCommand.h>
#include <vtkPoints.h>
#include <vtkPolyData.h>
#include <vtkPolyDataMapper.h>
#include <vtkProperty.h>
#include <vtkRenderer.h>
#include <vtkRenderWindow.h>
#include <vtkRenderWindowInteractor.h>

// Keep full precision in the editor and solver, round only the table display.
class PortDisplay final : public QStyledItemDelegate
{
public:
    using QStyledItemDelegate::QStyledItemDelegate;
    QString displayText(const QVariant& value, const QLocale&) const override
    {
        bool ok;
        const double number = value.toDouble(&ok);
        return ok ? QString::number(number,'g',4) : value.toString();
    }
};

void SolidPages::openCase()
{
    const auto path = QFileDialog::getOpenFileName(tabs,tr("Import SimVascular"),{},"SimVascular (case.json)");
    if (path.isEmpty())
        return;
    loadCase(path);
}

void SolidPages::loadCase(const QString& path)
{
    QPluginLoader plugin(QCoreApplication::applicationDirPath()+"/loaders/SimVascular");
    auto* loader = qobject_cast<bio::CaseLoader*>(plugin.instance());
    bio::VascularCase data;
    try
    {
        if (!loader)
            throw std::runtime_error(plugin.errorString().toStdString());
        data = loader->load(path);
        if (data.dt < maxStep->minimum() || data.dt > maxStep->maximum() ||
            data.density < density->minimum() || data.density > density->maximum() ||
            data.viscosity < viscosity->minimum() || data.viscosity > viscosity->maximum())
            throw std::runtime_error("Case parameters exceed the supported solver input range");
    }
    catch (const std::exception& error)
    {
        QMessageBox::warning(tabs,tr("Import SimVascular"),QString::fromUtf8(error.what()));
        return;
    }
    for (auto& point : data.mesh.points)
        point *= 1000;
    if (!host.replaceGeometry(std::move(data.mesh),path,QStringLiteral("%1 mm\u00b2")))
        return;

    // Use the existing editable port table. Its units are mmHg and mL.
    density->setValue(data.density);
    viscosity->setValue(data.viscosity);
    maxStep->setDecimals(8);
    maxStep->setValue(data.dt);
    cycles->setValue(1);
    caseWave = std::move(data.waveform);
    casePortIds.resize(portTable->rowCount()+1);
    heartRate->setValue(60/caseWave.back().first);
    saveEvery->setValue(int(std::ceil(caseWave.back().first/data.dt/6)));
    inletType->addItem(tr("Case flow (case.json)"));
    inletType->setCurrentIndex(3);
    wavePath->clear();
    QSignalBlocker block(portTable);
    QFont compact = portTable->font();
    compact.setPixelSize(15);
    portTable->setFont(compact);
    portTable->horizontalHeader()->setFont(compact);
    portTable->verticalHeader()->setFont(compact);
    boundaryList->setFont(compact);
    portTable->setItemDelegate(new PortDisplay(portTable));
    boundaryPoints = vtkSmartPointer<vtkPoints>::New();
    boundaryPoints->SetNumberOfPoints(source.points.size());
    for (size_t i = 0; i < source.points.size(); ++i)
        boundaryPoints->SetPoint(i,source.points[i].data());
    for (auto it = data.boundaries.cbegin(); it != data.boundaries.cend(); ++it)
    {
        const auto& face = it.value();
        auto* item = new QListWidgetItem(QString::number(it.key())+"   "+face.name,boundaryList);
        item->setToolTip(face.name);
        item->setData(Qt::UserRole,face.tag);
        if (face.tag == 1)
            casePortIds[0] = it.key();
        if (face.tag >= 10)
        {
            int row = face.tag-10;
            casePortIds[row+1] = it.key();
            const double factor = pascalsPerMmHg*1e6;
            arteryTable->verticalHeaderItem(row)->setText(QString::number(it.key()));
            portTable->verticalHeaderItem(row)->setText(QString::number(it.key()));
            portTable->verticalHeaderItem(row)->setToolTip(face.name);
            portTable->item(row,0)->setText(QString::number(face.pd/pascalsPerMmHg,'g',16));
            portTable->item(row,1)->setCheckState(Qt::Checked);
            portTable->item(row,2)->setText(QString::number(face.rp/factor,'g',16));
            portTable->item(row,3)->setText(QString::number(face.rd/factor,'g',16));
            portTable->item(row,4)->setText(QString::number(face.compliance*factor,'g',16));
        }
        vtkNew<vtkCellArray> triangles;
        for (const auto& f : face.triangles)
        {
            const vtkIdType nodes[] = {vtkIdType(f[0]),vtkIdType(f[1]),vtkIdType(f[2])};
            triangles->InsertNextCell(3,nodes);
        }
        vtkNew<vtkPolyData> surface;
        surface->SetPoints(boundaryPoints);
        surface->SetPolys(triangles);
        vtkNew<vtkPolyDataMapper> surfaceMapper;
        surfaceMapper->SetInputData(surface);
        auto part = vtkSmartPointer<vtkActor>::New();
        part->SetMapper(surfaceMapper);
        part->GetProperty()->SetAmbient(0.4);
        part->GetProperty()->SetDiffuse(0.6);
        renderer->AddActor(part);
        boundaries.push_back(part);
    }
    if (!pickObserver)
        pickObserver = renderer->GetRenderWindow()->GetInteractor()->AddObserver(
            vtkCommand::LeftButtonPressEvent,this,&SolidPages::pickBoundary,1.0);
    boundaryList->show();
    selectBoundary(-1);
    tabs->setCurrentIndex(calculationPage);
}

void SolidPages::meshEdited()
{
    invalidate();
    if (boundaryPoints)
    {
        for (size_t i = 0; i < source.points.size(); ++i)
            boundaryPoints->SetPoint(i,source.points[i].data());
        boundaryPoints->Modified();
    }
}

void SolidPages::pickBoundary()
{
    if (tabs->currentIndex() != calculationPage || boundaries.empty())
        return;
    vtkNew<vtkCellPicker> picker;
    picker->PickFromListOn();
    for (auto& part : boundaries)
        picker->AddPickList(part);
    auto* pos = renderer->GetRenderWindow()->GetInteractor()->GetEventPosition();
    picker->Pick(pos[0],pos[1],0,renderer);
    auto found = std::find(boundaries.begin(),boundaries.end(),picker->GetActor());
    boundaryList->setCurrentRow(found == boundaries.end() ? -1 : int(found-boundaries.begin()));
}

void SolidPages::selectBoundary(int row)
{
    waveformPreview->hide();
    portTable->clearSelection();
    for (int i = 0; i < int(boundaries.size()); ++i)
    {
        auto* item = boundaryList->item(i);
        int tag = item->data(Qt::UserRole).toInt();
        QColor color = tag == 1 ? QColor("#e73a43") : tag == 3 ? QColor("#9aaeba") :
            QColor::fromHsv((197+137*(tag-10))%360,205,210);
        QPixmap swatch(14,14);
        swatch.fill(color);
        item->setIcon(QIcon(swatch));
        if (i == row)
        {
            color = QColor("#ffcf00");
            if (tag >= 10)
            {
                portTable->selectRow(tag-10);
                portTable->scrollToItem(portTable->item(tag-10,0));
            }
            if (tag == 1)
            {
                double low = 0, high = 0;
                for (auto [time,q] : caseWave)
                {
                    low = std::min(low,q);
                    high = std::max(high,q);
                }
                QPixmap image(300,110);
                image.fill(Qt::white);
                QPainter painter(&image);
                QFont font = painter.font();
                font.setPixelSize(14);
                painter.setFont(font);
                painter.drawText(4,16,QStringLiteral("case.json   %1 s   %2 to %3 mL/s")
                    .arg(caseWave.back().first).arg(low*1e6,0,'g',4).arg(high*1e6,0,'g',4));
                QPolygonF line;
                for (auto [time,q] : caseWave)
                    line << QPointF(4+290*time/caseWave.back().first,104-76*(q-low)/std::max(high-low,1e-20));
                painter.setPen(QPen(QColor("#e73a43"),2));
                painter.drawPolyline(line);
                painter.end();
                waveformPreview->setPixmap(image);
                waveformPreview->show();
            }
        }
        auto* property = boundaries[i]->GetProperty();
        property->SetLighting(tag == 3 && i != row);
        property->SetColor(color.redF(),color.greenF(),color.blueF());
        property->SetOpacity(tag == 3 && i != row ? 0.38 : 1);
    }
    if (!boundaries.empty())
        renderer->GetRenderWindow()->Render();
}
