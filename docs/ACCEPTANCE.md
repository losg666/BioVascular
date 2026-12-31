# BioVascular 版本验收记录

## 1.1 版本验收

2026-12-31，VS2026 x64 Release、双精度 MFEM、桌面测试开启。全量构建成功，CTest 27/27 通过，180.10 秒。Solid 22 项通过。Desktop 20 项通过，未设置 BIOVASCULAR_CASE_0159，跳过 Desktop.SimVascularCase。

[驾驶舱与曲线](Dashboard.html) · [空间测试](../tests/TestSolid.cpp#L119) · [时间测试](../tests/TestSolid.cpp#L140)

| 固定壁直管 | 粗 | 中 | 细 | 验收条件 |
| --- | --- | --- | --- | --- |
| 稳态周向 × 径向 × 轴向 | 12×2×8 | 24×4×16 | 48×8×32 | 同步翻倍 |
| 流体四面体 | 864 | 8064 | 69120 | 带标签共节点网格 |
| 入口流量相对 π/24 的误差 | 13.5978% | 3.64979% | 0.930495% | 逐档下降，末档 < 1.5% |
| 脉动每周期步数 | 8 | 16 | 32 | 固定中档网格 |
| Womersley 后半周期归一化 RMS | 0.118661 | 0.0713817 | 0.0453365 | 逐档下降，末档 < 0.08 |

以稳态解析流量和脉动参考流量 π/48 分别归一化，进出口最大不平衡为 7.30×10⁻¹⁰ 和 2.27×10⁻⁷，均低于 10⁻⁶。空间误差包括多边形边界近似。时间试验沿用已有单周期测试，新增最大不平衡记录，保留空间误差及启动瞬态。以上不能推断壁面剪切、动态管壁或真实血管的收敛性。

复现时执行下节两条构建、测试命令，通过后在仓库根目录运行 `node tools/RefreshDashboard.mjs`。脚本只刷新数据，架构、等级和风险结论由维护者复核。

## 1.0 与 0.15 版本验收

Windows x64、VS2026 Release、Qt 5.14.2、双精度 MFEM。全量构建成功，CTest **27/27 通过**，用时 175.59 s。Solid 内部 21 项通过。Desktop 内部 20 项通过，未配置 BIOVASCULAR_CASE_0159，跳过 Desktop.SimVascularCase。未验证真实血管的全周期多尺度精度或并行加速比。

[操作、方程与模型边界](PulseProject.md)

| 用例 | 核对内容 |
| --- | --- |
| [Flow.MultiscaleOutlet](../tests/TestSolid.cpp#L238) | 固定入口流量波形，比较仅用 RCR 和左支串联四段弹性管的流量分配。四个时间步逐段检查动量、储血、末端压力和电容递推，绝对容差 10⁻⁹，分支总流量容差 10⁻⁷。拒绝零分段。 |
| [Project.RestoreAndCompareWorkers](../tests/TestProject.cpp#L8) | 文件回读保留大于 2⁵³ 的节点编号、连接关系及分段数。两个方案分别使用一个和两个独立进程复算并逐值比较末帧摘要。另加负黏度方案检查失败隔离。拒绝未知版本和截断文件。 |
| [Desktop.PulsatileFlow](../tests/TestDesktop.cpp#L573) | 脉动 CSV、RCR、1D、非牛顿与动态壁面组合求解，检查末端显示和将当前工况加入工程。 |

复现命令（已有启用桌面和 MFEM 的 VS2026 构建目录）

```powershell
cmake --build build/solid --config Release --target ALL_BUILD --parallel 5
ctest --test-dir build/solid -C Release -j 3 --output-on-failure
```

## 0.14 版本验收

Windows x64、VS2026 Release、Qt 5.14.2、VTK 9.6，启用双精度 MFEM 和桌面测试。最终运行 **26/26 项 CTest 通过**，总用时约 175 s。`Solid` 和 `Desktop` 各自包含多项子测试。

| 检查项 | 通过条件 | 回归入口 |
| --- | --- | --- |
| 0.12 动态流固耦合 | 流体界面与壁面具有相同的节点位置和速度，位移修正量达到耦合容差 | [`PulseMaterial.MovingWall`](../tests/TestSolid.cpp#L496) |
| 0.13 超弹性小载荷与预应力 | 小载荷下峰值位移和应力与线弹性相对差在 0.2% 内。参考压力复载时峰值位移小于 10⁻⁸（模型长度单位）且应力为正，卸载后应力接近零 | [`HyperelasticWall.SmallLoadAndPrestress`](../tests/TestSolid.cpp#L521) |
| 0.13 瞬态时间步加密 | 使用同一合成直管，在 0.05 s 比较步长 0.05、0.025、0.0125 s 的径向位移，同时检查流固界面的坐标和速度 | [`HyperelasticWall.CoupledTimeRefinement`](../tests/TestSolid.cpp#L544) |
| 0.14 中心线几何 | 校核直管管腔体积、端口与界面标签、法向截面、病变面积和重复生成的坐标一致性，拒绝使管腔闭合的组合 | [`CenterlineVessel` 测试](../tests/TestTube.cpp#L62) |
| 0.14 稳态流量与桌面流程 | 同一压差下验证狭窄使刚壁 Stokes 流量降低，并核对出入口流量。桌面测试覆盖扫描、失败行、CSV 导出与生成血管上的预应力求解 | [`Flow.CenterlineStenosisReducesSteadyFlow`](../tests/TestSolid.cpp#L573) · [`Desktop.CenterlineScanAndPrestressedWall`](../tests/TestDesktop.cpp#L496) |

在项目根目录，使用按 README 配置了 `BIOVASCULAR_BUILD_MFEM=ON` 和 `BIOVASCULAR_TEST_DESKTOP=ON` 的构建目录复现。

```powershell
cmake --build build/solid --config Release --target BioVascularTests SolidTests BioVascular DesktopTests BioVascularIOTests CaseLoaderTests -- /m:1 /nr:false
ctest --test-dir build/solid -C Release --output-on-failure -j 2
```

新版管壁和中心线回归使用合成血管。时间步加密在固定空间网格上比较位移。全局管段相交需另行检查。[0.12 真实流体网格试算](Pulse12.md#真实模型复测)记录的是刚壁启动阶段。

## 0.1 原型验收记录（历史）

2026-12-17 · Windows x64 · VS2026 / MSVC 19.52 · Qt 5.14.2 · VTK 9.6 · Eigen 3.4.0

### 两个合成算例

坐标使用无量纲模型单位。按 [README](../README.md) 中的步骤载入样例，质量下限设为 0，收窄幅度设为 25%，每个算例只提交一次。原始数据由 [直管生成器](../core/TubeSample.cpp) 和 [分支生成器](../core/BranchSample.cpp) 生成。

| 算例 | 节点 / 四面体 | 操作范围 | 初始总体积 | 变形后总体积 | 变形后最小 scaled J | 负方向 / 退化 |
| --- | --- | --- | ---: | ---: | ---: | ---: |
| 直管 | 289 / 768 | 0 < Z < 6 | 18.3688 | 12.8781 | 0.17793 | 0 / 0 |
| 分叉管 | 2359 / 10368 | 0 < Z < 3，左支 | 13.77354 | 13.05955 | 0.053628 | 0 / 0 |

- 直管中间截面由 16 个有序边界点构成。按多边形面积公式核对，半径缩小 25% 后，面积为原始面积的 56.25%，比值误差小于 10⁻¹²。端面逐点不变。
- 分叉管的左、右支各有 539 个区间内节点。左支编辑后导出再读入，主干、右支和端面坐标逐点一致，全局 ID 和连接表一致。
- 在已收窄的直管上尝试 100% 收窄，检测到退化后保留之前的有效坐标和连接表。手动控制笼测试将质量下限设为 1，从同一个控制点拖动，验证拒绝后没有新增撤销记录。下限恢复为 0 后再次拖动可以提交、撤销。

### 核心算法基准

Intel Core i5-13500，Release x64。每档按目标节点数调整直管长度，轴向步长固定为 0.375，横截面与直管样例一致。仅收窄中间四分之一长度，半径最大缩小 25%。每个规模独立启动进程，预热一次，取连续 11 次预览的中位数。表中范围来自两次独立运行。

| 节点 | 四面体 | 移动节点 | 绑定 ms | 预览 ms | 提交前质量校验 ms | 峰值工作集 MiB |
| ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| 100,011 | 282,336 | 23,536 | 1.87–2.45 | 0.053–0.056 | 6.45–7.69 | 22.2 |
| 999,991 | 2,823,456 | 235,280 | 18.10–29.37 | 0.53–0.76 | 65.59–72.59 | 182 |
| 4,999,989 | 14,117,568 | 1,176,464 | 112.45–125.69 | 4.84–6.97 | 330.58–336.59 | 888 |

三档的最大固定点偏移、负方向和退化单元数均为 0。最小 scaled J 均为 0.177927，低于 0.3 的单元数依次为 188,224、1,882,304、9,411,712。

预览只计已绑定节点的坐标更新。质量校验单独计时。数据不含 VTK 渲染、文件读写、撤销记录、整网格质量统计或桌面端提交耗时，不能推算完整界面帧率。此算例只增加轴向层数，尚未覆盖复杂分支或真实影像网格。

#### 复现

```powershell
cmake -S . -B build/core -G "Visual Studio 18 2026" -A x64 -DBIOVASCULAR_BUILD_DESKTOP=OFF -DBIOVASCULAR_BUILD_BENCHMARK=ON
cmake --build build/core --config Release
ctest --test-dir build/core -C Release --output-on-failure
foreach ($n in 100000,1000000,5000000) {
    & ./build/core/Release/TubeBenchmark.exe $n
}
```

桌面测试按 [构建说明](../README.md#构建与测试) 启用 BIOVASCULAR_TEST_DESKTOP。此次完整回归使用进程级 `_LINK_=/INCREMENTAL:NO`，避免本机 VS2026 在静态库增添源文件后偶发的 LNK1235。未改变系统设置。

### 适用边界

原型仅验证合成网格与小型文件往返。VTU 导出仅保存几何、连接和 ID。收窄轴平行于 Z，未跟随中心线。质量保护只检查单元退化、方向和指定下限，不能排除远距离自交。没有临床验证。
