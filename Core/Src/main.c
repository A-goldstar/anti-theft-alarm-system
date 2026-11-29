/* main.c -- 智能防盗报警系统主程序（替换 CubeMX 生成的 main.c）。
 *
 * 依赖 CubeMX 工程保留文件：stm32f1xx_hal_msp.c（各外设 MspInit：时钟/GPIO AF/NVIC）、
 * stm32f1xx_it.c（中断服务函数）、system_stm32f1xx.c、HAL 库与启动文件。
 *
 * 注意：
 *  - CubeMX 中请【不要】配置 RTC（bsp_rtc.c 直接操作 RTC 寄存器，不需要 HAL RTC 模块）。
 *  - 本文件定义句柄 hspi1/hadc1/huart1；I2C 走 PB8/PB9 软件总线（bsp_soft_i2c），无硬件 I2C。
 *  - 所有 printf 只能在主循环（bsp_uart.c 的 fputc 阻塞发送）。
 */
#include "stm32f1xx_hal.h"

#include "bsp_sys.h"
#include "bsp_oled.h"
#include "bsp_mpu6500.h"
#include "bsp_key.h"
#include "bsp_buzzer.h"
#include "bsp_light.h"
#include "bsp_w25q64.h"
#include "bsp_flash_record.h"
#include "bsp_rtc.h"
#include "bsp_uart.h"
#include "app_alarm.h"
#include "app_cmd.h"
#include <stdio.h>

/* ---------------- 外设句柄（BSP 模块 extern 引用） ---------------- */
SPI_HandleTypeDef   hspi1;
ADC_HandleTypeDef   hadc1;
UART_HandleTypeDef  huart1;

static void SystemClock_Config(void);
static void MX_GPIO_Init(void);
static void MX_SPI1_Init(void);
static void MX_ADC1_Init(void);
static void MX_USART1_UART_Init(void);

static void Error_Handler(void)
{
    /* 初始化失败：LED 快闪 */
    HAL_GPIO_WritePin(GPIOC, GPIO_PIN_13, GPIO_PIN_SET);
    while (1) {
        HAL_GPIO_TogglePin(GPIOC, GPIO_PIN_13);
        HAL_Delay(100);
    }
}

/* ---------------- 时钟：HSE 8MHz -> PLL x9 -> 72MHz ---------------- */
static void SystemClock_Config(void)
{
    RCC_OscInitTypeDef osc = {0};
    osc.OscillatorType = RCC_OSCILLATORTYPE_HSE;
    osc.HSEState = RCC_HSE_ON;
    osc.PLL.PLLState = RCC_PLL_ON;
    osc.PLL.PLLSource = RCC_PLLSOURCE_HSE;
    osc.PLL.PLLMUL = RCC_PLL_MUL9;
    if (HAL_RCC_OscConfig(&osc) != HAL_OK) {
        Error_Handler();
    }

    RCC_ClkInitTypeDef clk = {0};
    clk.ClockType = RCC_CLOCKTYPE_HCLK | RCC_CLOCKTYPE_SYSCLK |
                    RCC_CLOCKTYPE_PCLK1 | RCC_CLOCKTYPE_PCLK2;
    clk.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
    clk.AHBCLKDivider = RCC_SYSCLK_DIV1;
    clk.APB1CLKDivider = RCC_HCLK_DIV2;         /* 36MHz */
    clk.APB2CLKDivider = RCC_HCLK_DIV1;         /* 72MHz */
    if (HAL_RCC_ClockConfig(&clk, FLASH_LATENCY_2) != HAL_OK) {
        Error_Handler();
    }
}

/* ---------------- 外设初始化 ---------------- */
static void MX_GPIO_Init(void)
{
    GPIO_InitTypeDef g = {0};

    __HAL_RCC_GPIOA_CLK_ENABLE();
    __HAL_RCC_GPIOB_CLK_ENABLE();
    __HAL_RCC_GPIOC_CLK_ENABLE();

    HAL_GPIO_WritePin(GPIOA, GPIO_PIN_4, GPIO_PIN_SET);     /* W25Q64 CS 初始高 */
    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_12, GPIO_PIN_SET);    /* 蜂鸣器初始关（低电平触发，先拉高） */
    HAL_GPIO_WritePin(GPIOC, GPIO_PIN_13, GPIO_PIN_SET);    /* LED 初始灭（低电平亮） */

    g.Pin = GPIO_PIN_4;
    g.Mode = GPIO_MODE_OUTPUT_PP;
    g.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(GPIOA, &g);

    g.Pin = GPIO_PIN_12;
    g.Mode = GPIO_MODE_OUTPUT_PP;
    g.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(GPIOB, &g);

    g.Pin = GPIO_PIN_13;
    g.Mode = GPIO_MODE_OUTPUT_PP;
    g.Speed = GPIO_SPEED_FREQ_LOW;              /* PC13 限速 2MHz */
    HAL_GPIO_Init(GPIOC, &g);

    /* PA2/PB11 按键：内部上拉输入（低电平有效），由 bsp_key_init 完成 */
}

static void MX_SPI1_Init(void)
{
    hspi1.Instance = SPI1;
    hspi1.Init.Mode = SPI_MODE_MASTER;
    hspi1.Init.Direction = SPI_DIRECTION_2LINES;
    hspi1.Init.DataSize = SPI_DATASIZE_8BIT;
    hspi1.Init.CLKPolarity = SPI_POLARITY_LOW;
    hspi1.Init.CLKPhase = SPI_PHASE_1EDGE;
    hspi1.Init.NSS = SPI_NSS_SOFT;
    hspi1.Init.BaudRatePrescaler = SPI_BAUDRATEPRESCALER_32; /* 2.25MHz，杜邦线走线更稳 */
    hspi1.Init.FirstBit = SPI_FIRSTBIT_MSB;
    hspi1.Init.TIMode = SPI_TIMODE_DISABLE;
    hspi1.Init.CRCCalculation = SPI_CRCCALCULATION_DISABLE;
    hspi1.Init.CRCPolynomial = 10;
    if (HAL_SPI_Init(&hspi1) != HAL_OK) {
        Error_Handler();
    }
}

static void MX_ADC1_Init(void)
{
    hadc1.Instance = ADC1;
    hadc1.Init.ScanConvMode = ADC_SCAN_DISABLE;
    hadc1.Init.ContinuousConvMode = DISABLE;
    hadc1.Init.DiscontinuousConvMode = DISABLE;
    hadc1.Init.ExternalTrigConv = ADC_SOFTWARE_START;
    hadc1.Init.DataAlign = ADC_DATAALIGN_RIGHT;
    hadc1.Init.NbrOfConversion = 1;
    if (HAL_ADC_Init(&hadc1) != HAL_OK) {
        Error_Handler();
    }

    ADC_ChannelConfTypeDef cfg = {0};
    cfg.Channel = ADC_CHANNEL_0;                /* PA0 */
    cfg.Rank = 1;
    cfg.SamplingTime = ADC_SAMPLETIME_239CYCLES_5;  /* 光敏高阻源取最大采样时间 */
    if (HAL_ADC_ConfigChannel(&hadc1, &cfg) != HAL_OK) {
        Error_Handler();
    }
}

static void MX_USART1_UART_Init(void)
{
    huart1.Instance = USART1;
    huart1.Init.BaudRate = 115200;
    huart1.Init.WordLength = UART_WORDLENGTH_8B;
    huart1.Init.StopBits = UART_STOPBITS_1;
    huart1.Init.Parity = UART_PARITY_NONE;
    huart1.Init.Mode = UART_MODE_TX_RX;
    huart1.Init.HwFlowCtl = UART_HWCONTROL_NONE;
    if (HAL_UART_Init(&huart1) != HAL_OK) {
        Error_Handler();
    }
}

/* ---------------- 主函数 ---------------- */
int main(void)
{
    HAL_Init();
    SystemClock_Config();
    MX_GPIO_Init();
    MX_SPI1_Init();
    MX_ADC1_Init();
    MX_USART1_UART_Init();

    bsp_sys_init();
    bsp_uart_init();

    printf("\r\n=== Smart Anti-Theft Alarm System ===\r\n");
    printf("SYSCLK 72MHz\r\n");

    bsp_oled_init();
    printf("OLED init done\r\n");

    if (bsp_mpu6500_init() != 0) {
        printf("WARN: MPU6500 not found (check I2C wiring)\r\n");
    } else {
        printf("MPU6500 found, WHO_AM_I=0x%02X\r\n", (unsigned)bsp_mpu6500_who());
    }
    bsp_key_init();
    bsp_buzzer_init();
    bsp_light_init();

    if (bsp_w25q64_init() != 0) {
        printf("WARN: W25Q64 ID mismatch, id=0x%06lX\r\n",
               (unsigned long)bsp_w25q64_read_id());
    } else {
        printf("W25Q64 id=0x%06lX\r\n", (unsigned long)bsp_w25q64_read_id());
    }
    int recs = bsp_record_init();
    printf("record area: %d record(s), next seq=%lu\r\n",
           recs, (unsigned long)bsp_record_next_seq());

    bsp_rtc_init();
    printf("RTC clock src: %s, time %s\r\n",
           bsp_rtc_clock_src(),
           bsp_rtc_time_valid() ? "valid" : "NOT SET (use 'T 2026-08-14 12:00:05')");

    app_alarm_init();
    app_cmd_init();
    printf("ready.\r\n");

    while (1) {
        if (bsp_sys_tick10ms()) {
            bsp_key_scan10ms();
            bsp_buzzer_scan10ms();
            app_alarm_loop10ms();
            app_cmd_loop();
        }
        if (bsp_sys_tick50ms()) {
            bsp_mpu6500_scan50ms();
        }
        if (bsp_sys_tick100ms()) {
            bsp_light_scan100ms();
        }
        if (bsp_sys_tick200ms()) {
            app_alarm_loop200ms();
        }
        if (bsp_sys_tick1s()) {
            app_alarm_loop1s();
        }
    }
}
