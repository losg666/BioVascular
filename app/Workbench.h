#pragma once
#include "QtCompat.h"
#include "MeshData.h"
#include <span>
#include <QObject>
#include <QJsonObject>
#include <memory>

class QTabWidget;
class QVBoxLayout;
class vtkRenderer;
class QStatusBar;
class QToolBar;
class QComboBox;
class QPushButton;

enum class MeshOrigin { Other, Tube, Branch };

class SimulationControl
{
public:
    virtual ~SimulationControl() = default;
    virtual void loadCase(const QString& path) = 0;
    virtual bool createVessel(bool branch, const QJsonObject& parameters) = 0;
    virtual QJsonObject simulation(const QString& operation, const QJsonObject& parameters) = 0;
};

class WorkbenchHost
{
public:
    virtual ~WorkbenchHost() = default;
    virtual bool hasUnsavedChanges() const = 0;
    virtual void loadSample() = 0;
    virtual void loadBranch() = 0;
    virtual void previewPoints(const bio::Positions& points, std::span<const std::size_t> nodes) = 0;
    virtual void cancelPreview() = 0;
    virtual void commitPoints(bio::Positions points) = 0;
    virtual bool replaceGeometry(bio::MeshData mesh, const QString& title,
                                 const QString& areaFormat) = 0;
};

struct WorkbenchContext
{
    WorkbenchHost& host;
    QTabWidget* tabs;
    QVBoxLayout* meshTools;
    vtkRenderer* renderer;
    const bio::MeshData& mesh;
    QStatusBar* status;
    QToolBar* toolbar;
    const QString& areaFormat;
    QComboBox* modelType;
    QPushButton* createModel;
    SimulationControl*& simulation;
};

// Qt shares a plugin instance across windows. Each window owns its own workbench.
class Workbench
{
public:
    virtual ~Workbench() = default;
    virtual void meshReplaced(MeshOrigin origin) = 0;
    virtual void meshEdited() = 0;
    // Return true when the active page supplies its own model in the shared scene.
    virtual bool activatePage(int page) = 0;
};

class WorkbenchPlugin
{
public:
    virtual ~WorkbenchPlugin() = default;
    virtual std::unique_ptr<Workbench> create(const WorkbenchContext& context) = 0;
};

#define WorkbenchPlugin_iid "org.biovascular.WorkbenchPlugin/2.5"
Q_DECLARE_INTERFACE(WorkbenchPlugin, WorkbenchPlugin_iid)
