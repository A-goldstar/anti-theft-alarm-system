# 智能防盗报警系统（STM32F103C8T6）

柜子防盗报警器：MPU6500 检测移动、光敏电阻检测开柜门、OLED 显示状态、蜂鸣器报警、
2 键输入 4 位密码解除、W25Q64 保存带 RTC 时间戳的报警记录（OLED 翻看 + 串口打印）。

## 1. 硬件接线

| 外设 | 引脚 | 说明 |
|---|---|---|
| OLED SSD1306 | PB8=SCL, PB9=SDA | 软件 I2C 总线（与 MPU6500 共用），地址 0x3C（部分模块 0x3D），VCC 接 3.3V |
| MPU6500 | PB8=SCL, PB9=SDA | 与 OLED 同一条软件 I2C 总线，AD0 接 GND（地址 0x68），VCC 可接 5V（板载 LDO）；按 WHO_AM_I 兼容 6050/9250/9255 |
| W25Q64 | PA5=SCK, PA6=MISO, PA7=MOSI, PA4=CS | SPI1，软件片选 |
| 光敏电阻/模块 | PA0 (ADC1_IN0) | 模块 AO→PA0（DO 不接）；极性由 `bsp_light.h` 的 `LIGHT_BRIGHT_UP` 选择（0=越亮值越小，常见模块默认；1=越亮值越大）。裸光敏分压：`3.3V — 光敏 — PA0 — 10kΩ — GND`，PA0 对地并 100nF |
| KEY1 | PA2 | 内部上拉，按下接 GND |
| KEY2 | PB11 | 内部上拉，按下接 GND（与 KEY1 错开，便于插排针） |
| 蜂鸣器 | PB12 | 有源蜂鸣器模块，**低电平触发**（PB12 低=响，高=停），VCC 接 3.3V/5V |
| LED | PC13 | 板载，低电平点亮 |
| USART1 | PA9=TX, PA10=RX | 接 USB-TTL 需交叉：模块 **TXD→PA10**（MCU 的 RX）、模块 **RXD→PA9**（MCU 的 TX）、GND 共地；115200-8N1（Blue Pill 板载 USB 口不能当串口用） |

I2C 上拉：PB8/PB9 为 GPIO 开漏输出，依赖模块板载上拉；OLED 与 MPU6500 的上拉并联
（4.7k∥4.7k≈2.4k）没有问题。若两者都无上拉则外接 4.7kΩ 到 3.3V。
PB6/PB7 不再使用（面包板上已被 OLED 电源脚占用，CubeMX 中也不要配置）。

## 2. CubeMX 工程配置

芯片 STM32F103C8Tx，Toolchain MDK-ARM，HAL 库（F1 1.8.x）。**RTC 不要配置**（代码自行管理）。

| 页签 | 配置 |
|---|---|
| RCC | HSE=Crystal（8MHz）；LSE=Crystal（代码起振失败自动回退 LSI）；LSI=ON |
| 时钟树 | HSE→PLL×9→72MHz；APB1=36MHz；APB2=72MHz |
| SYS | Debug=Serial Wire（保留 PA13/PA14） |
| I2C1 | **不使能**（OLED/MPU6500 走 PB8/PB9 软件 I2C，见 bsp_soft_i2c.c；PB6/PB7 不再使用） |
| SPI1 | Full-Duplex Master，Prescaler=/8（9MHz），CPOL=Low/CPHA=1Edge，**NSS 软件**（禁用硬件 NSS） |
| ADC1 | IN0 单通道，12 位右对齐，不使能连续转换/DMA，Sampling Time=239.5 Cycles |
| USART1 | Async 115200-8-N-1，NVIC 使能 USART1 全局中断 |
| GPIO | PA4=输出（初始高，W25Q64 CS）、PB12=输出（初始高，蜂鸣器低电平触发）、PC13=输出（初始高，速度 Low）、PA2/PB11=输入上拉；**PB6/PB7/PB8/PB9 不配置**（PB8/PB9 为软件 I2C，由 bsp_soft_i2c 自行初始化） |

生成工程后：

1. **替换** `Core/Src/main.c` 为本仓库版本（其余文件保留，`stm32f1xx_hal_msp.c`、`stm32f1xx_it.c`、`main.h` 等由 CubeMX 生成）。
2. Keil 工程中添加源文件分组（对应目录加到 Include Path）：
   `BSP/*.c`、`usart/*.c`、`app/*.c`（bsp_font.c 已生成，勿改）。
3. Keil Options → Target：勾选 **Use MicroLIB**（printf 必需）；C/C++ 加 Include Path：`../BSP;../usart;../app`。
4. 编译烧录。串口助手（115200）应看到 `=== Smart Anti-Theft Alarm System ===` 等初始化信息。

**工程结构注意事项（本项目工程已按下述配置，重新生成时请保持一致）：**

- **RTC 不依赖 HAL 模块**：`bsp_rtc.c` 直接操作 RTC 寄存器（CRL/PRL/CNT），CubeMX 中
  **不要配置 RTC**，`HAL_RTC_MODULE_ENABLED` 保持关闭即可；重新生成工程时即使 CubeMX
  删掉 `stm32f1xx_hal_rtc.c` 也不影响编译。
- **不要把** CubeMX 生成的 `gpio.c / adc.c / spi.c / usart.c` 加入编译：
  本工程用 `Core/Src/main.c` 自带的 `MX_xxx_Init`，外设 MspInit（时钟/引脚/NVIC）放在
  `stm32f1xx_hal_msp.c` 的 USER CODE 区，重复加入会导致 `MX_xxx_Init`、`hspi1` 等符号重复定义。
  CubeMX 每次重新生成都会把这 4 个文件重新加进工程：在 Keil 里右键 → Options for File →
  取消勾选 **Include in Target Build** 即可（本项目已按此设置）。
- **SPI1 使用默认引脚 PA5/PA6/PA7**，不要重映射到 PB3/PB4/PB5。
- `tools/test`、`tools/syntax_check` 只用于宿主机 `tools/check.sh`，**不要**加入 Keil 工程
  （`fake_*.c` 与真实 BSP 重复定义，`test_record.c` 自带 `main`）。
- Keil 工程中的 `BSP/app/usart` 分组直接引用仓库根目录源码（`..\..\BSP` 等）；
  CubeMX 工程文件夹内的同名目录只是拷贝、不参与编译，可删除以免改错地方。

## 3. 使用说明

- **上电**：OLED 显示"智能防盗报警系统 / 状态:布防中 / 时间"，进入布防。
- **触发**：拿起/搬动柜子 →"检测到移动!"；开门进光 →"检测到开门!"。OLED 显示 5 秒倒计时。
- **解除**：5 秒内输入密码（默认 **1234**）→ 回到待机。
  - KEY1 短按 = 当前位数字 +1（0-9 循环）
  - KEY2 短按 = 确认当前位并移向下一位；第 4 位确认后立即校验
  - 密码错误 → OLED 提示"密码错误"，清空重输（**倒计时不暂停**）
- **报警**：倒计时结束 → 蜂鸣器间歇响（200ms 响/200ms 停）+ 写入报警记录 → 密码正确停止。
- **翻看记录**：待机时长按 KEY2（2 秒）进入；KEY1 = 下一条（更旧），KEY2 短按 = 退出。
- **重新布防**：解除后 10 秒恢复期（"状态:恢复中"），柜子归静且门关好后自动重新布防，
  防止解除瞬间再次误触发。

## 4. 串口命令

| 命令 | 功能 |
|---|---|
| `h` | 帮助 |
| `r` | 打印最近 50 条记录（新在前） |
| `R` | 打印全部记录（最多 8192 条，较耗时，报警中勿用） |
| `T 2026-08-14 12:00:05` | 设置 RTC 时间（断电后需重新设置，见下文） |
| `m` | 开/关每 500ms 打印 MPU6500 模长（g），用于移动阈值标定 |
| `l` | 开/关每 500ms 打印光敏 ADC 值，用于开门阈值标定 |
| `k` | 开/关每 500ms 打印按键原始电平（KEY1=PA2、KEY2=PB11），按键接线排查 |
| `w` | 打印 W25Q64 芯片 ID 和第一条记录的原始 16 字节（Flash 读写排查） |
| `f` | 格式化 W25Q64 记录区 |

## 5. 阈值标定（必做）

**开门阈值（bsp_light.h）**：串口发 `l`，会同时打印 `raw`（原始 ADC）和 `bright`
（归一化亮度，**越亮越大，与传感器极性无关**）。按 **bright 列**标定：关门观察暗值、
开门观察亮值各 10 秒，取两者之间的值写入 `LIGHT_TH_OPEN`，取稍低于它的值作
`LIGHT_TH_CLOSE`（滞回区约 500~1000）。
若你的模块"越亮 raw 越小"（常见），保持 `LIGHT_BRIGHT_UP 0`；若亮时 raw 反而变大，改为 `1`。

**移动阈值（bsp_mpu6500.c）**：串口发 `m`，静止时模长约 1.000g；
拿起/放下瞬间可见明显偏离。默认 0.15g 通常合适，若太灵敏（轻微触碰也报警）调大。

## 6. 修改密码与时间

- **密码**：改 `app/app_alarm.c` 中 `s_password[4]` 数组。
- **时间**：无 VBAT 电池时断电时间丢失，上电显示"时间未设置"，用 `T` 命令重设。
  需要断电保持时间可在 VBAT 脚（3 脚）接 CR1220 纽扣电池。

## 7. 常见问题

- **串口显示 MPU6500 not found**：查 PB8/PB9 接线（与 OLED 共用两根线）及模块上拉；地址扫描 0x68/0x69 均失败多为模块供电问题（模块 VCC 接 5V）。开机打印的 WHO_AM_I 含义：0x70=MPU6500、0x71=MPU9250、0x73=MPU9255、0x68=MPU6050（均兼容，非上述值说明芯片不对）。
- **某个按键没反应**：串口发 `k` 打开原始电平打印，按下该键时对应引脚应从 1 变成 0。
  一直是 1 说明 MCU 没看到按键：检查按键是否接在该引脚与 GND 之间、是否插对面包板行、
  按键模块是否为低电平输出；可用镊子/杜邦线直接把该引脚短到 GND 验证引脚本身。
  注意待机状态下 **KEY2 短按本来就不动作**，长按 2 秒才进入记录翻看。
- **CubeMX 重新生成后编译报错**：重新生成会覆盖 `Core/Src/main.c`、把 `gpio.c/adc.c/spi.c/usart.c` 重新加入工程。按第 2 节把 4 个文件取消 "Include in Target Build"，再用仓库的 `Core/Src/main.c` 覆盖回去即可。
- **Keil 报 `L6200E: Symbol xxx multiply defined`**：多半是 `gpio.c/adc.c/spi.c/usart.c` 或 `tools/test` 被加进了工程，按第 2 节处理即可。
- **RTC 时钟源 LSI**：LSE 起振失败（克隆芯片常见），时间走时会略快（~0.1%），不影响使用；代码自动回退。
- **OLED 镜像/倒置**：改 `bsp_oled.c` 初始化序列的 0xA1/0xA0（左右）、0xC8/0xC0（上下）。
- **记录时间全 0xFF / 显示"时间未设置"**：设置过时间后再触发报警即可。
- **`r` 命令记录数比预期少**：曾发生扇区擦除中断掉电，最旧一批记录丢失属正常（写入安全不受影响）。
- **主循环偶尔停顿几十毫秒**：W25Q64 扇区擦除（约 45ms），发生在报警写入瞬间，正常现象。
- **夜间开门不报警**：光敏需要光照变化，室内灯灭时无法检测——这是光敏方案的固有局限（MPU6500 仍可兜底移动检测）。
- **OLED 无显示**：确认 PB8/PB9 接线；软件 I2C 依赖模块上的 4.7kΩ 上拉，若 OLED 模块无上拉需在 SCL/SDA 各外接 4.7kΩ 到 3.3V。
- **OLED 文字发虚/泛白**：先调 `bsp_oled.c` 顶部三个显示参数——`OLED_CONTRAST`（0x7F~0x9F 通常最锐利，偏暗加到 0xAF）、`OLED_VCOMH`（泛白调小一档）、`OLED_PRECHARGE`（可试 0xF1/0x22）。若出现随机噪点/斜纹，优先查 PB8/PB9 走线（杜邦线尽量短）和上拉。注意 0.96" 128x64 屏的 16x16 汉字像素非常小，清晰度有物理上限。
- **改中文显示**：编辑 `tools/gen_font.py` 的 `CN_CHARS`（枚举名+汉字），`python tools/gen_font.py` 重新生成 `BSP/bsp_font.c/h`。

## 8. 目录结构

```
├── Core/Src/main.c        主程序（替换 CubeMX 生成版）
├── BSP/                   软件I2C总线(OLED+MPU6500)/按键/蜂鸣器/光敏/W25Q64/记录区/RTC/节拍/字模
├── usart/                 printf 重定向 + 串口行接收
├── app/                   状态机 app_alarm + 串口命令 app_cmd
└── tools/gen_font.py      中文字模生成脚本（生成 BSP/bsp_font.c/h，勿手改生成文件）
```
