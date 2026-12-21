# BioVascular

[功能使用导览 · 空心管建模、FFD 收窄与内压应力对比](docs/PressureGuide.md)

**面向患者个体化血管模型的开源生物力学工作台**  
An open-source workbench for patient-specific vascular biomechanics.

BioVascular 从主动脉及其分支的四面体网格入手，研究一个具体问题：局部改变血管形状时，怎样让内部网格跟随变形，同时发现并阻止单元翻转？

**当前进度 · 可运行原型**。支持四面体质量检查、交互式控制笼、直管局部收窄、多步撤销与重做、几何导出。仅面向科研与教学，不用于临床诊断或治疗决策。

![合成直管收窄后的质量分布](docs/tube.png)

## 试用合成直管

1. 启动后自动载入 289 个节点、768 个四面体的直管。调整 **筛选缩放雅可比低于**，点击表中任意一行，高亮对应四面体。**重置视图** 恢复全网格显示。
2. 保持 Z 范围 0 至 6、半径缩小 25%，点击 **应用收窄**。体积从约 18.37 降至 12.88。直方图中的竖线表示初始分布。可用 **撤销**、**重做** 对比。
3. 将半径缩小量改为 100% 再提交。中间截面塌缩，程序应拒绝修改并报告单元 ID。
4. **导出 VTU** 输出双精度坐标、四面体连接和全局 ID。请保存到新文件，导出不含仿真场或其他属性。

编辑后标题栏出现星号。关闭窗口或替换模型前，可以保存、放弃或取消。撤销与重做会退出控制笼模式。最多保留 32 步，按 256 MiB 坐标存储预算缩减，至少保留一步。

**打开** 或命令行首个参数可载入纯线性四面体 VTU，VTP 和 STL 仅供表面浏览。当前收窄工具沿平行 Z 轴、穿过包围盒中心的直线工作，适用于轴对齐的直管，不能跟随弯曲中心线。详见[算法与数据约定](docs/DEVELOPMENT.md)。

## 手动编辑控制笼

先设置起止 Z，再点击 **编辑控制笼**。拖动中间层白色控制点，蓝色控制笼与网格同时预览变形。上下两端和区间外的节点保持原位。旋转视图可以看到被网格遮挡的控制点。

松开鼠标时，程序会检查受影响单元的方向、退化情况和 **缩放雅可比绝对值下限**。若检查失败，控制点和网格一起恢复到上次有效状态，状态栏报告失败的单元。拖动期间的颜色与统计对应最近一次提交。关闭编辑后可重新设置区间。

![拖动中间控制点后的网格](docs/cage.png)

## 只编辑一条分支

点击 **分叉管算例** 加载合成分叉管。默认取 Z 在 0 和 3 之间的节点，选中左支。点击 **应用收窄**，再用 **撤销** 比较左右两侧。

![独立收窄左侧分支](docs/branch.png)

对导入的四面体网格，先将起止 Z 设在分叉以上，点击 **查找连通区域**，按区域编号、平均 X 坐标和节点数选择连通分量。调整 Z 区间会重置选择。若区间内仍存在连接两支的单元，程序会将两支视作同一个区域。区域选择也适用于手动控制笼。

## 截面积对比

每次成功收窄或松开控制点提交变形后，面板显示本次操作前后的截面积和变化率。截面位于 Start Z 和 End Z 的中点，面积单位是模型长度单位的平方。默认直管半径缩小 25% 时，Z = 3 的面积减少 43.75%。切换区域、修改区间、撤销或重做都会清空上次对比。

核心函数 `sectionArea` 支持指定 Z。它累加四面体与水平面的交多边形面积。选择分支时，只统计含该区域节点的单元。弯曲血管的水平截面可能与中心线法向截面不同。

## 0.1 版本的演示目标

1. 读取一份含四面体的 VTU，显示原始网格，标出异常单元。
2. 选择一段血管，建立自由变形（FFD）控制笼，拖动控制点模拟局部收窄。
3. 对比变形前后的质量分布，定位最差单元。若出现翻转或退化，拒绝提交并保留原网格。
4. 撤销或重做一次有效编辑，导出 VTU，重新读入并核对坐标与拓扑。

## 规划文档

- [0.1 原型验收记录](docs/ACCEPTANCE.md)列出两个算例的质量对比、三档性能测试与复现命令。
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

已在 Windows x64、VS2026、Qt 5.14.2、VTK 9.6 下验证 Debug 和 Release。配置时加上 `-DBIOVASCULAR_TEST_DESKTOP=ON` 可在有 OpenGL 的桌面上运行视口、筛选、变形与撤销测试。Qt 6 组合尚未验证。

## 可选的 MFEM 线弹性算例

使用双精度 MFEM。把 MFEM_DIR 指向含 MFEMConfig.cmake 的构建目录，确保 MFEM 与项目的构建配置一致。以下命令运行独立的 Debug 测试，无需 Qt 或 VTK。

```powershell
cmake -S . -B build/solid -G "Visual Studio 18 2026" -A x64 -DBIOVASCULAR_BUILD_DESKTOP=OFF -DBIOVASCULAR_BUILD_MFEM=ON -DMFEM_DIR=D:/mfem/out/build
cmake --build build/solid --config Debug
ctest --test-dir build/solid -C Debug --output-on-failure
```

`makeTubeMesh` 保留节点顺序，要求共形四面体网格的两端分别位于最小和最大 Z 平面。入口、出口、侧壁的属性编号依次为 1、2、3。分叉的同高出口共用编号 2。

`SolidTests` 使用实心直管，固定入口、出口施加轴向面力、侧壁自由。取杨氏模量 1000、泊松比 0、面力 10，逐节点检查轴向位移为 0.01 Z，逐单元检查 von Mises 应力为 10。另有固定出口时的反向加载测试。

要在桌面端使用求解器，在上述配置基础上启用 Qt 和 VTK（含 RenderingAnnotation），再构建 Debug。

```powershell
cmake -S . -B build/solid -DBIOVASCULAR_BUILD_DESKTOP=ON -DBIOVASCULAR_TEST_DESKTOP=ON -DCMAKE_PREFIX_PATH=D:/qt/5.14.2/msvc2017_64 -DVTK_DIR=D:/vtk/build
cmake --build build/solid --config Debug
ctest --test-dir build/solid -C Debug --output-on-failure
```

1. 选择 **直管算例**，可先做局部收窄。切换到右侧 **计算** 页。仅内置实心管和空心管支持求解。
2. 输入杨氏模量、泊松比（界面默认 0.3），选择固定端。另一端施加均匀轴向面力，正值拉伸、负值压缩。面力与杨氏模量单位一致。小应变模型适用于小变形，此处未模拟血管壁内压。
3. 点击 **求解** 自动进入 **结果** 页，切换节点位移模或单元 von Mises 应力。位移沿用模型长度单位，应力沿用杨氏模量单位。修改输入会清除旧结果。
4. **变形显示倍率** 只控制形状显示倍率，1 表示实际位移。**播放变形动画** 在原始和放大的静力变形间循环，颜色始终表示满载结果。切回 **网格** 停止动画，主视图的几何、撤销历史和导出内容保持不变。

### 空心管内压

启用 MFEM 后，右侧的 **网格 / 计算 / 结果** 共用一个 3D 视口。在 **网格** 页填写内半径和壁厚，点击 **创建空心管**。收窄或编辑控制笼后，在 **计算** 页设置内压并点击 **求解**，即可在 **结果** 页对比原始和当前几何。详见[图文导览](docs/PressureGuide.md)。

默认长度 6、内半径 1、壁厚 0.2，周向 24 等分、轴向 16 等分、壁厚方向 2 层，共 1,224 个节点和 4,608 个一阶四面体。两端面 XYZ 全固定，外壁自由。仅在内壁对参考构形施加均匀面力 `-p n`，其中 n 是管壁实体指向管腔的外法线。

默认杨氏模量 1000、泊松比 0.3、内压 2。点击 **求解**，本机 Debug 算例的最大位移约为 0.01105，最大 von Mises 应力约为 11.20。长度单位自定，内压与杨氏模量须使用相同应力单位。默认 5 倍放大仅影响显示。动画为静力位移插值。该小应变算例验证了膨胀方向、固定端和载荷线性，尚未做网格收敛验证。

## 简体中文界面

桌面端默认使用简体中文。构建时需要 Qt LinguistTools，CMake 调用 lrelease 生成 QM，再通过 rcc 嵌入程序。Qt 标准对话框优先使用本机 Qt 翻译目录下的 qt_zh_CN.qm。

修改界面文案时，在代码中用 `tr()` 标注英文原文，运行 `cmake --build build/solid --config Debug --target update_translations` 更新词条。用 Qt Linguist 打开 [BioVascular_zh_CN.ts](translations/BioVascular_zh_CN.ts)，完成翻译并保存，再重新构建桌面程序。

## 数据与贡献

先使用可自行生成的合成网格。公开案例需注明来源、许可和复现步骤。请勿在仓库、截图或 Issue 中上传患者身份信息、未获授权的影像、专有代码或内部资料。

本项目采用 [MIT 许可证](LICENSE)。第三方依赖和外部数据各自遵循原许可证。
