/* bsp_soft_i2c.c -- PB8=SCL / PB9=SDA 软件（位操作）I2C 主机。
 * 为什么不用硬件 I2C：F103 的 I2C1 在 PB6/PB7，重映射到 PB8/PB9 是全局的，且依赖
 * CubeMX 生成的 MspInit 引脚配置；本工程 OLED 与 MPU6500 同挂 PB8/PB9，用 GPIO
 * 模拟时序最省事、完全自包含。
 * 时序：半周期 2us（约 250kHz）；DWT 周期计数器延时（不可用时退回 NOP 循环）。
 * 并发：OLED 刷屏与 MPU 采样都在主循环内顺序调用，不需要互斥。
 */
#include "bsp_soft_i2c.h"
#include "stm32f1xx_hal.h"

#define I2C_SCL_PIN   GPIO_PIN_8
#define I2C_SDA_PIN   GPIO_PIN_9
#define I2C_HALF_US   2             /* 半周期 us（约 250kHz，杜邦线留裕量） */

/* DWT 周期计数器（Cortex-M3 内核寄存器，绕开 CMSIS 依赖） */
#define DWT_CTRL      (*(volatile uint32_t *)0xE0001000UL)
#define DWT_CYCCNT    (*(volatile uint32_t *)0xE0001004UL)
#define DEMCR         (*(volatile uint32_t *)0xE000EDFCUL)

static uint8_t s_dwt_ok;

static void i2c_delay(void)
{
    if (s_dwt_ok) {
        uint32_t start = DWT_CYCCNT;
        while ((uint32_t)(DWT_CYCCNT - start) < I2C_HALF_US * 72UL) {   /* 72MHz */
        }
    } else {
        for (volatile uint32_t i = 0; i < 24; i++) {                   /* 约 2us */
        }
    }
}

static void scl_set(uint8_t hi)
{
    HAL_GPIO_WritePin(GPIOB, I2C_SCL_PIN, hi ? GPIO_PIN_SET : GPIO_PIN_RESET);
}

static void sda_set(uint8_t hi)
{
    HAL_GPIO_WritePin(GPIOB, I2C_SDA_PIN, hi ? GPIO_PIN_SET : GPIO_PIN_RESET);
}

static uint8_t sda_get(void)
{
    return HAL_GPIO_ReadPin(GPIOB, I2C_SDA_PIN) == GPIO_PIN_SET ? 1 : 0;
}

void bsp_i2c_init(void)
{
    __HAL_RCC_GPIOB_CLK_ENABLE();
    GPIO_InitTypeDef g = {0};
    g.Pin = I2C_SCL_PIN | I2C_SDA_PIN;
    g.Mode = GPIO_MODE_OUTPUT_OD;       /* 开漏；上拉由 OLED/MPU 模块提供 */
    g.Speed = GPIO_SPEED_FREQ_HIGH;
    HAL_GPIO_Init(GPIOB, &g);
    sda_set(1);                         /* 空闲（SDA 先于 SCL 抬高，不会误触发 START） */
    scl_set(1);

    DEMCR |= (1UL << 24);               /* TRCENA：使能 DWT 访问 */
    DWT_CYCCNT = 0;
    DWT_CTRL |= 1UL;                    /* CYCCNT 计数使能 */
    uint32_t t0 = DWT_CYCCNT;
    for (volatile uint32_t i = 0; i < 100; i++) {
    }
    s_dwt_ok = (DWT_CYCCNT != t0) ? 1 : 0;  /* 个别克隆芯片 DWT 不计数，退回 NOP 延时 */
}

static void i2c_start(void)
{
    sda_set(1);
    i2c_delay();
    scl_set(1);
    i2c_delay();
    sda_set(0);                         /* SCL 高时 SDA 下降沿 = START */
    i2c_delay();
    scl_set(0);
}

static void i2c_stop(void)
{
    sda_set(0);
    i2c_delay();
    scl_set(1);
    i2c_delay();
    sda_set(1);                         /* SCL 高时 SDA 上升沿 = STOP */
    i2c_delay();
}

static uint8_t i2c_write_byte(uint8_t b)
{
    for (uint8_t i = 0; i < 8; i++) {
        sda_set((b & 0x80) != 0);
        i2c_delay();
        scl_set(1);
        i2c_delay();
        scl_set(0);
        b <<= 1;
    }
    sda_set(1);                         /* 释放 SDA 读 ACK */
    i2c_delay();
    scl_set(1);
    i2c_delay();
    uint8_t nack = sda_get();
    scl_set(0);
    i2c_delay();
    return nack;                        /* 0 = 收到 ACK */
}

static uint8_t i2c_read_byte(uint8_t ack)
{
    uint8_t b = 0;
    sda_set(1);                         /* 释放 SDA，由从机驱动 */
    for (uint8_t i = 0; i < 8; i++) {
        b <<= 1;
        i2c_delay();
        scl_set(1);
        i2c_delay();
        b |= sda_get();
        scl_set(0);
    }
    sda_set(ack ? 0 : 1);               /* 最后一字节回 NACK 告诉从机收尾 */
    i2c_delay();
    scl_set(1);
    i2c_delay();
    scl_set(0);
    sda_set(1);
    i2c_delay();
    return b;
}

uint8_t bsp_i2c_write(uint8_t addr7, uint8_t reg, const uint8_t *buf, uint16_t len)
{
    i2c_start();
    if (i2c_write_byte((uint8_t)(addr7 << 1)) ||
        i2c_write_byte(reg)) {
        i2c_stop();
        return 1;
    }
    while (len--) {
        if (i2c_write_byte(*buf++)) {
            i2c_stop();
            return 1;
        }
    }
    i2c_stop();
    return 0;
}

uint8_t bsp_i2c_read(uint8_t addr7, uint8_t reg, uint8_t *buf, uint16_t len)
{
    i2c_start();
    if (i2c_write_byte((uint8_t)(addr7 << 1)) ||
        i2c_write_byte(reg)) {
        i2c_stop();
        return 1;
    }
    i2c_start();                        /* 重复 START 后切换读方向 */
    if (i2c_write_byte((uint8_t)((addr7 << 1) | 1))) {
        i2c_stop();
        return 1;
    }
    while (len) {
        *buf++ = i2c_read_byte(len > 1 ? 1 : 0);
        len--;
    }
    i2c_stop();
    return 0;
}

void bsp_i2c_bus_recover(void)
{
    /* 从机若卡在输出 0 位的读状态，会一直拉低 SDA；连续 9 个时钟脉冲可让其
     * 把剩余位吐完并释放总线，再补一个 STOP。 */
    sda_set(1);
    for (uint8_t i = 0; i < 9; i++) {
        scl_set(0);
        i2c_delay();
        scl_set(1);
        i2c_delay();
    }
    i2c_stop();
}
