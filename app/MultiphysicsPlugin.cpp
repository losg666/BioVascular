#include "Workbench.h"
#include "SolidPages.h"
#include <mfem.hpp>
#include <QCoreApplication>

class MultiphysicsPlugin final : public QObject, public WorkbenchPlugin
{
    Q_OBJECT
    Q_PLUGIN_METADATA(IID WorkbenchPlugin_iid)
    Q_INTERFACES(WorkbenchPlugin)

public:
#ifdef MFEM_USE_OPENMP
    MultiphysicsPlugin()
    {
        // Qt may destroy the plugin factory after MFEM's global memory manager.
        connect(QCoreApplication::instance(), &QObject::destroyed, this, &MultiphysicsPlugin::releaseDevice);
    }
#endif

    std::unique_ptr<Workbench> create(const WorkbenchContext& context) override
    {
        return std::make_unique<SolidPages>(context);
    }

#ifdef MFEM_USE_OPENMP
private:
    void releaseDevice() { device.reset(); }
    std::unique_ptr<mfem::Device> device = std::make_unique<mfem::Device>("omp");
#endif
};

#include "MultiphysicsPlugin.moc"
