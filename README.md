# STM32 CAN 门灯控制与多节点验证

[![PC C tests](https://github.com/qiushuo66/stm32-can/actions/workflows/pc-tests.yml/badge.svg)](https://github.com/qiushuo66/stm32-can/actions/workflows/pc-tests.yml)

模拟车门关闭后，门灯继续亮 **5 秒**。如果第 4 秒重新开门，旧计时取消，灯应一直亮。按键、串口和 CAN 都能操作同一份门灯状态。项目用这个场景验证单板通信、多下位机寻址和自动化测试。

**当前进度** · F103 和 F407 已有单板双向通信记录。F407 与 G474 共网、跨板联动和实物自动判定待完成。仓库提供两套板级源码和 Keil 工程文件，板上构建还需按[配套文件说明](docs/board-setup.md)补齐厂商资料。

## 无硬件复现

准备 Python 3、GCC 和 Git。以下命令只在电脑上编译和执行测试，不访问 USB、串口或开发板。

```sh
git clone https://github.com/qiushuo66/stm32-can.git
cd stm32-can
python tools/run_tests.py
```

Linux 可用 `python3`。脚本失败时返回非零退出码。完整结果在 `build/test-results.txt`，GitHub Actions 使用同一入口。

| 选择 | 测试对象 | 单独运行 |
| --- | --- | --- |
| F103 和共享逻辑 | 134 次用例，覆盖消抖、计时、命令校验、时钟和 CAN 寄存器模拟 | `python tests/run_tests.py` |
| F407 | 31 次用例，覆盖板级适配、串口、CAN 和显示替身 | `python tests/run_f407_tests.py` |
| 历史 M0 | 20 个三秒纯 C 用例，保留早期设计对照 | `python tools/run_tests.py --m0-only` |

两套板级测试有复用用例。PC 测试无法证明实际波形、灯光或物理计时精度。

## 在板上观察什么

```text
                125 kbit/s 经典 CAN
电脑 ── USB-CAN ──┬── F407   模拟车门与门灯
                 └── G474   显示远端灯状态（规划）
```

先只接一块板。在自动模式发送 `01` 开门，再发送 `02` 关门。关门回复应为“门关、灯亮、正在计时”。稍后用 `00` 查询，确认灯灭。计划中的电脑联动程序将根据 F407 的新回复控制 G474，查询超时则报告失败。

- [协议、逐帧示例及异常输入](docs/can-control.md) · [硬件与接线](docs/hardware.md) · [F407 移植与供电排查](docs/f407-migration.md)
- [实现路线、验收及复盘问题](docs/roadmap.md) · [多节点测试计划](docs/multi-node-plan.md) · [验证记录与限制](docs/progress.md)
- [共享门灯逻辑](kproject/App/door_light.c) · [CAN 命令处理](kproject/App/can_commands.c) · [F407 主循环](kproject2/App/main.c) · [命令测试](tests/test_can_commands.c)

`tools/canable_smoke_test.py` 会操作实物总线，仅用于心跳与固定回传短测。测试实物前阅读[操作边界](docs/can-control.md#实物短测)。本项目使用自行定义的报文和车门模拟规则。

<details>
<summary>历史 M0 三秒基线</summary>

[需求](docs/requirements.md) · [设计](docs/design.md) · [测试计划](docs/test-plan.md) · [首次测试报告](docs/test-report.md) · [版本维护](docs/publishing.md)

也可直接运行 `gcc -std=c99 -Wall -Wextra -Werror -pedantic -O2 -Iinclude src/body_control.c tests/test_body_control.c -o body_control_tests`，再执行生成的程序。

</details>
