# 复测与版本维护

- [三秒基线](https://github.com/qiushuo66/stm32-can/commit/a2805adc10efec2836cf46aa20b050dc6a6b6137)保留独立状态机和历史报告。单独运行 `python tools/run_tests.py --m0-only`。
- 当前板级版本使用五秒规则。克隆后运行 `python tools/run_tests.py`，核对三个阶段的输出及退出状态。上板前按[配套说明](board-setup.md)补齐所需文件。
- 复测记录提交号、编译器、板卡以及结果来源。出现失败时保留原始证据，修复后用相同条件复测。公开日志去除本机路径、端口标识和设备序列号。
- [持续集成](https://github.com/qiushuo66/stm32-can/actions/workflows/pc-tests.yml)在电脑环境构建 C 测试并上传日志。实板记录单独见[验证记录](progress.md)。
