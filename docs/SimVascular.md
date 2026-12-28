# SimVascular 算例加载插件

[求解器调试与参数设置报告](SolverTuning.html) · [六组网格及时间步对照数据](SolverBenchmarks.csv)

## 打开算例

在启用 MFEM 的 BioVascular 中，进入 **网格 → 导入 SimVascular**，选择某个分辨率目录下的 `case.json`。也可从 **打开** 切换到 SimVascular 文件筛选器，或把文件路径作为启动参数。每次打开一个分辨率。

```text
coarse/
├── case.json
└── mesh/
    ├── mesh-complete.mesh.vtu
    └── mesh-complete.exterior.vtp
```

这三个文件就能启动计算。波形使用 JSON 内嵌的 `time` 和 `flow_into_domain`。同目录的 `.flow`、`solver.xml` 和 `mfem/*.msh` 不参与读取。只含原始 SimVascular 工程、缺少这套清单或外表面编号的下载包需要先补齐输入。

1. 导入后自动进入 **计算**。红色为入口，灰色半透明为管壁，各出口分别着色。面列表中的数字是原始 `ModelFaceID`。
2. 点击三维边界或面列表，当前边界变黄。点击入口可查看一个周期的流量波形，负值表示反向流动。点击出口定位到对应的 RCR 行，双击参数可编辑完整数值。
3. 保留 **脉动流（刚性管壁）** 和 **算例入口流量**，确认密度、黏度、时间步及出口表格。压力列为远端参考压力 Pd。R1、R2 分别对应 Rp、Rd。改为稳态模式时，使用静态压力条件。
4. 点击 **求解**。计算默认从静止开始，跑一个入口周期，按约六个时间点保存用于显示的场。每个物理步都更新 RCR 和壁面统计。保存间隔仅影响留存的帧数。求解结束后从 **结果** 查看流速、压力、壁面剪切应力和各端口数据，按需导出 CSV。

![0159 入口高亮、流量波形和 RCR 编辑表](SimVascular-0159.png)

**算例复用**　建议保留完整原始目录。界面中的编辑仅对当前会话生效。导出 VTU 保存网格和内部面标记，重新加载完整波形及 RCR 时请打开原始 `case.json`。

## 数据约定与换算

加载器支持本项目模型包使用的单流体域线性四面体，单入口、任意数量的 RCR 出口及一个或多个以 `wall` 开头的壁面。根据外表面 `GlobalElementID` 查找所属四面体，用 `GlobalNodeID` 校对对面三个顶点，再通过 `faces` 与 `boundary_conditions` 的名称关联边界。体网格全局编号要求从 1 连续编号，允许文件中节点与单元重排。出口按原始面号升序映射为内部标签 10、11……，入口为 1，壁面为 3。界面及其导出的截面 CSV 使用原始编号。

| 数据 | 算例单位 | 乘数 | 插件输出 |
| --- | --- | ---: | --- |
| 坐标 | cm | 0.01 | m |
| 入口流量，流入为正 | cm³/s | 10⁻⁶ | m³/s |
| 密度 | g/cm³ | 1000 | kg/m³ |
| 动力黏度 | dyn·s/cm² | 0.1 | Pa·s |
| Rp、Rd | dyn·s/cm⁵ | 10⁵ | Pa·s/m³ |
| C | cm⁵/dyn | 10⁻⁵ | m³/Pa |
| Pd | dyn/cm² | 0.1 | Pa |

时间使用秒。坐标在桌面显示时转成 mm，RCR 表格用 mmHg、mL 和秒。插件要求 `units=cm`、网格缩放因子为 1、初始 RCR 压力为零。波形须从零时刻开始、时间严格递增、周期首尾闭合。清单中的其他 svMultiPhysics 迭代和输出配置不会覆盖 BodySim 求解器设置。

## 插件调用

加载器入口是 [CaseLoader.h](../io/CaseLoader.h) 的 `bio::CaseLoader`，IID 为 `org.biovascular.CaseLoader/1.0`。插件由 Qt 动态加载，独立于工作台插件和 MFEM，宿主与插件需使用兼容的 C++ ABI、Qt 和运行库。加载失败会抛出异常，桌面在成功读取后才替换当前网格。

```cpp
#include "CaseLoader.h"
#include <QCoreApplication>
#include <QPluginLoader>

QPluginLoader plugin(QCoreApplication::applicationDirPath() + "/loaders/SimVascular");
auto* loader = qobject_cast<bio::CaseLoader*>(plugin.instance());
if (!loader)
    throw std::runtime_error(plugin.errorString().toStdString());
auto data = loader->load(path);
```

[桌面入口](../app/CasePage.cpp) 与 [CaseBenchmark](../tools/CaseBenchmark.cpp) 使用同一加载器。桌面通过可编辑表格构造 `PulseSettings`。命令行直接传入 SI 数据。二者均调用 [solvePulsatile](../solver/TubeFlow.cpp)，通过 MFEM 组装刚壁瞬态流动方程，使用上一步速度线性化对流，在出口隐式更新三元 Windkessel，并用入口单位载荷响应满足给定流量积分。

## 复现基准

以下 PowerShell 示例使用已配置的 VS2026 Release 构建。运行前将 Qt、VTK 和 MFEM 的 DLL 目录加入 PATH。

```powershell
cmake --build build/solid --config Release --target BioVascular CaseBenchmark CaseLoaderTests
$case = (Get-Item model\*0159*\cases\*\coarse\case.json).FullName
build/solid/Release/BioVascular.exe $case
build/solid/Release/CaseBenchmark.exe $case
build/solid/Release/CaseBenchmark.exe $case 2
# 0.12 可选非牛顿模型，使用算例中的黏度作为高剪切极限
build/solid/Release/CaseBenchmark.exe $case 2 --carreau
```

不传步数只加载。传入正整数后按原波形和原时间步运行指定前缀，最多一个周期。命令行打印 SI 数值及内部标签。前缀结果不计算完整周期指标。Windows 峰值使用进程峰值工作集。加载时间不含界面质量检查与渲染。求解时间含网格校验、准备、迭代及结果恢复。

## 求解器改动

- 三个速度分量共用一套标量扩散和时间质量矩阵，静止首步跳过零对流项的组装。RCR 载荷仅存储出口非零自由度。
- 瞬态压力自由度超过 10,000 时，采用块下三角预条件。速度平滑器加入出口低秩修正。压力块在质量矩阵平滑之外加入[多层压力校正](../solver/PressureCycle.h)，应对小时间步下的压力低频误差。开口压力锚定只用于预条件器。
- 0159 粗网格的原始算法报 `Inlet flow constraint failed`，未完成首步。加入多层压力校正后首步完成，耗时 79.325 秒、479 次迭代。继续调整分块预条件后先观察到流量相对差约 2.94×10⁻⁴，因此把大网格的 GMRES 相对容差收紧到 10⁻¹⁰。最终复测耗时 45.424 秒、107 次迭代，两次收敛结果的入口载荷均约 1,573 Pa。

## 测试范围

本地 0011、0031、0054、0159 共 15 份清单已进行加载检查。下列测试只用于验证起步收敛、流量平衡和资源占用。初始静止首步没有对流，第二步才包含对流和上一时刻的 RCR 历史。完整周期耗时、周期稳定性、网格无关性以及与 svMultiPhysics 的逐场一致性仍需单独验证。

Windows、VS2026 x64 Release、MFEM 双精度，环境变量 `OMP_NUM_THREADS=4`。不同规模分别启动进程，部分测试与编译或其他测试同时运行，耗时为单次观测。准备时间是总求解时间的一部分，从流体域提取到预条件器构造，包含矩阵组装，不含前置网格校验。流量相对差取 |入口流量 − 出口总流量| / |入口流量|。入口载荷为满足给定流量而求得的边界压力，与截面平均压力分开输出。

### 首步性能

各算例按原时间步推进到 0.001 s。下表的求解时间不包含加载时间。

| 算例 | 四面体数 | 加载 (s) | 准备 (s) | 求解总计 (s) | GMRES 迭代 | 峰值 (MiB) | 入口载荷 (Pa) | 流量相对差 |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| 0159 coarse | 959,194 | 0.194 | 24.07 | 45.42 | 107 | 1,053 | 1,573 | 3.43×10⁻⁷ |
| 0159 medium | 3,519,334 | 0.714 | 92.20 | 166.51 | 89 | 3,652 | 2,278 | 9.80×10⁻⁷ |
| 0159 fine | 4,401,147 | 1.303 | 128.70 | 232.74 | 81 | 4,010 | 2,365 | 3.74×10⁻⁷ |
| 0031 coarse | 1,000,019 | 0.266 | 28.67 | 54.72 | 112 | 1,122 | 11,448 | 5.23×10⁻⁷ |
| 0031 medium | 2,396,588 | 1.010 | 60.88 | 124.21 | 108 | 2,605 | 14,068 | 1.49×10⁻⁶ |
| 0031 fine | 4,966,851 | 1.478 | 150.29 | 296.86 | 100 | 4,628 | 16,717 | 3.79×10⁻⁶ |

各组的总流量都接近平衡，但首步压力仍对空间离散敏感。0031 的中网格到细网格，入口载荷增加约 19%。首步还包含从静止到非零给定流量的启动过程。比较物理结果时应先运行至周期稳定，再对相同时相的截面压力、出口分流比和壁面剪切应力做网格与时间步收敛检查。首步时间包含一次性准备开销，不能直接乘以总步数估算整周期耗时。

### 两步瞬态检查

| 算例 | 总耗时 (s) | 累计 GMRES 迭代 | 峰值 (MiB) | 第二步入口 (mL/s) | 第二步流量相对差 |
| --- | ---: | ---: | ---: | ---: | ---: |
| 0159 coarse | 67.241 | 321 | 1,103 | 13.3514 | 4.15×10⁻⁸ |
| 0031 coarse | 80.480 | 341 | 1,167 | 26.7441 | 3.13×10⁻⁷ |

两次检查均从静止推进至 0.002 s。0159 有 4 个 RCR 出口，0031 有 9 个。每步对入口约束求解单位载荷响应，累计迭代数包含该响应及主方程。

算例来源为 Vascular Model Repository。0159 图示使用本地模型包，致谢 NLM R01LM013120、NHLBI HHSN268201100035C。分发原模型时保留包内的 VMR-README-COPYRIGHT.txt。
