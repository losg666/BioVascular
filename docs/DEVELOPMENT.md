# BioVascular 1.1 技术架构

## 里程碑交接

每轮更新 [驾驶舱](Dashboard.html) 的本次进展、证据等级、限制、路线与待决策事项。全量 Release 回归通过后运行 `node tools/RefreshDashboard.mjs`，同步测试数据、源码片段与最近五次提交。脚本使用 Node.js 内置模块，默认构建目录为 build/solid，可在命令末尾指定其他目录。页面为离线快照，未提交的改动不在 Git 列表内。核对跳过项和数值趋势后再交付。

## 架构入口

[多尺度求解与脉动工程](PulseProject.md)介绍出口方程、工程格式和多进程执行。桌面单次求解和工程快照共用 SolidPages::configuredPulse，批处理通过 PulseWorker 调用同一个 bio::solvePulsatile。

[首页](../README.md) · [工作台插件](Workbench.md) · [非线性管壁](Wall13.md) · [中心线血管](Centerline14.md) · [开发路线](ROADMAP.md)

## 从窗口看架构

主程序管理网格、撤销栈和三维视口。**Morph** 插件提供局部收窄与控制笼编辑。可选的 **Multiphysics** 插件在网格页加入空心管创建工具，另外添加计算页和结果页。结构、血流、电磁、耦合与扫描共用这个插件和同一份几何。求解算法集中在独立的 C++ 库里，可脱离桌面运行。

```mermaid
flowchart TD
    App["BioVascular.exe"] --> UI["BioVascularUI · MainWindow"]
    UI --> Edit["网格编辑 · 撤销栈 · VTK 视口"]
    UI --> PM["PluginManager"]
    PM --> Morph["Morph.dll · MorphPage"]
    Morph --> FFD["BioVascularMorph · FFD 与连通区域"]
    FFD --> Core
    PM -->|QPluginLoader 动态加载| Plugin["Multiphysics.dll"]
    Plugin -->|每个窗口创建一份| Pages["SolidPages · 计算与结果"]
    Pages --> Scan["MagneticScan · 曲线与 CSV"]
    Pages --> Centerline["CenterlineEditor · 创建与病变扫描"]
    Centerline --> Core
    Centerline -->|可选刚壁 Stokes| Solver
    Pages --> Solver["BioVascularSolid · MFEM 求解"]
    Pages --> Project["PulseProject · 方案与工程文件"]
    Project -->|每个方案一个进程| Worker["PulseWorker.exe"]
    Worker --> Solver
    Solver -->|逐出口隐式耦合| Outlet["1D 弹性管与 0D RCR"]
    UI --> IO["BioVascularIO · VTK 网格转换"]
    Pages --> IO
    IO --> Core["BioVascularCore · MeshData 与几何算法"]
    Solver --> Core
```

图中箭头表示调用或使用关系。构建目标以 [CMakeLists.txt](../CMakeLists.txt) 为准。

| 目标 | 类型 | 主要职责与入口 |
| --- | --- | --- |
| BioVascular | 可执行程序 | [main.cpp](../app/main.cpp) 初始化 Qt、中文翻译和窗口，打开指定文件或内置直管 |
| BioVascularUI | 静态库 | [MainWindow](../app/MainWindow.cpp) 持有当前网格、撤销栈和渲染器，管理文件、选区与页面切换 |
| Morph | Qt 动态插件 | [MorphPage](../app/MorphPage.cpp) 管理控制笼、轴约束、位移和截面积对比 |
| BioVascularMorph | 静态库 | FFD 绑定、区域识别、局部收窄，供变形插件和测试使用 |
| BioVascularIO | 静态库 | [VtkMesh](../io/VtkMesh.cpp) 读取文件，在核心网格与 VTK 显示数据之间转换 |
| BioVascularCore | 静态库 | [MeshData](../core/MeshData.h)、质量检查、变形有效性检查、截面积计算和[中心线血管生成](../core/CenterlineVessel.cpp)，依赖 Eigen |
| Multiphysics | Qt 动态插件 | [插件工厂](../app/MultiphysicsPlugin.cpp) 创建 [SolidPages](../app/SolidPages.cpp)，负责输入、单位转换、求解调度和结果显示 |
| BioVascularSolid | 静态库 | [solver](../solver/) 实现结构、流体、电势和耦合求解，依赖核心库与双精度 MFEM，无 Qt 或 VTK 依赖 |

## 从编辑到显示

1. **载入几何**　主窗口通过 `installMesh` 替换当前网格，清理撤销历史并通知插件。内置实心直管启用轴向拉伸。插件创建空心管时通过 `replaceGeometry` 请求宿主替换网格，成功后保存原始几何并启用内压和耦合模式。内置空心直管和空心分叉管均支持这些模式。含 RegionId 与 FaceTags 的外部四面体网格按区域启用计算。无标记网格和实心分叉管仅供几何操作。
2. **编辑网格**　变形插件校验形变后调用 `commitPoints`，主窗口处理撤销重做。插件只读访问 `current.volume`。撤销栈索引变化触发 `meshEdited`，清除失效结果。单纯切换页面会保留结果。
3. **执行求解**　空心管编辑坐标用 mm，求解前转为 m，杨氏模量从 MPa 转为 Pa，压力从 mmHg 转为 Pa。均布内压和稳态流固模式先求解原始几何，坐标变化后再求解当前几何。脉动流从当前网格启动，结果帧按物理时间保存。
4. **查看结果**　`MainWindow::changePage` 通知工作台切换显示。结果页隐藏宿主模型，用独立的 VTK 对象显示场、色标和变形。离开结果页会停止播放并恢复宿主模型。显示倍率和动画不改变编辑网格、撤销记录或几何导出。

## 从界面到求解器

| 操作 | 主要调用路径 | 载荷与反馈 |
| --- | --- | --- |
| 实心直管拉伸 | `solve → solveTension` | 一端固定，另一端施加轴向面力 |
| 空心管均布内压 | `solveGeometry → solvePressure` 或 `HyperelasticWall::solve` | 直接给内壁施压，无流体求解 |
| 单向流固 | `solveStokes → solveWallPressure` 或 `HyperelasticWall::solve` | 仅传递压力，管壁位移不更新流体域 |
| 稳态双向流固 | `solveGeometry → solveCoupledTube` | 压力和剪切力加载线弹性管壁，位移更新流体域 |
| 结果页固定血流电磁计算 | `solveElectric → electricForFlow → solveElectromagnetics` | 使用已有速度计算电磁场，不改变流速 |
| 计算页电磁流固耦合 | `solveCoupledTube → solveNavierStokes → solveElectromagnetics` | 洛伦兹体力反馈给流体，流体再作用于管壁 |
| 磁场强度扫描 | `scan → solveGeometry → MagneticScan` | 每个场强从同一份未加载的当前几何重新求解，以零场为基准，独立展示并可导出 CSV |
| 刚壁脉动流 | `solve → solvePulse → solvePulsatile → solveFlow` | 在固定管腔上按时间推进，正弦压力或 CSV 压力/流量入口，固定压力或 RCR 出口 |
| 瞬态双向流固 | `solvePulse → solvePulsatile → solveFlow → advanceWall` | 每个时间步迭代 ALE 流场和管壁，支持线弹性或 Neo-Hookean |
| 中心线建模 | `createCenterlineModel → CenterlineEditor::createVessel → makeCenterlineVessel` | 生成带区域和边界标签的共节点流固网格 |
| 病变幅值扫描 | `CenterlineEditor::scan → sweep → makeCenterlineVessel` | 每个幅值独立生成几何，按需调用 `solveNavierStokes` 的零密度 Stokes 路径 |

### 0.12–0.13 动态 ALE 与非线性管壁

`SolidPages::configuredPulse` 将界面参数转换为 SI 并构造 `DynamicWall`。每个时间步，[`advanceWall`](../solver/TubeFlow.cpp#L954) 从上一步收敛位移开始。`displacedMesh` 对共节点模型平滑延拓流体内部节点，合成直管与分叉模板从移动内壁重建管腔。流体动量方程用流速减网格速度作为 ALE 对流速度，移动壁面使用网格速度作为速度边界。

流体将当前界面的压力和切向剪切传给管壁。管壁采用后向欧拉，预测量来自上一步位移和速度。`advanceWall` 按参考半径归一化最大位移修正量。每轮从同一份已接受的流体和 RCR 历史试算，收敛后提交与当前流场相配的网格和端口历史。

选择 Neo-Hookean 且参考压力大于零时，[`HyperelasticWall`](../solver/TubeHyperelastic.cpp#L228) 先恢复无载管壁，使复载后回到输入几何。无载构形用于计算变形梯度，随动压力与剪切在当前构形积分，结果位移以输入几何为基准。动态求解每个工况初始化一次，之后复用该构形。静态页可显示 von Mises 应力，脉动页显示随时间变化的管壁位移与流场。

### 0.14 中心线网格与扫描

[`makeCenterlineVessel`](../core/CenterlineVessel.cpp#L90) 先生成直管的管腔和实体壁拓扑，配对共节点界面并写入 `MeshData::vessel`。随后沿三次 Hermite 中心线布置法向截面，根据弧长窗和截面方位调整半径，检查单元质量与边界连通性。区域 1 是流体，区域 2 是实体壁。面标记 1、10、2、3、4 分别对应入口、出口、实体端面、外壁和流固界面。网格进入桌面后复用带标签网格的求解路径。

[`CenterlineEditor::scan`](../app/CenterlineEditor.cpp#L209) 以选定病变的半径变化倍数为自变量，保持其他输入一致。表格汇总法向截面积、管腔体积和最小缩放 Jacobian。启用血流时，在指定压差和黏度下求每组几何的刚壁 Stokes 入口流量。病变幅值是局部半径参数，截面积和流量由每个工况重新计算。

### 0.10 外部四面体网格

[读取 VTU](../io/VtkMesh.cpp) 将 RegionId 和 FaceTags 写入 MeshData::vessel。[VesselMesh](../core/VesselMesh.cpp) 按每个四面体的对顶点索引确定面，用排序后的三个局部顶点编号检查相邻单元、内外面与共节点界面。端口标签保持原始编号。入口面积 A 给出无量纲化长度 √(A/π)，不要求截面为圆形。

1. extractDomain 压紧局部节点和单元，同时保留回到原始网格的索引。makeTubeMesh 在 MFEM 定向后按面匹配属性，出口按标签升序映射到属性 2、5、6、7 等。稀疏外部编号不会决定 MFEM 数组大小。
2. solveFlow 对首个出口取压力基准，汇总其余出口的压力载荷。每个启用 RCR 的出口独立更新电容状态。recoverFlow 将壁面压力与剪切映射回原始节点，sections 按入口和升序出口保存流量与截面数据。
3. solveTube 在区域 2 上求解，固定标签 2，在标签 4 积分压力或剪切，回填原始节点位移和单元应力。单向 Stokes 只传压力。稳态双向迭代移动共享界面，纯流体内部节点保持原位，每轮检查单元退化和翻转。当前外部网格残差取所有管壁节点最大位移更新量除以等效入口半径。
4. 结果页按标签显示端口数据。结构场仅绘制管壁单元，导入流体场的速度剖切按包围盒最短方向筛选四面体重心。几何导出保留原始区域和面标记。内置管模板仍走原来的拓扑重建路径。

[网格格式与算例](PressureGuide.md#external) · [读写与求解测试](../tests/TestVtkMesh.cpp)

### 0.9 边界条件及周期分析

[PulseBoundary.cpp](../app/PulseBoundary.cpp) 读取一周期数据并转换到 SI。CSV 末行时间决定周期，入口在每个时间步末按相位做线性插值。指定流量时，以相同的 Oseen 矩阵分别求基础解和单位入口载荷响应，再按入口通量线性组合。入口施加的是总流量约束，不指定截面速度分布。

每个 RCR 端口的电容相对压力从零开始。记 G = 1/(C/Δt + 1/R₂)，a = GC/Δt，外流为正，则 pᶜₙ₊₁ = a pᶜₙ + G Qₙ₊₁。边界压力等于参考压力加 pᶜₙ₊₁ + R₁Qₙ₊₁。OutletOperator 将 (R₁ + G) 对应的通量项隐式加入动量算子，按 R³/μ 无量纲化。内置管和带标签模型的各出口均可独立启用。

最后一帧的 cycle 保存末周期壁面统计和端口误差。对同一相位的端口采样，分别计算流量和压差的相邻周期差值 L² 范数，除以末周期对应范数（分母下限 1e−30）。入口减去第一出口参考压力，各出口减自身参考压力。两项都不超过 1% 才标记端口周期收敛，不自动提前终止。该判据不能证明速度场、WSS 或网格收敛。

### 刚壁脉动流的时间离散

[TubeFlow.cpp](../solver/TubeFlow.cpp) 在正弦入口模式下将心率换算为周期 T，每周期分为 ceil(T / 最大步长) 个等长步。从静止开始，入口压力为平均值加 A sin(2πt/T)。压力尺度取平均压差绝对值与振幅的较大者，两者均为零时取 1 Pa，允许瞬时压差过零。

速度时间导数使用后向欧拉。以入口半径 R 为长度尺度，动量矩阵增加 ρR²/(μΔt) 倍的 P1 一致质量矩阵，右端加入同一矩阵乘上一步速度。每步用上一步速度组装对流矩阵，以 GMRES 求解线性化系统。沿用稳态 MINI 消元所得压力稳定项，质量与对流只作用于节点速度。固定几何的扩散、质量、散度和预条件器跨步复用。

[Flow.Womersley](../tests/TestSolid.cpp) 取半径 1、管长 6、黏度 1、密度 2/π、周期 1、零均值和单位压差振幅。Womersley 数为 2。周期解析流量除以单位压差的 Poiseuille 流量 π/48 后为 0.689791 sin(2πt) − 0.452446 cos(2πt)。取首周期后半段减弱启动影响。每周期 8、16、32 步时，归一化均方根误差分别为 0.11866、0.07138、0.04534，各步进出口流量差小于基准流量的百万分之一。该检查只覆盖当前网格上的时间步加密，未验证空间收敛。

### 三场耦合的两层迭代

```mermaid
flowchart TD
    A["当前未加载管壁"] --> B["按管壁位置建立流体域"]
    B --> C["求流速与压力"]
    C -->|速度与外加磁场| D["求电势、电流密度与洛伦兹体力"]
    D --> E{"速度和体力残差达标？"}
    E -->|否，更新动量方程| C
    E -->|是，传递压力和剪切力| F["在未加载几何上求管壁位移"]
    F --> G{"管壁位移残差达标？"}
    G -->|否，松弛更新几何| B
    G -->|是| H["用最终流速计算电磁显示场"]
```

- **内层**　[TubeFlow.cpp](../solver/TubeFlow.cpp) 在非零磁场且有压差时调用 [TubeElectromagnetics.cpp](../solver/TubeElectromagnetics.cpp)，把洛伦兹力加入流体方程。Picard 迭代要求速度残差 ≤ 1e-6、体力残差 ≤ 1e-9。零场基准跳过电磁反馈。
- **外层**　[TubeCoupling.cpp](../solver/TubeCoupling.cpp) 将压力和剪切力交给 [TubeElasticity.cpp](../solver/TubeElasticity.cpp)，用 0.9 的松弛系数更新几何并检查单元。内壁位移修正量相对内半径的最大值小于 1e-5 时收敛，最多迭代 20 次。
- **界面响应**　双向和三场模式通过 `std::async` 运行 `solveCoupledTube`。界面每隔约 50 ms 检查任务、更新进度并传递取消请求。扫描按场强顺序执行，保留单次求解的结果。
- **模型范围**　三场耦合为稳态、小应变管壁和均匀外加静磁场。焦耳热作为结果输出，不求解温度场。播放动画展示静力变形插值，不能用来推断脉动过程。


## 空心分叉管求解

[BranchSample.cpp](../core/BranchSample.cpp) 的三个端口共用分叉处的三条半环。管壁节点每组三个，依次为内层、中层、外层。管腔用当前内壁坐标重建，径向第三个节点对应管壁每组的第一个节点。两侧三角面使用相同的对角线，压力和剪切力直接按节点传递。端面标记随坐标编辑保留，VTU 导出不包含这些标记。

[TubeFlow.cpp](../solver/TubeFlow.cpp) 以左出口压力为参考，入口和右出口分别施加相对该参考的压力载荷。压力恢复后再传递给管壁。流量按实际三角面法向积分，入口流入为正，出口流出为正。单向模式只传压力，双向模式还传剪切力。电磁反馈使用整个连通管腔，入口中心为零电势参考。

## 网格数据约定

- MeshData 分开存放双精度坐标与 TetCell 连接表。连接表使用内部索引，NodeId 和 CellId 用于追踪外部实体。不能假设文件 ID 连续。
- 内置的 `bio::readMesh` 读取 VTU 时检查单元类型。遇到不支持的体单元应明确报告，避免静默丢失。VTP 和 STL 按表面读取，不显示四面体质量。
- MeshValidation 先检查坐标有限性、索引范围、重复节点和重复单元，再进入几何计算。导入时报告方向异常并保留原始顺序。
- TetrahedronGeometry 按列构造 J = [p1−p0, p2−p0, p3−p0]，有符号体积为 det(J)/6。MeshQuality 对退化单独分类，按局部特征长度的三次方缩放体积容差。归一化指标应单独记录定义和参考值。
- 变形时比较同一单元参考态与候选态的方向。先排查原网格中已有的异常，再统计新增翻转。提交前检查与移动节点相邻的全部单元，包括跨越选区边界的单元。

## 当前算法约定

- VTU 优先读取 VTK 活动 GlobalIds，其次读取 GlobalNodeID 和 GlobalElementID。缺失时按输入顺序从 0 分配。ID 使用有符号 64 位整数，重复 ID、非法四面体和混合单元文件会被拒绝。
- 令 L 为四面体最长边。若 |det(J)| ≤ 10⁻¹² L³，则标记退化并将显示的 scaled J 设为 0。其余单元取 √2 det(J) 除以四个顶点各自三条邻边长度乘积的最大值。正向正四面体为 1，交换两个顶点后为 −1。Edge ratio 为最长边与最短边之比。
- 总体积按各单元绝对体积求和，表内显示带符号体积。红色表示负方向，紫色表示退化，正方向按质量从橙色过渡至青色。列表始终包含退化单元，最多显示排序最靠前的 100 项。
- 直管收窄采用 2 × 2 × 3 控制点的张量积 FFD。固定两端，沿径向移动中间控制层。轴向归一化位置为 u，目标半径缩小率为 r，径向缩放系数为 1 − 4ru(1 − u)。区间外和端面节点保持不变。每次相对当前网格计算。
- 变形只比较发生坐标变化的单元，包括跨过选区边界的单元。原始或候选单元退化、方向改变、候选 |scaled J| 低于下限时整次拒绝。已有负方向单元只要保持方向且满足质量约束即可变形。该检查不检测远距离表面自交。

## 附录 · 项目首周计划（历史记录）

| 日期 | 任务 | 完成依据 |
| --- | --- | --- |
| Day 1 | 用 CMake 建立 BioVascularCore、测试目标和 Qt/VTK 窗口 | 优先在 VS2026 x64 检查 Debug 和 Release，记录实际依赖版本与构建命令 |
| Day 2 | 实现 MeshData、TetCell 和 MeshValidation | 合法网格可遍历，非法索引能定位到单元 |
| Day 3 | 实现 TetrahedronGeometry 和基础质量计算 | 体积、方向、缩放、共面测试通过 |
| Day 4 | 接入 VtkMeshReader 和 MeshView | 分别加载 VTU、VTP 和 STL，核对数量与显示方式 |
| Day 5 | 实现 BernsteinBasis，汇总 GoogleTest 结果 | 下列测试全部通过，补充构建说明和演示记录 |

当前构建使用 VTK 所匹配的 Qt 主版本，已验证的组合见 [构建说明](../README.md#构建与测试)。

### 首批回归测试

标准样例的节点依次为原点和三个正坐标轴的单位向量。

| 测试 | 预期 |
| --- | --- |
| 标准四面体 | det(J) = 1，体积为 1/6 |
| 交换第二、第三节点 | 有符号体积为 −1/6 |
| 所有坐标乘 2 | 体积为 4/3 |
| 第四点移至 (1,1,0) | 体积为 0，标记退化 |
| 四节点网格引用索引 100 | 校验失败并报告位置，无越界读取 |
| 三次 Bernstein 基函数在 0.35 处求和 | 与 1 的绝对误差不超过 1e-12 |
| Bernstein 基函数在两端取值 | 左端仅首项为 1，右端仅末项为 1，其余为 0 |
| 拓扑与坐标完整性 | 合法样例通过，重复索引、重复单元、非有限坐标分别被拒绝 |
