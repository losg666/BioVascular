#pragma once
#include "Workbench.h"
#include <vector>

class PluginManager : public QObject
{
public:
    void load(const WorkbenchContext& context);
    void meshReplaced(MeshOrigin origin);
    void meshEdited();
    bool activatePage(int page);

private:
    std::vector<std::unique_ptr<Workbench>> workbenches;
};
