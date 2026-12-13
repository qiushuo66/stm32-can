# CAN 试验台硬件

统一使用 125 kbit/s 经典 CAN 标准数据帧。电脑通过 MKS CANable V1.0 连接总线。先单板验证，再增加节点。各板的逻辑接口必须经过适配的 CAN 收发器。

| 功能 | STM32F103C8T6 | 金星 KF56-12 · STM32F407ZGT6 |
| --- | --- | --- |
| 板级工程 | [kproject](../kproject/code.uvprojx) | [kproject2](../kproject2/code.uvprojx) |
| 模拟门与模式按键 | PA2、PA4，按下接 3.3 V | KEY0/PE4、KEY1/PE3，按下为低 |
| 门灯 / 运行指示 | PB8 / PC13 | DS0/PF9、DS1/PF10，低电平点亮 |
| CAN1 | PA12 TX、PA11 RX，外接 SN65HVD230 | PA12 TX、PA11 RX，经 P9 接板载 TJA1040 |
| USART1 | PA9 TX、PA10 RX，外接 USB 串口 | PA9 TX、PA10 RX，经 P4 接板载 CH340 |
| 显示 | 观察 LED 和串口 | ILI9341 显示模式、门灯、计时和总线计数 |

两板串口均为 9600 8N1。F103 模块按实物标识核对 3.3 V、GND、CTX/TXD 与 CRX/RXD。F407 按板卡原理图核对 P9 的 PA12→CTX、PA11←CRX，检查板载收发器供电。CANH、CANL、参考地分别对应连接。核实两端各有一处终端匹配，F407 板载 R18 已计入，中间节点不重复加终端。

计划接入 NUCLEO-G474RE 与外部 CAN 收发器，使用 LD2 显示远端灯态。接入前先核对板卡版本、引脚复用和报文分配。F103、F407 原始固件的 ID 重叠，不能直接共网区分。见[多节点计划](multi-node-plan.md)。

[本地板级依赖](board-setup.md) · [协议与操作](can-control.md) · [F407 供电排查](f407-migration.md)
