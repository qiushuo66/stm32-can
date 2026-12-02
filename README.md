# STM32 车身状态控制与自动化验证平台

作品仓库：[qiushuo66/stm32-can](https://github.com/qiushuo66/stm32-can)。本仓库继续跟进原 STM32 车身状态控制学习项目；“车载网关与虚拟 ECU 自动化验证平台”已另建 Codex 项目栏，独立推进。最新进度与证据范围见 [项目进度](docs/progress.md)。

通过一个“模拟车门控制照明”的小实验，把 MCU 控制逻辑、需求拆解、单元测试和问题分析连起来，逐步形成可复现的求职作品。实验规则由本项目自行定义，不代表汽车行业通用标准。

**进度更新：2026-12-02。** 本地正常 CAN 版本已完成编译、下载校验及限时 10 秒的外部固定帧双向短测：电脑发送 `0x321`，收到 STM32 的 `0x322` 匹配回传及 `0x123` 周期帧。现有 PC 测试记录为 **112 个用例、2682 次检查、0 失败**，Keil 构建 **0 错误、0 警告**。

**发布范围：GitHub 可克隆源码仍是 M0。** 本次同步信息；本地板级、串口、CAN 正常模式、电脑短测脚本与 112 用例尚待整理发布。当前 CI 仍运行 M0 的 20 用例。外部短测中出现过一次 CAN 错误状态，不将 PASS 扩大为全程零错误、长期稳定或 CAN 控灯通过。

## 作品入口与当前状态

| 内容 | 当前状态与入口 |
| --- | --- |
| 控制逻辑 | **M0 已发布**：[头文件](include/body_control.h)、[实现](src/body_control.c)。本地板级与通信新版源码待发布。 |
| PC 验证 | M0：20 用例、48 次检查；本地正常 CAN 版：112 用例、2682 次检查。分别见 [M0 报告](docs/test-report.md)与[最新记录](docs/progress.md)。 |
| STM32 实物 | 既有按键、门灯、PC13、串口基本命令有用户反馈；正常 CAN 固定帧双向短测已有真实日志。本版本原功能回归仍待反馈。 |
| CAN 硬件 | SN65HVD230 与 MKS CANable V1.0 已到货并接入；125 kbit/s 正常模式固定帧收发通过。CAN 应用命令、压力和长期稳定待完成。 |
| 问题记录 | Cangaroo 只监听设置下出现 ACK 错误，用户调整后反馈恢复；短测中的另一错误状态保留原始记录，未推断同一根因。 |
| 硬件演示 | 视频、逐项回归和时序材料待补充。[硬件记录](docs/hardware.md)。 |
| GitHub Actions | M0 Ubuntu PC 测试已有通过记录；[Actions](https://github.com/qiushuo66/stm32-can/actions)尚不覆盖本地 112 用例或实物通信。 |
| GitHub 发布 | [qiushuo66/stm32-can](https://github.com/qiushuo66/stm32-can)，Public、`main`。[发布与维护](docs/publishing.md)。 |
| 下一目标 | 先回归正常 CAN 版本的原按键与串口功能，再定义最小 CAN 控灯命令及状态上报。[路线](docs/roadmap.md)。 |

## 如何运行与验证

以下命令运行已发布 M0 的 20 个测试。本地新版的命令、已有结果及待发布状态见 [进度记录](docs/progress.md)。

需要 **Python 3 和支持 C99 的 GCC**，二者在 PATH 中。构建脚本只用 Python 标准库；C 测试不依赖 Unity、第三方包或联网下载。本次验证的准确版本见 [执行报告](docs/test-report.md)。

### Windows PowerShell

克隆仓库后进入仓库根目录，执行：

```powershell
git clone https://github.com/qiushuo66/stm32-can.git
cd stm32-can
python tools/run_tests.py
```

若电脑使用 Python Launcher，可改为 `py -3 tools/run_tests.py`。编译器不在 PATH 时可指定实际位置：

```powershell
python tools/run_tests.py --cc 'D:\your-toolchain\bin\gcc.exe'
```

### Ubuntu / Linux

在已安装 Python 3 和 GCC 的环境中：

```sh
python3 tools/run_tests.py
```

这里给出复现命令；本次本地实测是 Windows，Ubuntu 虚拟机尚未验证。

### 不经过 Python，直接编译 C

Windows PowerShell，在仓库根目录执行：

```powershell
New-Item -ItemType Directory -Force build | Out-Null
gcc -std=c99 -Wall -Wextra -Werror -pedantic -O2 -Iinclude src/body_control.c tests/test_body_control.c -o build/body_control_tests.exe
if ($LASTEXITCODE -eq 0) { .\build\body_control_tests.exe }
```

Linux：

```sh
mkdir -p build
gcc -std=c99 -Wall -Wextra -Werror -pedantic -O2 -Iinclude src/body_control.c tests/test_body_control.c -o build/body_control_tests
./build/body_control_tests
```

测试输出逐项 PASS/FAIL，全部通过时末行为：

```text
RESULT: 20/20 tests passed, 48 checks, 0 failed
```

脚本先编译再运行，编译或用例失败时返回非零；编译失败不会执行旧二进制。完整本次日志写到 `build/test-results.txt`，构建目录不提交。使用轻量 C 检查宏是为了便于阅读输入和期望结果，失败检查不受 `NDEBUG` 影响；规模扩大后再评估 Unity。

## 首版行为

- 上电为自动模式、门关、灯灭；K1 的一次有效事件切换门状态。
- K2 的一次有效事件按自动 → 强制开 → 强制关 → 自动循环。
- 自动模式开门立即亮灯；开门转关门后保持亮灯，经过 3000 ms 熄灯。
- 计时期间重开门取消熄灯；重复报告关门不推迟原期限。
- 进入强制模式清除旧计时；强制模式保持灯输出，同时记录门状态。
- 返回自动时按当前门状态决定亮灭，门关则立即灭灯。

完整编号、验收和调用约定见 [需求](docs/requirements.md)。纯逻辑接口接收外部 `uint32_t` 毫秒值；调用者在到期后的第一次 `tick` 或事件调用时更新输出，核心没有后台计时线程。测试直接注入时间，无需每个用例真实等待 3 秒。物理按键消抖属于后续接入层验证。

## 代码与文档导航

```text
include/body_control.h       状态、接口与调用约定
src/body_control.c           纯 C 状态机
tests/test_body_control.c    20 个行为与边界用例
tools/run_tests.py           标准库构建与测试入口
.github/workflows/          仅运行 PC 测试的 CI
docs/requirements.md        规则编号与验收条件
docs/design.md              状态、接口、计时与讲解示例
docs/test-plan.md            测试范围与需求映射
docs/test-report.md          M0 的历史执行报告
docs/progress.md             当前进度、证据与源码发布范围
docs/hardware.md             硬件清单和待核对项
docs/roadmap.md              学习、开发、验收与面试成果
AGENTS.md                   后续开发和验证约定
```

M0 核心与硬件通过“事件、时间、灯状态”连接，详细解释见 [设计文档](docs/design.md)。本地板级/串口开发进度另行记录；本仓库不为尚未实现的 FreeRTOS、诊断或 OTA 模块创建占位代码。

## 持续开发与展示口径

项目面向 MCU 软件与测试实习学习，按每天约 5 小时、小目标推进。本地已推进板级、串口和 CAN 固定帧验证，后续继续 CAN 应用控制/上报/过滤/超时与网络管理实验、Python 功能测试报告、FreeRTOS 与资源压力分析、少量 UDS、虚拟 CAN 路由及 Docker；Bootloader、OTA、LIN、Ethernet 为长期扩展。各阶段的真实状态、验收目标和后续计划见 [路线](docs/roadmap.md)。

每次新增行为同步补充需求、测试和说明；分别记录已实现、PC 已测试、STM32 实物已验证、计划实现。云端通过只证明该次云端运行范围；简历、视频和报告始终以已有证据为准。

## 简历项目介绍（当前已发布 M0 范围）

开发与硬件解耦的 C99 车门灯控制状态机，实现自动/强制模式与 3000 ms 延时控制；通过模拟时间编写 20 个单元测试，覆盖边界、模式切换、重复事件和计时回绕，在 Windows PC 与 GitHub Actions Ubuntu 环境中验证通过，并建立需求追踪和设计文档。本段仅覆盖已发布 M0；本地 STM32 与外部 CAN 固定帧双向短测进度见 [项目进度](docs/progress.md)，CAN 应用控制待实现，压力和长期稳定待验证。
