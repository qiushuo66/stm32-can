# 在本机补齐 Keil 工程

如果只想复查门灯逻辑、CAN、串口和外设模拟测试，安装 Python 3 和支持 C99 的 GCC，在仓库根目录运行以下命令即可。PC 测试不依赖 Keil、开发板或本页的四个文件。

```sh
python tests/run_tests.py
python tests/run_f407_tests.py
```

编译板级固件时，F103 需要一个本地启动文件，F407 需要一个启动文件和两个屏幕数据头文件。仓库未分发这四项。保留两个工程的相对位置，F407 直接引用 `kproject/App/` 内的共享逻辑。以下路径均相对仓库根目录或所列器件包根目录。

## 1. 从已安装的器件包提取启动文件

按目标板选择一行。在工程内创建对应的 `Startup/` 目录，复制文件并保留原有版权与许可说明。如果已有文件，先比对差异。不要改动已安装的器件包。

| 目标和 Arm Keil 器件包 | 包内的 ARM 汇编模板 | 工程内目标路径 |
| --- | --- | --- |
| F103 · [Keil.STM32F1xx_DFP 2.4.1](https://www.keil.arm.com/packs/stm32f1xx_dfp-keil/versions/) | `Device/Source/ARM/startup_stm32f10x_md.s` | `kproject/Startup/startup_stm32f10x_md.s` |
| F407 · [Keil.STM32F4xx_DFP 2.14.0](https://www.keil.arm.com/packs/stm32f4xx_dfp-keil/versions/) | `Drivers/CMSIS/Device/ST/STM32F4xx/Source/Templates/arm/startup_stm32f407xx.s` | `kproject2/Startup/startup_stm32f407xx.s` |

F103 保留模板原样。**F407 在工程副本中把 `Stack_Size` 从 `0x00000400` 调整到 `0x00001000`（4 KiB）**，其余设置保持原样。原模板第 46 行定义该值。两个工程的 `BSP/board.c` 各自提供 `SystemInit`，无需另加器件包的系统初始化源文件。

## 2. 仅 F407 需要补齐 ILI9341 数据

参考金星 KF56-12（WuLiu）配套资料中的 `29-FSMC-TFTLCD显示实验/APP/tftlcd/`。请从有使用权限的资料中提取数据，按 [lcd.c](../kproject2/BSP/lcd.c) 读取的格式在本机准备以下两个头文件。原厂文件不能仅改名后直接使用。

| 本地路径 | 来源和接口 |
| --- | --- |
| `kproject2/BSP/font_ascii.h` | 从 `font.H` 取 8×16 字模。定义只读字节数组 `ascii_1608[95][16]`，按 ASCII `0x20` 至 `0x7E` 排列，首项为空格，末项为波浪号。每字符按列从左到右，每列两个字节，上半在前，各字节最高位对应最上方像素。 |
| `kproject2/BSP/lcd_init_data.h` | 从 `tftlcd.c` 的 ILI9341 分支整理电源、显示与 Gamma 配置，按原顺序定义只读结构体数组 `lcd_init_commands[]`。每项包含单字节字段 `command`、`length` 和字节数组 `data[15]`。本项目参考副本共 20 项，每项参数长度 1 至 15。 |

`lcd.c` 通过数组大小计算命令条数。不要附加结束标记或让 `length` 超过 15。软件复位、读 ID、退出休眠、开启显示和延时已由驱动执行。没有相应屏幕资料时，仍可运行 F407 的 PC 测试，显示测试使用替身模拟屏幕。

## 3. 检查输入并编译

在仓库根目录按需选择一条命令。省略目标时同时检查两板。

```sh
python tools/check_board_inputs.py f103
python tools/check_board_inputs.py f407
python tools/check_board_inputs.py --strict
```

脚本只读检查工程 XML 中的文件引用和上述本地依赖。文件缺失或路径无效时返回非零。默认模式报告与参考副本不同的 SHA-256 指纹，`--strict` 会将差异也判为失败。计算前统一将 CRLF 转为 LF，其他内容包括注释和空格均参与计算。自行整理的等效头文件可能具有不同指纹，需要人工核对。

用 Keil µVision 打开 `kproject/code.uvprojx` 或 `kproject2/code.uvprojx`，选择 `Target 1`，启用 C99，执行 Rebuild。历史构建使用 Arm Compiler 5.06 update 5（build 528）。检查编译、链接和 HEX 生成结果。文件检查不会编译、烧录、打开串口或操作 CAN 适配器，实体灯、屏幕及总线行为需单独实测。
