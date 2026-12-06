# STM32 车身状态控制与自动化验证平台

作品仓库：[qiushuo66/stm32-can](https://github.com/qiushuo66/stm32-can)。本仓库继续跟进原 STM32 车身状态控制学习项目；“车载网关与虚拟 ECU 自动化验证平台”已另建 Codex 项目栏，独立推进。最新进度与证据范围见 [项目进度](docs/progress.md)。

通过一个“模拟车门控制照明”的小实验，把 MCU 控制逻辑、需求拆解、单元测试和问题分析连起来，逐步形成可复现的求职作品。实验规则由本项目自行定义，不代表汽车行业通用标准。

**进度更新：2026-12-06。** 本地五秒版 CAN 门灯控制、强制模式与按键联动基础验收已获用户确认；未知命令和错误长度两项异常用例的实体行为及应用错误码证据已补齐。已有 PC 日志为 **9 组、134 个用例、8182 次检查、0 失败**，五秒版 Keil 构建与下载校验有成功记录。

**版本与发布范围：GitHub 可克隆源码仍是 M0 三秒版本及 20 个测试。** 本地板级版本按用户要求于 2026-12-05 将共享熄灯延时改为 **5000 ms**，按键、串口和 CAN 共用该参数；新版源码、工具与 134 用例尚未发布。本次只同步六份文档，不修改 M0 源码或既有三秒需求，不将 M0 CI 结果用于证明五秒新版或实物通过。

## 作品入口与当前状态

| 内容 | 当前状态与入口 |
| --- | --- |
| 已发布基线 | M0 三秒纯 C 核心：[头文件](include/body_control.h)、[实现](src/body_control.c)、20 用例。[历史报告](docs/test-report.md)。 |
| 本地当前版本 | 五秒版 CAN 控模拟门灯；PA2/PA4、串口和 CAN 共用同一状态。门状态为软件模拟值，PB8 LED 表示灯光。 |
| CAN 应用协议 | 标准帧 0x200/DLC=1，命令 00..05；应用回复 0x201/DLC=8。详细字段与证据见 [项目进度](docs/progress.md)。 |
| PC 测试 | 本地五秒版 134 用例、8182 次检查、0 失败，来自已有日志；当前 GitHub CI 仍运行 M0 的 20 用例。 |
| 实物基础验收 | 用户确认五秒内重开取消熄灯、强亮/强灭/返回自动与 PA2 联动成功；没有精确物理计时结果。 |
| 异常报文验收 | 未知命令和错误长度未误控灯，合法命令仍可执行；记录中非聚合 Trace 显示 FF 02、04 01 错误回复前缀。截图尾部省略，未补造完整八字节。 |
| 构建与下载 | 五秒版 Keil 0 错误、0 警告；首次下载失败后重试校验成功。编译、下载与实物反馈分别记录。 |
| 硬件与问题 | 既有 SN65HVD230、MKS CANable V1.0、125 kbit/s 接线保留；接触/通道恢复记录见 [硬件文档](docs/hardware.md)。 |
| 待完成 | 新版源码发布、精确时序、压力、长期稳定和可靠传输验证；没有新增 CAN 状态变化广播。 |
| GitHub Actions | [Actions](https://github.com/qiushuo66/stm32-can/actions)只覆盖已发布 M0；与本地五秒版测试、用户实物反馈区分。 |
| 下一步建议 | 整理新版源码和 134 用例的发布方案，单独确认后执行；后续再推进自动化功能验证。[路线](docs/roadmap.md)。 |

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

## 已发布 M0 功能（三秒历史基线）

以下规则对应当前公开的 M0 源码。后续本地板级版本已改为五秒，见 [最新进度](docs/progress.md)，两版结果分别记录。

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

项目面向 MCU 软件与测试实习学习，按每天约 5 小时、小目标推进。本地五秒版已完成 CAN 基础控制及两项异常用例的用户实测验收；当前建议先整理新版源码和测试发布方案，再按确认的目标推进自动化验证与后续学习。各阶段和长期计划见 [路线](docs/roadmap.md)，进阶项目继续独立维护。

每次新增行为同步补充需求、测试和说明；分别记录已实现、PC 已测试、STM32 实物已验证、计划实现。云端通过只证明该次云端运行范围；简历、视频和报告始终以已有证据为准。

## 简历项目介绍（当前已发布 M0 范围）

开发与硬件解耦的 C99 车门灯控制状态机，实现自动/强制模式与 3000 ms 延时控制；通过模拟时间编写 20 个单元测试，覆盖边界、模式切换、重复事件和计时回绕，在 Windows PC 与 GitHub Actions Ubuntu 环境中验证通过，并建立需求追踪和设计文档。本段仅覆盖已发布 M0；本地五秒版 CAN 基础控制与两项异常验收见 [项目进度](docs/progress.md)，压力、长期稳定和精确时序仍待验证。
