# BioVascular 本机 MCP 插件

插件随桌面程序编译，位于 `workbenches/BioVascularMCP.dll`。工作台接口已升级到 2.5，主程序和所有工作台 DLL 需要一起更新。空心建模和求解依赖已启用 MFEM 的 Multiphysics 插件。

## 启动与连接

默认不监听。以下命令适用于本机 Release 构建，在项目根目录用 PowerShell 执行。令牌只在当前终端和它启动的进程中使用，不写入配置文件。

```powershell
$env:PATH = "D:\qt\5.14.2\msvc2017_64\bin;D:\vtk\build\bin\Release;" + $env:PATH
$env:BIOVASCULAR_MCP_PORT = '8765'
$key = New-Object byte[] 32
$rng = [Security.Cryptography.RandomNumberGenerator]::Create()
$rng.GetBytes($key)
$rng.Dispose()
$env:BIOVASCULAR_MCP_TOKEN = [Convert]::ToBase64String($key)
Start-Process -FilePath .\build\solid\Release\BioVascular.exe
```

在同一个终端启动支持 Streamable HTTP 的客户端，让客户端继承令牌。若使用 Codex CLI，可在此次启动时临时传入配置。

```powershell
codex -c "mcp_servers.biovascular.url='http://127.0.0.1:8765/mcp'" -c "mcp_servers.biovascular.bearer_token_env_var='BIOVASCULAR_MCP_TOKEN'" -c 'mcp_servers.biovascular.tool_timeout_sec=300'
```

其他客户端使用 `http://127.0.0.1:8765/mcp`，请求头为 `Authorization: Bearer <令牌>`。每次启动需要匹配的令牌，至少 32 字节。请只授权可信客户端，工具会直接操作当前窗口，替换模型会清除旧结果。存在未保存的几何编辑时会拒绝替换。关闭窗口即停止服务。要在同一终端恢复默认启动方式，可执行 `Remove-Item Env:BIOVASCULAR_MCP_PORT, Env:BIOVASCULAR_MCP_TOKEN`。

## 示例

向已连接的 Agent 发送以下指令。

> 创建空心分叉，主干内半径 1 mm，分支内半径 0.7 mm，壁厚 0.2 mm，夹角 75°。先检查网格，如果没有无效单元，设杨氏模量 1.2 MPa、泊松比 0.45、黏度 0.0035 Pa·s，入口 90 mmHg，左右出口均为 89.99 mmHg。运行单向 Stokes 流固耦合，报告最大位移、最大应力和两个出口的流量。

工具参数示例按调用顺序排列。材料与边界条件只更新传入字段，未指定的值沿用当前界面设置。

| 工具 | arguments |
|---|---|
| get_model_info | `{}` |
| create_vessel | `{"type":"hollow_branch","inner_radius_mm":1,"branch_radius_mm":0.7,"wall_mm":0.2,"angle_deg":75}` |
| get_mesh_quality | `{}` |
| set_material | `{"young_mpa":1.2,"poisson":0.45,"viscosity_pa_s":0.0035}` |
| set_boundary_conditions | `{"inlet_mmhg":90,"outlet_mmhg":89.99,"right_outlet_mmhg":89.99}` |
| run_solver | `{"solver":"stokes_fsi"}` |
| get_solver_status | `{}` |
| get_results | `{}` |

- `solid_tube` 使用固定样例，支持 `tension`，载荷用 `traction_mpa`。实心算例约定长度为 mm，应力和模量为 MPa。`solid_branch` 仅支持建模与网格检查。
- `hollow_tube`、`hollow_branch` 支持 `pressure`、`stokes_fsi` 和 `two_way_fsi`。均布内压只使用入口压力。空心模型应力输出为 kPa，位移为 mm，速度为 cm/s，流量为 mL/min。
- 求解调用同步返回当前几何的结果摘要，桌面切到结果页。双向耦合期间可以通过独立请求查询迭代进度，也可在桌面取消。其他同步计算期间请求可能排队。客户端超时不会自动取消求解。
- 修改模型或求解输入后请重新计算。外部网格求解、脉动、电磁、Morph 操作和截图未开放。1.0 的 [1D 出口、脉动工程与并行复算](PulseProject.md)从桌面计算页操作，当前 MCP 工具无法创建或运行这些方案。
- 中心线建模、病变扫描以及管壁本构和参考压力的选择从桌面操作。对 MCP 支持的内置空心模型，`pressure` 和 `stokes_fsi` 沿用当前桌面管壁设置。通过 `create_vessel` 重新创建模型会恢复线弹性和零参考压力。见[管壁操作](Wall13.md)和[中心线操作](Centerline14.md)。

## 协议与测试

采用 [MCP 2025-06-18 Streamable HTTP](https://modelcontextprotocol.io/specification/2025-06-18/basic/transports) 的无状态 JSON 响应方式。使用 HTTP/1.1 POST、application/json 和 Content-Length，单次请求体上限 64 KiB。GET 返回 405，不提供 SSE 流。Host 必须为 127.0.0.1 加端口，如带 Origin，须为同源。无效参数返回 JSON-RPC 错误，执行失败返回 isError。

在 Qt 和 VTK 已加入 PATH 后执行 `node tests/TestMcp.mjs`（Node.js 20.3+）。测试会自行启动桌面进程、选用随机本机端口和临时令牌，并在结束时关闭测试进程。
