#pragma once
#include "QtCompat.h"
#include <QObject>
#include <memory>

class QTabWidget;
class QVBoxLayout;
class vtkRenderer;
namespace bio { struct MeshData; }

class WorkbenchHost
{
public:
    virtual ~WorkbenchHost() = default;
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
};

// Qt shares a plugin instance across windows. Each window owns its own workbench.
class Workbench
{
public:
    virtual ~Workbench() = default;
    virtual void meshReplaced(bool tubeSample) = 0;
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

#define WorkbenchPlugin_iid "org.biovascular.WorkbenchPlugin/1.0"
Q_DECLARE_INTERFACE(WorkbenchPlugin, WorkbenchPlugin_iid)
