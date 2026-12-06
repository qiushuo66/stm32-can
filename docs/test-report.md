# M0 PC 测试执行报告

**历史报告范围：2026-11-29 的已发布 M0。** 本地五秒版 CAN 应用控制的进度及 134 用例记录见 [项目进度](progress.md)。下文未验证状态是当时 M0 的范围，不能代替当前进度。M0 仍为 3000 ms；后续本地板级 5000 ms 规则与验收不改写本历史报告。

## 本次结论

2026-11-29（Asia/Shanghai），在当前用户电脑的 Windows 环境执行 `python tools/run_tests.py`，从源代码编译并运行：**20/20 用例通过，48 次检查，0 失败**。编译和测试退出码均为 0。

这是当时的 PC 纯 C 逻辑验证；本次 M0 测试不覆盖 STM32 实物、Keil、按键消抖、GPIO 和板级计时。后续本地结果见进度记录，不改写本报告历史结论。

## 环境与命令

| 项目 | 实际记录 |
| --- | --- |
| 操作系统 | Windows 11，Python 返回 `Windows-11-10.0.22631-SP0` |
| 编译器 | MinGW-Builds GCC 15.1.0，`x86_64-mcf-seh-rev0` |
| Python | 3.12.7 |
| 语言及编译选项 | C99；`-Wall -Wextra -Werror -pedantic -O2` |
| 执行位置 | 仓库根目录 |
| 入口命令 | `python tools/run_tests.py` |
| 本地完整日志 | `build/test-results.txt`，脚本每次运行生成，已被 Git 忽略 |

下列执行摘要对应首版 `include/`、`src/` 和 `tests/`；发布到 `stm32-can` 时这些源码未改动，可定位到 [首版源码提交 a2805ad](https://github.com/qiushuo66/stm32-can/commit/a2805adc10efec2836cf46aa20b050dc6a6b6137)。已核对核心、测试和构建脚本的 Git blob 与本地一致。代码修改后应重新运行并更新记录。个人电脑绝对路径未纳入公开报告。

```text
[PASS] TC-001 default_state
[PASS] TC-002 k1_toggles_door
[PASS] TC-003 k2_cycles_modes
[PASS] TC-004 opening_lights_immediately
[PASS] TC-005 closing_starts_delay
[PASS] TC-006 before_deadline_2999
[PASS] TC-007 at_deadline_3000
[PASS] TC-008 after_deadline_3001
[PASS] TC-009 reopening_cancels_delay
[PASS] TC-010 pending_to_force_on
[PASS] TC-011 pending_to_force_off
[PASS] TC-012 forced_modes_track_door
[PASS] TC-013 return_auto_open
[PASS] TC-014 return_auto_closed
[PASS] TC-015 repeated_close_keeps_deadline
[PASS] TC-016 initially_closed_does_not_delay
[PASS] TC-017 clock_wraparound
[PASS] TC-018 late_poll_expires_delay
[PASS] TC-019 reclose_starts_new_delay
[PASS] TC-020 instances_are_independent
RESULT: 20/20 tests passed, 48 checks, 0 failed
Exit code: 0
```

## GitHub Actions Ubuntu PC 执行

2026-11-29，[运行 #1](https://github.com/qiushuo66/stm32-can/actions/runs/46249550228) 已完成，结论为 success。实际执行提交为 `a2805adc10efec2836cf46aa20b050dc6a6b6137`，任务 `pc-tests` 中构建测试及日志上传均成功。

| 项目 | 云端实际记录 |
| --- | --- |
| 系统 | Ubuntu 26.04.1，runner image `ubuntu-26.04` |
| 编译器 | GCC 15.2.0（Ubuntu 15.2.0-16ubuntu1） |
| Python | 3.12.16 |
| 命令 | `python tools/run_tests.py` |
| 结果 | 20/20 用例通过、48 次检查、0 失败；编译及测试退出码 0 |
| 日志 | 运行页面内 `Build and test pure C core` 步骤及 `ubuntu-pc-test-log` artifact |

此结果与 Windows 本地实测分别记录，不表示用户的 Ubuntu 虚拟机或 STM32 实物验证通过。后续仅修改文档时，此次执行仍是上述源码的证据；各提交最新状态查 Actions。

## 测试失败退出验证

同日在仓库外的临时副本中，将延时常量从 3000 改为 3001 ms，保持交付测试不变，以相同严格选项编译。编译退出码为 0，运行测试退出码为 **1**：14/20 通过，TC-002、TC-007、TC-015、TC-017、TC-019、TC-020 失败。

该验证证明测试能检出这一个延时边界错误，并能向构建/CI 返回失败；不代表完整覆盖率或其他缺陷全部可检出。变异仅发生在临时副本，交付核心仍为 3000 ms；上面的 20/20 结果对应交付源码。

## 覆盖与限制

需求与用例映射见 [test-plan.md](test-plan.md)。覆盖默认状态、K1/K2 逻辑事件、3000 ms 前/到期/之后、重开门、强制模式、返回自动、重复关门、新关门沿和 32 位计时回绕。时间是测试注入的数值，没有逐用例真实等待。

| 验证项 | 状态 |
| --- | --- |
| Windows GCC 编译及 PC 纯逻辑用例 | 已执行，通过 |
| Ubuntu 虚拟机本地复现 | 待执行 |
| GitHub Actions Ubuntu PC 测试 | 已执行，通过；具体环境和运行链接见上节 |
| Keil 工程编译、下载和调试 | 待执行 |
| STM32 型号、接线、消抖、灯输出和实际延时 | 待确认/待实物验证 |
| 串口、CAN、RTOS、UDS、路由、Docker、OTA/LIN/Ethernet | 计划实现，未进行功能验证 |
| 实物视频、板级测试报告 | 待制作 |

本次结果不提供硬件响应时间、覆盖率百分比、资源占用或通信能力的证据。后续测试失败时保留环境、输入、期望/实际、退出码和原始日志，再定位修复。
