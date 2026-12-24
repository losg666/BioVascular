#pragma once
#include "Workbench.h"
#include <QJsonArray>

class McpTools
{
public:
    explicit McpTools(const WorkbenchContext& context);
    QJsonArray list;
    MeshOrigin origin = MeshOrigin::Other;
    QJsonObject call(const QString& name, const QJsonObject& arguments);

private:
    WorkbenchContext context;
    QJsonObject modelInfo() const;
};
