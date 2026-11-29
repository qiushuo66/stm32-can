# GitHub 发布记录与维护

## 仓库信息

- 作品仓库：[qiushuo66/stm32-can](https://github.com/qiushuo66/stm32-can)。
- 克隆地址：`https://github.com/qiushuo66/stm32-can.git`。
- 可见性：Public；默认分支：`main`。
- 2026-11-29，用户手动创建此仓库。发布前通过 GitHub 连接器核对：登录身份为 `qiushuo66`、具备写入权限，仓库为空。
- 本次首版发布包含独立 C99 核心、20 个 PC 用例、构建脚本、CI 及项目文档。Windows 测试结果见 [test-report.md](test-report.md)，云端结果单独记录。
- 已发布的首版源码提交：[a2805ad](https://github.com/qiushuo66/stm32-can/commit/a2805adc10efec2836cf46aa20b050dc6a6b6137)；[首次 Ubuntu PC 测试](https://github.com/qiushuo66/stm32-can/actions/runs/46249550228)已通过。当前文档以 `main` 最新版本为准。

此前计划名称为 `stm32-body-control-testbench`，自动创建未成功；用户随后选择了 `stm32-can` 作为实际仓库名。本地旧目录名仅是文件夹名称，不影响实际远端地址。

## 后续开发

新电脑可按 README 克隆。已有本地仓库时先核对工作区和远端：

```powershell
git status
git branch --show-current
git remote -v
git fetch origin
```

每次只推进一个可验证的小目标，按 [AGENTS.md](../AGENTS.md) 补充测试与记录后提交。正常推送命令：

```powershell
git push -u origin main
```

若 Git Credential Manager 请求认证，使用 `qiushuo66` 在 GitHub 官方页面完成登录。连接器授权与电脑 Git 凭据相互独立；连接器发布成功不代表电脑 Git 已完成登录。不要在聊天或仓库中粘贴凭据，不使用强制推送覆盖远端工作。

## 状态记录

GitHub Actions 的 [运行记录](https://github.com/qiushuo66/stm32-can/actions)只证明对应提交在云端 PC 环境中的执行结果。STM32 型号、Keil 编译下载、GPIO、消抖和实际延时仍需实物验证；仓库发布不改变这些状态。
