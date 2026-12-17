# BioVascular

**面向患者个体化血管模型的开源生物力学工作台**  
An open-source workbench for patient-specific vascular biomechanics.

BioVascular 从主动脉及其分支的四面体网格入手，研究一个具体问题：局部改变血管形状时，怎样让内部网格跟随变形，同时发现并阻止单元翻转？

**当前进度 · 首周 Day 1**。桌面程序启动后显示一个标准四面体，状态栏显示节点数和有符号体积（1/6）。核心库已有四项几何测试。文件导入、质量筛选和 FFD 尚在规划中。仅面向科研与教学，不用于临床诊断或治疗决策。

## 0.1 版本的演示目标

1. 读取一份含四面体的 VTU，显示原始网格，标出异常单元。
2. 选择一段血管，建立自由变形（FFD）控制笼，拖动控制点模拟局部收窄。
3. 对比变形前后的质量分布，定位最差单元。若出现翻转或退化，拒绝提交并保留原网格。
4. 撤销或重做一次有效编辑，导出 VTU，重新读入并核对坐标与拓扑。

## 规划文档

- [开发路线与验收案例](docs/ROADMAP.md)涵盖首月四个里程碑、质量约束实验与年度目标。
- [技术架构与首周任务](docs/DEVELOPMENT.md)说明模块边界、数据约定、开发顺序和首批测试。

## 构建与测试

需要 C++20 编译器和 CMake 3.24 或以上。桌面端还需要启用 GUISupportQt 的 VTK 9.2 或以上，以及与 VTK 构建时匹配的 Qt。CMake 优先使用已安装的 Eigen 和 GoogleTest，缺失时会下载 Eigen 3.4.0 和 GoogleTest 1.16.0 并校验 SHA-256。

Windows 示例使用 VS2026 和 CMake 4.2。将下方两个路径替换为 Qt 安装前缀和含 vtk-config.cmake 的目录。

```powershell
cmake -S . -B build/vs -G "Visual Studio 18 2026" -A x64 -DCMAKE_PREFIX_PATH=C:/Qt/msvc64 -DVTK_DIR=C:/VTK/build
cmake --build build/vs --config Release
ctest --test-dir build/vs -C Release --output-on-failure
```

打开生成的解决方案，选择 BioVascular 启动调试。直接运行可执行文件时，把 Qt 的 bin 目录和对应配置的 VTK DLL 目录加入当前终端的 PATH。测试 Debug 时，将构建和测试命令中的 Release 同时换成 Debug。

只构建核心库和测试时可跳过 Qt、VTK。

```powershell
cmake -S . -B build/core -DBIOVASCULAR_BUILD_DESKTOP=OFF
cmake --build build/core --config Release
ctest --test-dir build/core -C Release --output-on-failure
```

已在 Windows x64、VS2026、Qt 5.14.2、VTK 9.6 下验证 Debug 和 Release 构建及四项几何测试，并检查了 Release 视口。计划使用的 Qt 6 组合尚未验证。

## 数据与贡献

先使用可自行生成的合成网格。公开案例需注明来源、许可和复现步骤。请勿在仓库、截图或 Issue 中上传患者身份信息、未获授权的影像、专有代码或内部资料。

本项目采用 [MIT 许可证](LICENSE)。第三方依赖和外部数据各自遵循原许可证。
