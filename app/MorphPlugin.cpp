#include "Workbench.h"
#include "MorphPage.h"

class MorphPlugin final : public QObject, public WorkbenchPlugin
{
    Q_OBJECT
    Q_PLUGIN_METADATA(IID WorkbenchPlugin_iid)
    Q_INTERFACES(WorkbenchPlugin)

public:
    std::unique_ptr<Workbench> create(const WorkbenchContext& context) override
    {
        return std::make_unique<MorphPage>(context);
    }
};

#include "MorphPlugin.moc"
