<?xml version="1.0" encoding="utf-8"?>
<!DOCTYPE TS>
<TS version="2.1" language="zh_CN">
<context>
    <name>CenterlineEditor</name>
    <message><source>Centerline vessel</source><translation>中心线血管</translation></message>
    <message><source>Centerline points (x, y, z in mm), one point per line</source><translation>中心线控制点（x、y、z，单位 mm），每行一个点</translation></message>
    <message><source>Lesions (center %, full width %, radius change %, optional angle in degrees), one per line. Positive change dilates the lumen.</source><translation>每行一处病变，依次填写中心位置 %、全宽 %、半径变化 %，偏心角度（°）可选。正值扩大管腔。</translation></message>
    <message><source>Solve steady Stokes flow</source><translation>求解稳态 Stokes 血流</translation></message>
    <message><source>Scan lesion line</source><translation>扫描病变行号</translation></message>
    <message><source>Radius change multipliers</source><translation>半径变化倍数</translation></message>
    <message><source>Pressure drop (mmHg)</source><translation>压差 (mmHg)</translation></message>
    <message><source>Create vessel</source><translation>创建血管</translation></message>
    <message><source>Run scan</source><translation>运行扫描</translation></message>
    <message><source>Scanning vessel geometry</source><translation>正在扫描血管几何</translation></message>
    <message><source>Cancel</source><translation>取消</translation></message>
    <message><source>Vessel scan results</source><translation>血管扫描结果</translation></message>
    <message><source>Multiplier</source><translation>倍数</translation></message>
    <message><source>Radius change (%)</source><translation>半径变化 (%)</translation></message>
    <message><source>Min area (mm²)</source><translation>最小面积 (mm²)</translation></message>
    <message><source>Max area (mm²)</source><translation>最大面积 (mm²)</translation></message>
    <message><source>Volume (mm³)</source><translation>体积 (mm³)</translation></message>
    <message><source>Min scaled J</source><translation>最小缩放 J</translation></message>
    <message><source>Flow (mL/min)</source><translation>流量 (mL/min)</translation></message>
    <message><source>Status</source><translation>状态</translation></message>
    <message><source>OK</source><translation>成功</translation></message>
    <message><source>Export CSV</source><translation>导出 CSV</translation></message>
    <message><source>Export vessel scan</source><translation>导出血管扫描结果</translation></message>
</context>
<context>
    <name>MagneticScan</name>
    <message>
        <location filename="../app/MagneticScan.cpp" line="+70"/>
        <source>Magnetic scan - current geometry</source>
        <translation>磁场扫描 · 当前几何</translation>
    </message>
    <message>
        <location line="+13"/>
        <source>Flow (mL/min)</source>
        <translation>流量 (mL/min)</translation>
    </message>
    <message>
        <location line="+0"/>
        <source>Flow change (%)</source>
        <translation>流量变化 (%)</translation>
    </message>
    <message>
        <location line="+0"/>
        <source>Peak u (mm)</source>
        <translation>位移峰值 (mm)</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Peak stress (kPa)</source>
        <translation>应力峰值 (kPa)</translation>
    </message>
    <message>
        <location line="+0"/>
        <source>Span (uV)</source>
        <translation>电势极差 (μV)</translation>
    </message>
    <message>
        <location line="+0"/>
        <source>Power (W)</source>
        <translation>焦耳功率 (W)</translation>
    </message>
    <message>
        <location line="+0"/>
        <source>Wall residual</source>
        <translation>管壁残差</translation>
    </message>
    <message>
        <location line="+0"/>
        <source>Force residual</source>
        <translation>电磁力残差</translation>
    </message>
    <message>
        <location line="+20"/>
        <source>Relative to 0 T. A dash indicates zero baseline flow. Small differences may be numerical.</source>
        <translation>流量变化以 0 T 为基准。基准流量为零时显示短横线。微小差异可能来自数值误差。</translation>
    </message>
    <message>
        <location line="+1"/>
        <location line="+41"/>
        <location line="+2"/>
        <source>Export CSV</source>
        <translation>导出 CSV</translation>
    </message>
    <message>
        <location line="+0"/>
        <source>Cannot save CSV.</source>
        <translation>无法保存 CSV 文件。</translation>
    </message>
</context>
<context>
    <name>MainWindow</name>
    <message><source>Thin volume mesh</source><translation>薄体网格</translation></message>
    <message><source>Open a triangle STL or VTP surface first</source><translation>请先打开 STL 或 VTP 三角面文件</translation></message>
    <message>
        <location filename="../app/MainWindow.cpp" line="+179"/>
        <source>Mesh edges</source>
        <translation>网格线</translation>
    </message>
    <message>
        <location line="+6"/>
        <location line="+6"/>
        <source>Mesh quality</source>
        <translation>网格质量</translation>
    </message>
    <message>
        <location line="-54"/>
        <location line="+6"/>
        <location line="+48"/>
        <source>Parameters</source>
        <translation>参数面板</translation>
    </message>
    <message>
        <location line="-34"/>
        <source>Mesh</source>
        <translation>网格</translation>
    </message>
    <message>
        <location line="-51"/>
        <source>Open...</source>
        <translation>打开...</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Export VTU...</source>
        <translation>导出 VTU...</translation>
    </message>
    <message>
        <location line="+2"/>
        <source>Undo</source>
        <translation>撤销</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Redo</source>
        <translation>重做</translation>
    </message>
    <message>
        <location line="+8"/>
        <source>Reset view</source>
        <translation>重置视图</translation>
    </message>
    <message>
        <location line="+5"/>
        <source>Tetrahedral mesh</source>
        <translation>四面体网格</translation>
    </message>
    <message>
        <location filename="../app/SolidPages.cpp" line="+81"/>
        <source>Wall thickness</source>
        <translation>壁厚</translation>
    </message>
    <message>
        <location filename="../app/MainWindow.cpp" line="+96"/>
        <source>Show scaled J below</source>
        <translation>筛选缩放雅可比低于</translation>
    </message>
    <message>
        <location line="+6"/>
        <source>ID</source>
        <translation>编号</translation>
    </message>
    <message>
        <location line="+0"/>
        <source>Scaled J</source>
        <translation>缩放雅可比</translation>
    </message>
    <message>
        <location line="+0"/>
        <source>Volume</source>
        <translation>体积</translation>
    </message>
    <message>
        <location line="+0"/>
        <source>Edge ratio</source>
        <translation>边长比</translation>
    </message>
    <message>
        <location line="+40"/>
        <source>Synthetic tube</source>
        <translation>合成直管</translation>
    </message>
    <message>
        <location line="-101"/>
        <source>Solid straight tube</source>
        <translation>实心直管</translation>
    </message>
    <message>
        <location line="+0"/>
        <source>Solid bifurcation</source>
        <translation>实心分叉管</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Create geometry</source>
        <translation>几何创建</translation>
    </message>
    <message>
        <location line="+2"/>
        <source>Create model</source>
        <translation>创建模型</translation>
    </message>
    <message>
        <location line="+134"/>
        <source>Synthetic bifurcation</source>
        <translation>合成分叉管</translation>
    </message>
    <message>
        <location line="+10"/>
        <location line="+11"/>
        <source>Open mesh</source>
        <translation>打开网格</translation>
    </message>
    <message>
        <location line="-11"/>
        <source>Meshes (*.vtu *.vtp *.stl)</source>
        <translation>网格文件 (*.vtu *.vtp *.stl)</translation>
    </message>
    <message>
        <location line="+47"/>
        <source>%1 nodes   |   %2 cells   |   %3</source>
        <translation>%1 个节点   |   %2 个单元   |   %3</translation>
    </message>
    <message>
        <location line="+2"/>
        <source>Surface</source>
        <translation>表面网格</translation>
    </message>
    <message>
        <location line="+0"/>
        <source>Tetrahedra</source>
        <translation>四面体网格</translation>
    </message>
    <message>
        <location line="+49"/>
        <source>&lt;b&gt;Min scaled J &amp;nbsp; %1&lt;/b&gt;&lt;br&gt;&lt;font color=&apos;#d54545&apos;&gt;Negative %2&lt;/font&gt; &amp;nbsp; &lt;font color=&apos;#9762cc&apos;&gt;Degenerate %3&lt;/font&gt;&lt;br&gt;Volume &amp;nbsp; %4 &amp;nbsp; (original %5)</source>
        <translation>&lt;b&gt;最小缩放雅可比 &amp;nbsp; %1&lt;/b&gt;&lt;br&gt;&lt;font color=&apos;#d54545&apos;&gt;负值单元 %2&lt;/font&gt; &amp;nbsp; &lt;font color=&apos;#9762cc&apos;&gt;退化单元 %3&lt;/font&gt;&lt;br&gt;体积 &amp;nbsp; %4 &amp;nbsp;（初始值 %5）</translation>
    </message>
    <message>
        <location line="+16"/>
        <source>%1 matched    |    Worst %2 shown</source>
        <translation>共 %1 个单元符合条件，显示质量最差的 %2 个</translation>
    </message>
    <message>
        <location filename="../app/SolidPages.cpp" line="+310"/>
        <location line="+29"/>
        <source>Wall %1</source>
        <translation>管壁：%1</translation>
    </message>
    <message>
        <location filename="../app/MainWindow.cpp" line="+104"/>
        <source>Unsaved geometry</source>
        <translation>几何修改尚未保存</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Export the edited geometry and IDs before continuing?</source>
        <translation>是否在继续前导出修改后的几何和编号？</translation>
    </message>
    <message>
        <location line="+15"/>
        <source>Export geometry and IDs only</source>
        <translation>仅导出几何和编号</translation>
    </message>
    <message>
        <location line="+5"/>
        <location line="+15"/>
        <location line="+8"/>
        <source>Export</source>
        <translation>导出</translation>
    </message>
    <message>
        <location line="-23"/>
        <source>Choose a file ending in .vtu</source>
        <translation>请选择扩展名为 .vtu 的文件</translation>
    </message>
    <message>
        <location line="+15"/>
        <source>Could not encode mesh</source>
        <translation>无法对网格进行编码</translation>
    </message>
    <message>
        <location line="+12"/>
        <source>Exported geometry and IDs to %1</source>
        <translation>几何和编号已导出到 %1</translation>
    </message>
</context>
<context>
    <name>ThinDialog</name>
    <message><source>Thin volume mesh</source><translation>薄体网格</translation></message>
    <message><source>Shift + click toggles a triangle. Open surfaces follow the first selected normal.</source><translation>Shift + 单击切换选中状态。
开放面方向由首个选中面决定。</translation></message>
    <message><source>Select all</source><translation>全选</translation></message>
    <message><source>Clear selection</source><translation>清空选择</translation></message>
    <message><source>Outward</source><translation>向外</translation></message>
    <message><source>Inward</source><translation>向内</translation></message>
    <message><source>Both sides</source><translation>双向</translation></message>
    <message><source>Uniform</source><translation>均匀</translation></message>
    <message><source>Linear along Z</source><translation>沿 Z 线性变化</translation></message>
    <message><source>VTP Thickness</source><translation>VTP 厚度场</translation></message>
    <message><source>Extrusion</source><translation>拉伸方向</translation></message>
    <message><source>Thickness mode</source><translation>厚度模式</translation></message>
    <message><source>Thickness / Z min</source><translation>厚度 / Z 下端</translation></message>
    <message><source>Thickness at Z max</source><translation>Z 上端厚度</translation></message>
    <message><source>Inside out</source><translation>由内向外</translation></message>
    <message><source>Outside in</source><translation>由外向内</translation></message>
    <message><source>Off</source><translation>关闭</translation></message>
    <message><source>Layers</source><translation>壁厚层数</translation></message>
    <message><source>Growth</source><translation>层厚增长率</translation></message>
    <message><source>Growth direction</source><translation>增长方向</translation></message>
    <message><source>Normal smoothing</source><translation>法向平滑次数</translation></message>
    <message><source>Limit / min edge</source><translation>限厚 / 最短边</translation></message>
    <message><source>Source</source><translation>返回选面</translation></message>
    <message><source>Preview</source><translation>预览</translation></message>
    <message><source>Cancel</source><translation>取消</translation></message>
    <message><source>Generate</source><translation>生成网格</translation></message>
    <message><source>Selected %1 / %2</source><translation>已选择 %1 / %2 个面</translation></message>
    <message><source>Select at least one triangle.</source><translation>请至少选择一个三角面。</translation></message>
    <message><source>%1 Tet4
Min J %2
Max edge ratio %3
Thickness %4 – %5 mm
Limited nodes %6</source><translation>%1 个四面体
最小缩放雅可比 %2
最大边长比 %3
厚度 %4 – %5 mm
限厚节点 %6</translation></message>
</context>
<context>
    <name>MeshError</name>
    <message><source>Invalid thin volume parameters</source><translation>薄体网格参数无效</translation></message>
    <message><source>Expected point scalar Thickness</source><translation>需要 VTP 节点标量 Thickness</translation></message>
    <message><source>Select triangle cells only</source><translation>请选择三角面，其他面请先三角化</translation></message>
    <message><source>Duplicate or degenerate triangle</source><translation>存在重复或退化的三角面</translation></message>
    <message><source>Non-manifold surface</source><translation>选面存在非流形连接</translation></message>
    <message><source>Non-orientable surface</source><translation>无法统一选面法向</translation></message>
    <message><source>No Z extent in selection</source><translation>所选面没有 Z 方向跨度</translation></message>
    <message><source>Invalid local thickness</source><translation>局部厚度必须为有限正数</translation></message>
    <message><source>Folded wall layer</source><translation>分层发生翻转或退化，请减小厚度或调整平滑次数</translation></message>
    <message><source>Overlapping wall elements</source><translation>管壁单元相互穿透，请减小厚度或设置局部限厚</translation></message>
    <message><source>1D artery requires a matching RCR outlet</source><translation>请先启用对应出口的 RCR</translation></message>
    <message><source>Invalid 1D artery</source><translation>1D 管段参数无效</translation></message>
    <message><source>Invalid 1D coefficients</source><translation>1D 管段系数无效</translation></message>
    <message><source>Invalid or incomplete pulse project</source><translation>脉动工程数据无效或不完整</translation></message>
    <message><source>Unsupported pulse project version</source><translation>不支持该脉动工程版本</translation></message>
    <message><source>Invalid batch settings or temporary directory</source><translation>批处理设置或临时目录无效</translation></message>
    <message><source>Pulse worker failed</source><translation>脉动求解进程失败</translation></message>
    <message><source>Cancelled</source><translation>已取消</translation></message>
    <message><source>Project scenario limit reached</source><translation>工程最多支持 1024 个方案</translation></message>
    <message><source>Invalid unloaded wall element</source><translation>无载管壁构形中存在无效单元</translation></message>
    <message><source>Invalid deformation in hyperelastic wall</source><translation>超弹性管壁变形无效</translation></message>
    <message><source>Hyperelastic wall tangent is singular</source><translation>超弹性管壁切线矩阵奇异</translation></message>
    <message><source>Hyperelastic wall did not converge; residual / tolerance: %1</source><translation>超弹性管壁未收敛，残差与容差之比为 %1</translation></message>
    <message><source>Invalid hyperelastic wall material or reference pressure</source><translation>超弹性壁材料或参考压力无效</translation></message>
    <message><source>Hyperelastic wall needs a loaded lumen and fixed and free nodes</source><translation>超弹性管壁需要受载内壁，以及固定和自由节点</translation></message>
    <message><source>Wall prestress initialization did not converge</source><translation>血管壁预应力初始化未收敛</translation></message>
    <message><source>Invalid hyperelastic wall load</source><translation>超弹性管壁载荷无效</translation></message>
    <message><source>Expected 2 to 128 centerline points and positive radius and thickness</source><translation>需要 2 至 128 个中心线点，且半径和壁厚均为正值</translation></message>
    <message><source>Consecutive centerline points must be distinct and finite</source><translation>相邻中心线点必须互异且坐标有限</translation></message>
    <message><source>Centerline contains an unresolved turn</source><translation>中心线存在无法离散的弯折</translation></message>
    <message><source>Invalid lesion interval, radius change or angle</source><translation>病变区间、半径变化或偏心角无效</translation></message>
    <message><source>Undefined centerline tangent</source><translation>中心线在截面处没有明确切向</translation></message>
    <message><source>Centerline turns more than 90 degrees between sections</source><translation>中心线在相邻截面之间的转角超过 90°</translation></message>
    <message><source>Overlapping lesions close the lumen</source><translation>重叠病变使管腔闭合</translation></message>
    <message><source>Centerline or lesion parameters invert or degenerate a tetrahedron</source><translation>中心线或病变参数导致四面体翻转或退化</translation></message>
    <message><source>Expected finite numeric values</source><translation>请输入有限数值</translation></message>
    <message><source>Expected x, y, z on each centerline line</source><translation>每行中心线点需填写 x、y、z 三个坐标</translation></message>
    <message><source>Expected center, width, radius change and optional angle on each lesion line</source><translation>每行病变需填写中心、全宽和半径变化，偏心角可选</translation></message>
    <message><source>Select an existing lesion for the scan</source><translation>请选择已有病变进行扫描</translation></message>
    <message><source>Scan multipliers must be nonnegative</source><translation>扫描倍数必须为非负数</translation></message>
    <message><source>Enter 1 to 24 scan multipliers</source><translation>请输入 1 至 24 个扫描倍数</translation></message>
    <message><source>Invalid Carreau-Yasuda parameters</source><translation>请检查 Carreau-Yasuda 参数。零剪切黏度应不低于高剪切极限黏度。</translation></message>
    <message><source>Dynamic coupling requires a solid wall and valid parameters</source><translation>动态耦合需要实体管壁和有效的管壁参数。</translation></message>
    <message><source>Invalid wall displacement</source><translation>管壁位移无效。</translation></message>
    <message><source>Dynamic wall did not converge at step %1</source><translation>第 %1 步管壁迭代未收敛。</translation></message>
    <message><source>Incomplete vessel tags</source><translation>VTU 须同时包含整数 RegionId 和四分量 FaceTags，每个四面体一行。</translation></message>
    <message><source>Invalid vessel region</source><translation>区域标记须为 1（流体）或 2（管壁）。</translation></message>
    <message><source>Invalid vessel interface or interior face</source><translation>内面或流固界面不匹配，请检查两侧标记和邻接单元。</translation></message>
    <message><source>Invalid vessel boundary</source><translation>外表面标记与所在区域不符。</translation></message>
    <message><source>Missing vessel boundary</source><translation>缺少入口、出口、壁面、固定端或流固界面。</translation></message>
    <message><source>Vessel port has no free velocity node</source><translation>端口缺少自由速度节点，请加密端口网格。</translation></message>
    <message><source>Missing vessel region</source><translation>缺少所需的血管区域。</translation></message>
    <message><source>Invalid outlet pressure</source><translation>请输入有效的出口压力。</translation></message>
    <message><source>Wrong waveform CSV header</source><translation>CSV 表头应为 time_s,pressure_mmHg 或 time_s,flow_ml_min，请核对入口类型。</translation></message>
    <message><source>Cannot open waveform CSV</source><translation>无法打开波形 CSV 文件。</translation></message>
    <message><source>Invalid waveform samples</source><translation>请检查波形数据，时间须严格递增，每行两列数值。</translation></message>
    <message><source>Invalid pulse boundary</source><translation>请检查脉动边界与出口数量。</translation></message>
    <message><source>Expected a closed waveform starting at zero seconds</source><translation>波形须从 0 秒开始，首尾值相同，至少两个采样点。</translation></message>
    <message><source>Invalid Windkessel parameters</source><translation>RCR 需满足 R1 ≥ 0、R2 &gt; 0、C &gt; 0。</translation></message>
    <message><source>Inlet flow constraint failed</source><translation>求解入口流量约束失败。</translation></message>
    <message>
        <location filename="../app/Translation.cpp" line="+47"/>
        <source>Solve cancelled</source>
        <translation>计算已取消。</translation>
    </message>
    <message>
        <location line="-2"/>
        <source>Invalid electromagnetic inputs</source>
        <translation>电导率或电磁场输入无效。</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Electric potential solve did not converge</source>
        <translation>电势求解未收敛。</translation>
    </message>
    <message>
        <location line="-4"/>
        <source>Wall iteration did not converge</source>
        <translation>管壁迭代未收敛，请检查材料参数及压力。</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Navier-Stokes linear solve did not converge</source>
        <translation>Navier-Stokes 线性求解未收敛，请检查压差及黏度。</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Picard iteration did not converge</source>
        <translation>Picard 迭代未收敛，请检查压差、密度及黏度。</translation>
    </message>
    <message>
        <location line="-10"/>
        <source>Inverted lumen element</source>
        <translation>管腔网格出现翻转或退化，请减小变形。</translation>
    </message>
    <message>
        <location line="+3"/>
        <source>Stokes solve did not converge</source>
        <translation>Stokes 流体求解未收敛</translation>
    </message>
    <message>
        <location line="+2"/>
        <source>Invalid flow parameters</source>
        <translation>流体参数无效</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Expected a generated hollow tube</source>
        <translation>需要使用程序生成的空心管</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Invalid wall pressure field</source>
        <translation>内壁压力场无效</translation>
    </message>
    <message>
        <location line="-15"/>
        <source>Below quality limit at cell %1</source>
        <translation>单元 %1 的质量低于下限</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Clamp one end of the tube</source>
        <translation>请固定管道的一端</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Could not read a nonempty mesh</source>
        <translation>未能读取有效网格，文件可能为空</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Degenerate cell %1</source>
        <translation>单元 %1 已退化</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Duplicate cell ID %1</source>
        <translation>单元编号 %1 重复</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Duplicate connectivity in cell %1</source>
        <translation>单元 %1 的连接关系重复</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Duplicate node ID %1</source>
        <translation>节点编号 %1 重复</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Elasticity solve did not converge</source>
        <translation>弹性力学求解未收敛</translation>
    </message>
    <message>
        <location line="+2"/>
        <source>Invalid branch boundary tags</source>
        <translation>分叉管边界标记无效</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Incomplete lumen interface</source>
        <translation>管腔与管壁的交界面不完整</translation>
    </message>
    <message>
        <location line="+12"/>
        <source>Empty tetrahedral mesh</source>
        <translation>四面体网格为空</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Expected a VTU, VTP or STL file</source>
        <translation>请选择 VTU、VTP 或 STL 文件</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Expected a linear tetrahedron at cell %1</source>
        <translation>单元 %1 应为线性四面体</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Expected a positive bore radius and nonnegative pressure</source>
        <translation>内半径必须大于零，内压不能为负</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Expected degree &gt;= 0 and u in [0, 1]</source>
        <translation>次数应为非负数，u 应在 [0, 1] 范围内</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Expected one integer ID per node and cell</source>
        <translation>每个节点和单元均应有一个整数编号</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Expected positive finite radius and wall thickness</source>
        <translation>内半径和壁厚必须为有限正数</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>ID count does not match mesh size</source>
        <translation>编号数量与网格规模不匹配</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Invalid connectivity at cell index %1</source>
        <translation>索引为 %1 的单元连接关系无效</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Invalid deformation size or quality limit</source>
        <translation>变形数据长度或质量下限无效</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Invalid material or traction</source>
        <translation>材料参数或面力无效</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Invalid node index in cell %1</source>
        <translation>单元 %1 中的节点索引无效</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Invalid radius reduction</source>
        <translation>半径缩小比例无效</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Invalid section coordinates</source>
        <translation>截面坐标无效</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Invalid tetrahedron %1</source>
        <translation>四面体单元 %1 无效</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Mesh exceeds MFEM index range</source>
        <translation>网格规模超出 MFEM 索引范围</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>No movable nodes in this interval</source>
        <translation>此区间内没有可移动节点</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Non-finite coordinates</source>
        <translation>坐标中存在非有限值</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Non-finite coordinates at node %1</source>
        <translation>节点 %1 的坐标中存在非有限值</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Non-finite point at index %1</source>
        <translation>索引为 %1 的点坐标中存在非有限值</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Orientation change at cell %1</source>
        <translation>单元 %1 发生翻转</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Repeated node in cell %1</source>
        <translation>单元 %1 中存在重复节点</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Tube boundary groups do not match the requested geometry</source>
        <translation>管道边界分组与指定的几何不匹配</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Tube topology changed since creation</source>
        <translation>管道拓扑已改变，无法与初始网格对应</translation>
    </message>
    <message>
        <location line="-33"/>
        <source>Invalid pulse settings</source>
        <translation>脉动参数无效。每周期至少 4 步，总步数最多 10000，最多保存 120 帧。请调整步长或保存间隔。</translation>
    </message>
</context>
<context>
    <name>MorphPage</name>
    <message>
        <location filename="../app/MorphPage.cpp" line="+39"/>
        <source>Morph</source>
        <translation>变形</translation>
    </message>
    <message>
        <location line="+11"/>
        <source>Edit cage</source>
        <translation>编辑控制笼</translation>
    </message>
    <message>
        <location line="+4"/>
        <source>&lt;b&gt;Local narrowing along Z&lt;/b&gt;</source>
        <translation>&lt;b&gt;沿 Z 轴局部收窄&lt;/b&gt;</translation>
    </message>
    <message>
        <location line="+17"/>
        <source>Find regions</source>
        <translation>查找连通区域</translation>
    </message>
    <message>
        <location line="+12"/>
        <source>Start Z</source>
        <translation>起始 Z</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>End Z</source>
        <translation>终止 Z</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Use full Z range</source>
        <translation>恢复全长（全部区域）</translation>
    </message>
    <message>
        <location line="+6"/>
        <source>Radius reduction</source>
        <translation>半径缩小比例</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Minimum |scaled J|</source>
        <translation>缩放雅可比绝对值下限</translation>
    </message>
    <message>
        <location line="+2"/>
        <source>Apply narrowing</source>
        <translation>应用收窄</translation>
    </message>
    <message>
        <location line="+13"/>
        <source>Control displacement</source>
        <translation>控制点位移</translation>
    </message>
    <message>
        <location line="+4"/>
        <source>Middle plane</source>
        <translation>整个中间控制面</translation>
    </message>
    <message>
        <location line="+2"/>
        <source>Point %1 (%2)</source>
        <translation>控制点 %1 (%2)</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Move</source>
        <translation>移动对象</translation>
    </message>
    <message>
        <location line="+15"/>
        <source>Unchecked axes stay fixed during drag and move.</source>
        <translation>拖动和精确移动时，未勾选的轴保持固定。</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Apply displacement</source>
        <translation>应用位移</translation>
    </message>
    <message>
        <location line="+58"/>
        <source>All nodes in interval</source>
        <translation>区间内全部节点</translation>
    </message>
    <message>
        <location line="+12"/>
        <source>%1: X=%2 (%3)</source>
        <translation>区域 %1：X 均值 %2（%3 个节点）</translation>
    </message>
    <message>
        <location line="+3"/>
        <source>Found %1 connected regions in the open Z interval</source>
        <translation>在 Z 开区间内找到 %1 个连通区域</translation>
    </message>
    <message>
        <location line="+28"/>
        <source>Change rejected</source>
        <translation>未能应用修改</translation>
    </message>
    <message>
        <location line="+12"/>
        <source>N/A</source>
        <translation>不适用</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Area at Z=%1 (units^2)
%2 -&gt; %3  (%4)</source>
        <translation>Z=%1 处的截面积（平方单位）
%2 → %3（%4）</translation>
    </message>
    <message>
        <location line="+17"/>
        <source>Choose a Z interval containing movable nodes</source>
        <translation>请选择包含可移动节点的 Z 区间</translation>
    </message>
    <message>
        <location line="+7"/>
        <source>Drag a white control. Release to check quality and commit.</source>
        <translation>拖动白色控制点，松开后检查网格质量并提交修改。</translation>
    </message>
    <message>
        <location line="+60"/>
        <source>Rejected: %1</source>
        <translation>修改已撤回：%1</translation>
    </message>
</context>
<context>
    <name>QualityHistogram</name>
    <message>
        <location filename="../app/QualityHistogram.cpp" line="+26"/>
        <source>Positive scaled J    |    Tick = original</source>
        <translation>缩放雅可比正值分布    |    竖线表示初始值</translation>
    </message>
</context>
<context>
    <name>SolidPages</name>
    <message><source>Invalid wall layers. Check thickness and growth.</source><translation>管壁分层出现退化或翻转，请检查壁厚和增长率。</translation></message>
    <message><source>Wall layers</source><translation>壁厚层数</translation></message>
    <message><source>Growth factor</source><translation>层厚增长率</translation></message>
    <message><source>Growth direction</source><translation>增长方向</translation></message>
    <message><source>Inside out</source><translation>由内向外</translation></message>
    <message><source>Outside in</source><translation>由外向内</translation></message>
    <message><source>1D outlets (enable RCR first)</source><translation>1D 出口（先启用对应 RCR）</translation></message>
    <message><source>
1D %1: %2 mmHg, %3 mL/min</source><translation>
1D 末端 %1：%2 mmHg，%3 mL/min</translation></message>
    <message><source>Pulse project</source><translation>脉动工程</translation></message>
    <message><source>Scenario</source><translation>方案</translation></message>
    <message><source>Nodes</source><translation>节点数</translation></message>
    <message><source>Outlet pressure (mmHg) / error</source><translation>出口压力 (mmHg) / 错误</translation></message>
    <message><source>Concurrent workers</source><translation>并行进程数</translation></message>
    <message><source>Open project</source><translation>打开工程</translation></message>
    <message><source>Save as</source><translation>另存为</translation></message>
    <message><source>Add current</source><translation>添加当前方案</translation></message>
    <message><source>Copy and edit viscosity</source><translation>复制并调整黏度</translation></message>
    <message><source>Rename</source><translation>重命名</translation></message>
    <message><source>Remove</source><translation>删除方案</translation></message>
    <message><source>Run all</source><translation>全部计算</translation></message>
    <message><source>Discard unsaved scenarios?</source><translation>放弃未保存的方案和结果？</translation></message>
    <message><source>Scenario %1</source><translation>方案 %1</translation></message>
    <message><source> (copy)</source><translation>（副本）</translation></message>
    <message><source>Completed %1 / %2</source><translation>已完成 %1 / %2</translation></message>
    <message><source>Linear elastic</source><translation>线弹性</translation></message>
    <message><source>Neo-Hookean</source><translation>Neo-Hookean 超弹性</translation></message>
    <message><source>Wall material</source><translation>管壁材料</translation></message>
    <message><source>Wall reference pressure</source><translation>血管壁参考压力</translation></message>
    <message><source>Centerline vessel</source><translation>中心线血管</translation></message>
    <message><source>Centerline vessel...</source><translation>中心线血管…</translation></message>
    <message><source>Centerline %1 mm   Minimum lumen area %2 mm²</source><translation>中心线长 %1 mm   管腔最小面积 %2 mm²</translation></message>
    <message><source>Step %1, wall iteration %2, residual %3</source><translation>时间步 %1，管壁迭代 %2，残差 %3</translation></message>
    <message><source>Dynamic wall</source><translation>动态管壁</translation></message>
    <message><source>Zero shear (Pa s)</source><translation>零剪切黏度 (Pa·s)</translation></message>
    <message><source>Time constant (s)</source><translation>时间常数 (s)</translation></message>
    <message><source>Wall density (kg/m3)</source><translation>壁密度 (kg/m³)</translation></message>
    <message><source>High-shear viscosity</source><translation>高剪切极限黏度</translation></message>
    <message><source>Shear rate (1/s)</source><translation>剪切率 (1/s)</translation></message>
    <message><source>Apparent viscosity (Pa s)</source><translation>表观黏度 (Pa·s)</translation></message>
    <message><source>Wall displacement (mm)</source><translation>管壁位移 (mm)</translation></message>
    <message><source>Moving mesh and elastic wall, initially at rest.</source><translation>动网格与弹性管壁，初始静止。</translation></message>
    <message><source>
Wall %1 mm, iterations %2, residual %3</source><translation>
管壁峰值位移 %1 mm，迭代 %2 次，残差 %3</translation></message>
    <message>
        <source>Import SimVascular</source>
        <translation>导入 SimVascular</translation>
    </message>
    <message>
        <source>Case flow (case.json)</source>
        <translation>算例入口流量 (case.json)</translation>
    </message>
    <message><source>Outlet ID / pressure (mmHg), R1 and R2 (mmHg s/mL), C (mL/mmHg)</source><translation>行号为出口标签。压力单位 mmHg，启用 RCR 时为参考压力。R1、R2 单位 mmHg·s/mL，C 单位 mL/mmHg。</translation></message>
    <message><source>Set pressure in mmHg for each outlet ID. Geometry in mm.</source><translation>按出口标签填写压力（mmHg），几何单位为 mm。</translation></message>
    <message><source>Rigid Stokes</source><translation>刚壁稳态流（Stokes）</translation></message>
    <message><source>Rigid Navier-Stokes</source><translation>刚壁稳态流（Navier-Stokes）</translation></message>
    <message><source>Flow speed (cut)</source><translation>流速（网格剖切）</translation></message>
    <message><source>Outlet %1</source><translation>出口 %1</translation></message>
    <message><source>Inlet flow (mL/min) %1</source><translation>入口流量 (mL/min) %1</translation></message>
    <message><source>
Outlet %1 (mL/min) %2</source><translation>
出口 %1 流量 (mL/min) %2</translation></message>
    <message><source>
Flow %1%   Pressure %2%</source><translation>
流量误差 %1%　压差误差 %2%</translation></message>
    <message><source>Sine pressure</source><translation>正弦压力</translation></message>
    <message><source>CSV pressure (mmHg)</source><translation>CSV 压力 (mmHg)</translation></message>
    <message><source>CSV flow (mL/min)</source><translation>CSV 流量 (mL/min)</translation></message>
    <message><source>Open CSV</source><translation>打开 CSV</translation></message>
    <message><source>RCR outlet 1 (single / left)</source><translation>出口 1 RCR（单出口或左支）</translation></message>
    <message><source>RCR outlet 2 (right)</source><translation>出口 2 RCR（右支）</translation></message>
    <message><source>Export failed</source><translation>导出失败</translation></message>
    <message><source>Inlet</source><translation>入口</translation></message>
    <message><source>Outlet 1</source><translation>出口 1</translation></message>
    <message><source>Outlet 2</source><translation>出口 2</translation></message>
    <message><source>Export sections and wall indices (CSV)</source><translation>导出截面与壁面指标 (CSV)</translation></message>
    <message><source>Left reference pressure</source><translation>左支参考压力</translation></message>
    <message><source>Reference pressure</source><translation>参考压力</translation></message>
    <message><source>Right reference pressure</source><translation>右支参考压力</translation></message>
    <message><source>Rigid wall, initially at rest. With RCR, outlet pressure is the distal reference.</source><translation>刚壁，初始静止。启用 RCR 时，出口压力为远端参考压力。</translation></message>
    <message><source>One cycle only, periodicity unknown</source><translation>仅一个周期，无法判断周期收敛</translation></message>
    <message><source>Port cycles converged</source><translation>端口周期已收敛</translation></message>
    <message><source>Port cycles not converged</source><translation>端口周期未收敛</translation></message>
    <message><source>
Last cycle indices: TAWSS, OSI, RRT</source><translation>
末周期指标 TAWSS、OSI、RRT</translation></message>
    <message><source>
%1: %2 mm², %3 mmHg</source><translation>
%1　%2 mm²，%3 mmHg</translation></message>
    <message>
        <location filename="../app/SolidPages.cpp" line="-363"/>
        <source>Straight</source>
        <translation>等径直管</translation>
    </message>
    <message>
        <location line="+0"/>
        <source>Tapered</source>
        <translation>渐细血管</translation>
    </message>
    <message>
        <location line="+0"/>
        <source>Focal stenosis</source>
        <translation>局部狭窄</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Fusiform dilation</source>
        <translation>梭形扩张</translation>
    </message>
    <message>
        <location line="+0"/>
        <source>Curved</source>
        <translation>弯曲血管</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Vessel profile</source>
        <translation>血管形态</translation>
    </message>
    <message>
        <location line="+75"/>
        <source>Magnetohydrodynamics and wall elasticity</source>
        <translation>电磁流固三场耦合</translation>
    </message>
    <message>
        <location line="+48"/>
        <source>Right outlet pressure</source>
        <translation>右出口压力</translation>
    </message>
    <message>
        <location line="+73"/>
        <source>Scan (T)</source>
        <translation>扫描强度 (T)</translation>
    </message>
    <message>
        <location line="+12"/>
        <source>Scan field strength (current geometry)</source>
        <translation>扫描磁场强度（当前几何）</translation>
    </message>
    <message>
        <location line="+225"/>
        <source>Left outlet pressure</source>
        <translation>左出口压力</translation>
    </message>
    <message>
        <location line="+8"/>
        <source>Steady flow, no slip. Only pressure loads the wall. All ends fixed.</source>
        <translation>稳态流动，内壁无滑移。所有端面固定，仅传递流体压力。</translation>
    </message>
    <message>
        <location line="+9"/>
        <source>Sinusoidal inlet, constant outlet pressures, starting from rest.</source>
        <translation>入口压力呈正弦变化，出口压力恒定，从静止状态开始。</translation>
    </message>
    <message>
        <location line="+3"/>
        <source>Lorentz feedback enabled. Insulated wall and ends.</source>
        <translation>洛伦兹力反馈已启用，管壁与所有端面电绝缘。</translation>
    </message>
    <message>
        <location line="+6"/>
        <source>All ends fixed XYZ. Pressure on the inner wall only. The outer wall is free.</source>
        <translation>所有端面沿 X、Y、Z 方向固定，内壁承受压力，外壁自由。</translation>
    </message>
    <message>
        <location line="+50"/>
        <source>Cancel solve</source>
        <translation>取消计算</translation>
    </message>
    <message>
        <location line="+67"/>
        <source>
Wall %1   Picard %2
Last residuals: wall %3   velocity %4   force %5</source>
        <translation>
管壁迭代 %1&#x3000;流体迭代 %2
上次残差&#x3000;管壁 %3&#x3000;速度 %4&#x3000;电磁力 %5</translation>
    </message>
    <message>
        <location line="+37"/>
        <source>Specify a nonzero field direction for the scan.</source>
        <translation>扫描需要非零磁场方向。</translation>
    </message>
    <message>
        <location line="+11"/>
        <source>Enter comma-separated strengths from 0 to 100 T.</source>
        <translation>请输入 0 至 100 T 的扫描强度，用英文逗号分隔。</translation>
    </message>
    <message>
        <location line="+9"/>
        <source>Include at least one positive strength.</source>
        <translation>请至少输入一个正的磁场强度。</translation>
    </message>
    <message>
        <location line="+14"/>
        <source>Scan %1 / %2   %3 T</source>
        <translation>扫描 %1 / %2&#x3000;%3 T</translation>
    </message>
    <message>
        <location line="+359"/>
        <source>
Velocity residual %1   Force residual %2
</source>
        <translation>
速度残差 %1&#x3000;电磁力残差 %2
</translation>
    </message>
    <message>
        <location line="-743"/>
        <source>Electromagnetics (fixed flow)</source>
        <translation>电磁计算（复用血流结果）</translation>
    </message>
    <message>
        <location line="-88"/>
        <location line="+98"/>
        <source>Conductivity</source>
        <translation>血液电导率</translation>
    </message>
    <message>
        <location line="-80"/>
        <location line="+98"/>
        <source>B (T)  X / Y / Z</source>
        <translation>磁场 (T)  X / Y / Z</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Solve electric potential</source>
        <translation>计算电磁场</translation>
    </message>
    <message>
        <location line="+513"/>
        <source>Insulated wall and ends. Inlet centre = 0 V.</source>
        <translation>管壁及所有端面绝缘，入口中心电势为 0 V。</translation>
    </message>
    <message>
        <location line="+33"/>
        <source>Potential (uV)</source>
        <translation>电势 (μV)</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Electric field (V/m)</source>
        <translation>电场强度 (V/m)</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Current density (A/m2)</source>
        <translation>电流密度 (A/m²)</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Lorentz force density (N/m3)</source>
        <translation>洛伦兹力密度 (N/m³)</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Joule heating (W/m3)</source>
        <translation>焦耳热功率密度 (W/m³)</translation>
    </message>
    <message>
        <location line="+160"/>
        <source>Potential span %1 uV   Joule power %2 W</source>
        <translation>电势极差 %1 μV&#x3000;总焦耳功率 %2 W</translation>
    </message>
    <message>
        <location line="-526"/>
        <source>Inputs are converted to SI units for solving.</source>
        <translation>求解时自动换算为国际单位制。</translation>
    </message>
    <message>
        <location line="-402"/>
        <source>Two-way Navier-Stokes</source>
        <translation>双向流固耦合（Navier-Stokes）</translation>
    </message>
    <message>
        <location line="+58"/>
        <source>Density</source>
        <translation>流体密度</translation>
    </message>
    <message>
        <location line="+313"/>
        <source>Steady two-way coupling. Pressure and shear load the fixed-end wall.</source>
        <translation>稳态双向耦合，压力和剪切力共同加载管壁，所有端面固定。</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Wall shear stress</source>
        <translation>壁面剪切应力</translation>
    </message>
    <message>
        <location line="+313"/>
        <source>Solving original geometry...</source>
        <translation>正在求解初始几何…</translation>
    </message>
    <message>
        <location line="+13"/>
        <source>Solving current geometry...</source>
        <translation>正在求解当前几何…</translation>
    </message>
    <message>
        <location line="+224"/>
        <source>
Selected: rigid to coupled flow (mL/min)   %1 -&gt; %2
Coupling steps %3   Residual %4
Last Picard steps %5</source>
        <translation>
刚壁 → 耦合 (mL/min)  %1 → %2
耦合迭代 %3 次&#x3000;残差 %4
末轮 Picard 迭代 %5 次</translation>
    </message>
    <message>
        <location line="-922"/>
        <source>Uniform pressure</source>
        <translation>均布内压</translation>
    </message>
    <message>
        <location line="+0"/>
        <source>Stokes + wall elasticity</source>
        <translation>单向流固耦合（Stokes）</translation>
    </message>
    <message>
        <location line="+366"/>
        <source>Inlet pressure</source>
        <translation>入口压力</translation>
    </message>
    <message>
        <location line="-320"/>
        <location line="+313"/>
        <source>Outlet pressure</source>
        <translation>出口压力</translation>
    </message>
    <message>
        <location line="-312"/>
        <source>Dynamic viscosity</source>
        <translation>动力黏度</translation>
    </message>
    <message>
        <location line="+321"/>
        <source>Flow speed (section)</source>
        <translation>流速（纵剖面）</translation>
    </message>
    <message>
        <location line="+0"/>
        <source>Fluid pressure</source>
        <translation>流体压力</translation>
    </message>
    <message>
        <location line="+551"/>
        <source>
Flow rate (mL/min)   %1  -&gt;  %2</source>
        <translation>
流量 (mL/min)&#x3000;%1  →  %2</translation>
    </message>
    <message>
        <location line="-924"/>
        <source>Calculation</source>
        <translation>计算</translation>
    </message>
    <message>
        <location line="-77"/>
        <source>Hollow straight tube</source>
        <translation>空心直管</translation>
    </message>
    <message>
        <location line="+0"/>
        <source>Hollow bifurcation</source>
        <translation>空心分叉管</translation>
    </message>
    <message>
        <location line="+29"/>
        <source>Branch inner radius</source>
        <translation>分支内半径</translation>
    </message>
    <message>
        <location line="+8"/>
        <source>Angle between branches</source>
        <translation>两分支夹角</translation>
    </message>
    <message>
        <location line="+6"/>
        <source>Trunk inner radius</source>
        <translation>主干内半径</translation>
    </message>
    <message>
        <location line="+0"/>
        <source>Inner radius</source>
        <translation>内半径</translation>
    </message>
    <message>
        <location line="+36"/>
        <source>&lt;b&gt;Material and loading&lt;/b&gt;</source>
        <translation>&lt;b&gt;材料与载荷&lt;/b&gt;</translation>
    </message>
    <message>
        <location line="+4"/>
        <source>Pulsatile flow</source>
        <translation>脉动流</translation>
    </message>
    <message>
        <location line="+18"/>
        <source>Young&apos;s modulus</source>
        <translation>杨氏模量</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Poisson ratio</source>
        <translation>泊松比</translation>
    </message>
    <message>
        <location line="+2"/>
        <source>Inlet (min Z)</source>
        <translation>入口（Z 最小端）</translation>
    </message>
    <message>
        <location line="+0"/>
        <source>Outlet (max Z)</source>
        <translation>出口（Z 最大端）</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Fixed XYZ</source>
        <translation>三向固定端</translation>
    </message>
    <message>
        <location line="+62"/>
        <source>Heart rate (bpm)</source>
        <translation>心率 (bpm)</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Amplitude (mmHg)</source>
        <translation>振幅 (mmHg)</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Max step (s)</source>
        <translation>最大时间步长 (s)</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Cycles</source>
        <translation>周期数</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Save every N steps</source>
        <translation>每 N 步保存一次</translation>
    </message>
    <message>
        <location line="+39"/>
        <source>Solve</source>
        <translation>求解</translation>
    </message>
    <message>
        <location line="+20"/>
        <source>Results</source>
        <translation>结果</translation>
    </message>
    <message>
        <location line="+5"/>
        <source>Current geometry</source>
        <translation>当前几何</translation>
    </message>
    <message>
        <location line="+0"/>
        <source>Original geometry</source>
        <translation>初始几何</translation>
    </message>
    <message>
        <location line="+5"/>
        <location line="+197"/>
        <source>Displacement magnitude</source>
        <translation>位移模</translation>
    </message>
    <message>
        <location line="-197"/>
        <location line="+197"/>
        <source>von Mises stress</source>
        <translation>von Mises 等效应力</translation>
    </message>
    <message>
        <location line="-179"/>
        <source>Deformation scale   </source>
        <translation>变形显示倍率   </translation>
    </message>
    <message>
        <location line="+3"/>
        <location line="+172"/>
        <source>Animate deformation</source>
        <translation>播放变形动画</translation>
    </message>
    <message>
        <location line="+0"/>
        <source>Play time steps</source>
        <translation>播放时间步</translation>
    </message>
    <message>
        <location line="+24"/>
        <source>Mean inlet pressure</source>
        <translation>平均入口压力</translation>
    </message>
    <message>
        <location line="+8"/>
        <source>Internal pressure</source>
        <translation>内压</translation>
    </message>
    <message>
        <location line="+0"/>
        <source>Axial traction</source>
        <translation>轴向面力</translation>
    </message>
    <message>
        <location line="+3"/>
        <source>Opposite end loaded, wall free. Positive pulls, negative compresses.</source>
        <translation>另一端承受轴向面力，侧壁自由。正值表示拉伸，负值表示压缩。</translation>
    </message>
    <message>
        <location line="+17"/>
        <source>Use the same stress unit for E and the applied load.</source>
        <translation>杨氏模量与载荷请使用相同的应力单位。</translation>
    </message>
    <message>
        <location line="+513"/>
        <source>Peak values     Original  -&gt;  Current
Displacement (mm)   %1  -&gt;  %2
von Mises (kPa)   %3  -&gt;  %4</source>
        <translation>峰值对比     初始 → 当前
最大位移 (mm)   %1 → %2
最大等效应力 (kPa)   %3 → %4</translation>
    </message>
    <message>
        <location line="+57"/>
        <source>Max displacement   %1 (length)
Max von Mises   %2 (stress)</source>
        <translation>最大位移   %1（长度单位）
最大等效应力   %2（应力单位）</translation>
    </message>
    <message>
        <location line="+4"/>
        <source>
Left outlet (mL/min)   %1
Right outlet (mL/min)   %2</source>
        <translation>
左出口流量 (mL/min)   %1
右出口流量 (mL/min)   %2</translation>
    </message>
    <message>
        <location line="+66"/>
        <source>Stop animation</source>
        <translation>停止动画</translation>
    </message>
    <message>
        <location line="-893"/>
        <source>&lt;b&gt;Results&lt;/b&gt;</source>
        <translation>&lt;b&gt;计算结果&lt;/b&gt;</translation>
    </message>
    <message>
        <location line="+462"/>
        <source>Pulsatile flow, step %1</source>
        <translation>正在求解脉动流，第 %1 步</translation>
    </message>
    <message>
        <location line="+39"/>
        <source>Flow (mL/min)</source>
        <translation>入口流量 (mL/min)</translation>
    </message>
    <message>
        <location line="-22"/>
        <source>Time %1 s   (%2/%3)
Flow (mL/min)  %4
Pressure (mmHg)  %5 to %6
Peak WSS (Pa)  %7</source>
        <translation>时间 %1 s   (%2/%3)
入口流量 (mL/min)  %4
压力 (mmHg)  %5 至 %6
壁面剪切应力峰值 (Pa)  %7</translation>
    </message>
</context>
</TS>
