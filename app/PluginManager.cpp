#include "PluginManager.h"
#include <QCoreApplication>
#include <QDebug>
#include <QDir>
#include <QPluginLoader>

void PluginManager::load(const WorkbenchContext& context)
{
    const QDir directory(QCoreApplication::applicationDirPath() + "/workbenches");
    for (const auto& file : directory.entryInfoList(QDir::Files, QDir::Name))
    {
        if (!QLibrary::isLibrary(file.fileName()))
            continue;
        QPluginLoader loader(file.absoluteFilePath());
        if (loader.metaData().value("IID").toString() != WorkbenchPlugin_iid)
        {
            qWarning() << "Skipping incompatible workbench" << file.fileName() << loader.errorString();
            continue;
        }
        // Keep plugin code resident through destruction of all Qt child widgets.
        loader.setLoadHints(QLibrary::PreventUnloadHint);
        auto* plugin = qobject_cast<WorkbenchPlugin*>(loader.instance());
        if (!plugin)
        {
            qWarning() << "Cannot load workbench" << file.fileName() << loader.errorString();
            continue;
        }
        if (auto workbench = plugin->create(context))
            workbenches.push_back(std::move(workbench));
    }
}

void PluginManager::meshReplaced(bool tubeSample)
{
    for (const auto& workbench : workbenches)
        workbench->meshReplaced(tubeSample);
}

void PluginManager::meshEdited()
{
    for (const auto& workbench : workbenches)
        workbench->meshEdited();
}

bool PluginManager::activatePage(int page)
{
    bool customModel = false;
    for (const auto& workbench : workbenches)
        customModel |= workbench->activatePage(page);
    return customModel;
}
