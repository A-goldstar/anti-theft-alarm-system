# 智能防盗报警系统（STM32F103C8T6）

基于 STM32 的柜子防盗报警器：MPU6500 检测移动、光敏电阻检测开柜门，触发后 OLED 显示倒计时并驱动蜂鸣器报警；支持 2 键输入 4 位密码解除，报警事件带 RTC 时间戳存入 W25Q64，可在 OLED 翻看或通过串口导出。

> **项目演示：https://live.csdn.net/v/556270**

![Platform](https://img.shields.io/badge/Platform-STM32F103C8T6-orange.svg)
![Language](https://img.shields.io/badge/Language-C-blue.svg)
![MCU](https://img.shields.io/badge/Core-Cortex--M3%2072MHz-green.svg)
![Toolchain](https://img.shields.io/badge/Toolchain-Keil%20MDK--ARM-lightgrey.svg)

## 功能特性

- **双传感器检测**：MPU6500 加速度计检测搬动/倾斜（模长偏离 1.0g），光敏电阻检测开柜门进光，双路独立阈值标定。
- **声光报警**：触发后 5 秒倒计时，OLED 显示「检测到移动 / 开门，N 秒后报警」；倒计时结束蜂鸣器以 200ms 响 / 200ms 停间歇鸣叫。
- **密码解除**：KEY1 短按当前位 +1（0~9 循环），KEY2 短按确认并移位，第 4 位确认后立即校验（默认密码 `1234`）。
- **报警记录持久化**：每次报警写入一条带 RTC 时间戳的记录（最多 8192 条），支持 OLED 翻看与串口导出。
- **防误触发恢复期**：解除后进入「恢复中」子态，需满足 *满 10 秒 + 柜子静止 + 门关好* 三个条件才自动重新布防，避免「解除即再次报警」死循环。
- **串口调试命令**：记录导出、时间设置、传感器阈值标定、按键原始电平与 W25Q64 硬件自检，便于现场排障。

## 技术栈

| 类别 | 内容 |
|---|---|
| 主控 | STM32F103C8T6（Cortex-M3，72MHz），HAL 库（F1 1.8.x） |
| 开发工具 | STM32CubeMX + Keil MDK-ARM（启用 MicroLIB） |
| 存储 | SPI1 驱动 W25Q64 Flash，软件片选，页编程拆分 / WIP 轮询 / CRC 校验 |
| 显示 | 软件 I2C 驱动 OLED SSD1306（128×64），自研中文字模 |
| 传感器 | MPU6500（软件 I2C，兼容 MPU6050/9250）、光敏电阻（ADC1_IN0） |
| 通信 | USART1（115200-8N1，中断接收 + printf 重定向）、软件 I2C |
| 软件架构 | BSP 驱动层 + App 状态机 + 串口命令层，前后台调度（10ms / 1s / 200ms 周期任务） |

## 硬件接线

| 外设 | 引脚 | 说明 |
|---|---|---|
| OLED SSD1306 | PB8=SCL, PB9=SDA | 软件 I2C，地址 0x3C，VCC 接 3.3V |
| MPU6500 | PB8=SCL, PB9=SDA | 与 OLED 共用总线，AD0 接 GND（地址 0x68） |
| W25Q64 | PA5=SCK, PA6=MISO, PA7=MOSI, PA4=CS | SPI1，软件片选 |
| 光敏模块 | PA0 (ADC1_IN0) | 模块 AO → PA0 |
| KEY1 | PA2 | 内部上拉，按下接 GND |
| KEY2 | PB11 | 内部上拉，按下接 GND |
| 蜂鸣器 | PB12 | 有源蜂鸣器模块，低电平触发 |
| LED | PC13 | 板载，低电平点亮 |
| USART1 | PA9=TX, PA10=RX | 接 USB-TTL 需**交叉**：TXD→PA10、RXD→PA9、GND 共地 |

> 注意：Blue Pill 板载 micro-USB 口**不能**当串口用，必须使用 USB-TTL 模块接 PA9/PA10。

## 快速开始

1. **硬件连接**：按上表接线，注意串口 TX/RX 交叉、共地；W25Q64 的 VCC 必须为 3.3V。
2. **打开工程**：用 Keil MDK-ARM 打开 `MDK-ARM/anti-theft alarm system.uvprojx`。
3. **编译烧录**：确认 Options → Target 已勾选 **Use MicroLIB**，编译后烧录。
4. **观察运行**：串口助手设为 115200-8N1，上电应看到开机初始化信息，OLED 显示「智能防盗报警系统 / 状态：布防中 / 时间」。
5. **标定阈值**：室内外各观察光敏与 MPU6500 读数，按 `README` 技术文档的方法写入 `LIGHT_TH_OPEN` / `MOTION_TH_G` 等阈值。

## 串口调试命令

| 命令 | 功能 |
|---|---|
| `h` | 帮助 |
| `r` / `R` | 打印最近 50 条 / 全部报警记录 |
| `T 2026-08-14 12:00:05` | 设置 RTC 时间 |
| `m` / `l` | 开关 MPU6500 模长 / 光敏 ADC 周期打印（阈值标定） |
| `k` | 开关按键原始电平打印（接线排查） |
| `w` | 打印 W25Q64 芯片 ID 与首条记录原始字节（Flash 自检） |
| `f` | 格式化 W25Q64 记录区 |

## 项目结构

```
├── Core/                CubeMX 生成：main.c（仓库替换版）、中断服务、HAL 配置
├── BSP/                 驱动层：软件I2C、OLED、MPU6500、按键、蜂鸣器、光敏、W25Q64、记录区、RTC、字模
├── usart/               printf 重定向 + 串口行接收
├── app/                 应用层：报警状态机 app_alarm + 串口命令 app_cmd
├── tools/               中文字模生成脚本 + 宿主机自检脚本
├── MDK-ARM/             Keil MDK 工程文件
└── README.md            本文件
```

## 常见问题

- **串口无输出**：检查 USB-TTL 是否交叉接 TXD→PA10、RXD→PA9，且共地；不要用板载 micro-USB 口。
- **按键无反应**：串口发 `k` 打开原始电平打印，按下时对应引脚应从 1 变 0；待机下 KEY2 短按本来不动作，需长按 2 秒进入记录翻看。
- **W25Q64 读取错误**：确认 SPI 接线（PA4~PA7）与 3.3V 供电，/WP 与 /HOLD 需接高电平；可发 `w`、`j` 命令对比硬件 SPI 与软件 SPI 自检结果。
- **OLED 无显示**：确认 PB8/PB9 接线；软件 I2C 依赖模块板载上拉，若模块无上拉需外接 4.7kΩ 到 3.3V。
- **记录时间显示「时间未设置」**：用 `T` 命令设置时间；无 VBAT 电池时断电后时间丢失，可在 VBAT 脚接 CR1220 电池保持。

## 说明

本项目为个人学习与实践作品，欢迎交流指正。
