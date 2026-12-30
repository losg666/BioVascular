# Qt 工作台插件开发与部署

[技术架构](DEVELOPMENT.md) · [构建与测试](../README.md#构建与测试) · [空心管操作指南](PressureGuide.md)

## 插件装在哪里

桌面构建生成 `Morph`、`BioVascularMCP` 和独立的 [SimVascular 算例加载器](SimVascular.md)。启用 `BIOVASCULAR_BUILD_MFEM` 后还会生成 `Multiphysics`，提供算例导入界面和求解功能。工作台接口已升级到 `org.biovascular.WorkbenchPlugin/2.5`，旧工作台需重新编译。加载器使用独立的 `org.biovascular.CaseLoader/1.0` 接口。Windows 下默认的 VS2026 Debug 目录如下。

```text
build/solid/Debug/
├── BioVascular.exe
├── PulseWorker.exe    # 启用 MFEM 时部署在主程序旁，供脉动工程批量计算
├── loaders/
│   └── SimVascular.dll
└── workbenches/
    ├── BioVascularMCP.dll
    ├── Morph.dll
    └── Multiphysics.dll
```

主程序按可执行文件所在目录查找插件。部署时保留上述相对路径，确保 Qt、VTK 及动态链接的 MFEM 依赖可加载。仅部署可信的插件。切换到纯网格版本时使用独立构建目录，避免遗留的 DLL 仍被发现。

| 现象 | 检查方法 |
| --- | --- |
| 缺少变形页或编辑控制笼按钮 | 检查 `Morph.dll` 和接口版本 |
| 几何创建列表里没有空心管 | 核对启动的 EXE、对应配置下的 DLL 和依赖。查看调试输出里的 `Skipping incompatible workbench` 或 `Cannot load workbench` |
| 有计算页，但无法选中 | 创建实心直管、空心直管或空心分叉管。也可打开带 RegionId 与 FaceTags 的 VTU。无标记文件和实心分叉管不启用计算 |
| 结果页变灰 | 修改几何、撤销重做或变更求解参数会清除旧结果，重新求解后恢复 |
| 更新插件后界面不变 | 确认替换的是当前配置下的 DLL，并重新启动应用 |

## 一个插件工厂，多个窗口实例

1. [MainWindow](../app/MainWindow.cpp) 建立网格页、工具布局和渲染器，调用 `PluginManager::load`。
2. [PluginManager](../app/PluginManager.cpp) 按文件名扫描 `workbenches`，过滤动态库，核对元数据 IID，再通过 `QPluginLoader::instance` 和 `qobject_cast` 获取工厂。不兼容或加载失败的库会被跳过。
3. Qt 共享工厂实例。每个窗口调用一次 `WorkbenchPlugin::create(context)`。当前的 [MultiphysicsPlugin](../app/MultiphysicsPlugin.cpp) 返回独立的 `SolidPages`，由该窗口的管理器以 `unique_ptr` 持有。两个窗口可以使用不同的几何、参数和结果。
4. 窗口关闭时，工作台先从渲染器移除结果对象和色标。Qt 父子关系负责页面控件的释放。插件使用 `PreventUnloadHint`，运行时不提供热卸载。启用 MFEM OpenMP 后，工厂在应用对象销毁时释放共享的 `mfem::Device`。

## 接入新工作台

接口定义见 [Workbench.h](../app/Workbench.h)。可参照 [CMakeLists.txt](../CMakeLists.txt) 中的 `Multiphysics` 目标新建启用 `AUTOMOC` 的 `MODULE`，使用与宿主兼容的 C++ ABI、运行库、Qt 和 VTK。工厂继承 `QObject` 和 `WorkbenchPlugin`，声明 `Q_OBJECT`、`Q_PLUGIN_METADATA(IID WorkbenchPlugin_iid)` 和 `Q_INTERFACES(WorkbenchPlugin)`。接口发生二进制不兼容的变化时同步更新 IID。

| 接口 | 插件需要做什么 |
| --- | --- |
| `WorkbenchContext` | 通过 `tabs` 追加页面，通过 `meshTools` 添加网格工具。空心管插件向 `modelType` 添加两种模型并连接共用的 `createModel` 按钮。保存 `addTab` 的返回值，避免依赖其他插件的加载顺序。借用 `renderer`，只读访问 `mesh` |
| `previewPoints` / `cancelPreview` | 用完整坐标数组和活动节点索引更新显示副本，取消时从已提交网格恢复 |
| `commitPoints` | 插件先校验单元质量，再提交同拓扑的新坐标。宿主保存撤销步骤并刷新质量统计 |
| `WorkbenchHost::replaceGeometry` | 将新网格、标题和截面积显示格式交给宿主。用户取消替换时返回 false，插件应保留原有状态 |
| `meshReplaced(MeshOrigin origin)` | 重置与旧文档相关的状态。来源区分实心直管、分叉算例和其他网格。内置空心管模板替换成功后由插件配置。中心线血管携带区域和面标记，经此回调启用相应的求解模式 |
| `meshEdited()` | 响应撤销栈索引变化，让旧计算结果失效。不要把普通视口重绘当成编辑 |
| `activatePage(int page)` | 所有工作台都会收到切页通知。离开自己的结果页时隐藏对象并停止播放。任一工作台返回 true 时，主窗口会隐藏默认网格模型 |

目前可直接扩展的是右侧标签页、网格工具和共享场景。宿主没有通用的 Ribbon、菜单、模型树或命令注册接口。新增求解模式若沿用现有几何、材料输入和结果对比，可在现有工作台中接入独立求解函数。

## 回归检查

在有 OpenGL 的桌面上启用 `BIOVASCULAR_TEST_DESKTOP`。按 [README](../README.md#构建与测试) 构建后执行以下命令。

```powershell
ctest --test-dir build/solid -C Debug -R "^Desktop$" --output-on-failure
```

[桌面测试](../tests/TestDesktop.cpp) 中的 `WorkbenchPerWindow` 检查多窗口隔离及未启用 MFEM 的桌面构建。启用 MFEM 后还覆盖计算页、结果页、双向耦合和磁场扫描。`CenterlineScanAndPrestressedWall` 覆盖中心线血管创建、扫描表格、CSV 导出和预应力求解。新增页面时应检查现有测试对页数和顺序的断言。
