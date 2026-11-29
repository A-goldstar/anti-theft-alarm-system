/* bsp_buzzer.c -- 有源蜂鸣器：通电即响，仅电平控制。
 * 本模块为【低电平触发】：PB12 输出低 = 响，高 = 停。
 * 若换成高电平触发的驱动电路（如 S8050 NPN 基极驱动），把下面两个宏对调即可。
 * PULSE 波形（200ms 响/200ms 停）由 scan10ms 基于 HAL_GetTick 生成，
 * 主循环偶发阻塞（扇区擦除）最多造成一个周期抖动，不影响功能。 */
#include "bsp_buzzer.h"
#include "stm32f1xx_hal.h"

#define BUZZER_PORT     GPIOB
#define BUZZER_PIN      GPIO_PIN_12

#define BZ_LEVEL_ON     GPIO_PIN_RESET  /* 低电平触发 */
#define BZ_LEVEL_OFF    GPIO_PIN_SET

static uint8_t s_pattern = BZ_OFF;

void bsp_buzzer_init(void)
{
    GPIO_InitTypeDef g;
    g.Pin = BUZZER_PIN;
    g.Mode = GPIO_MODE_OUTPUT_PP;
    g.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(BUZZER_PORT, &g);
    HAL_GPIO_WritePin(BUZZER_PORT, BUZZER_PIN, BZ_LEVEL_OFF);
}

void bsp_buzzer_set(uint8_t pattern)
{
    s_pattern = pattern;
}

uint8_t bsp_buzzer_pattern(void)
{
    return s_pattern;
}

void bsp_buzzer_scan10ms(void)
{
    uint8_t on = 0;
    if (s_pattern == BZ_CONT) {
        on = 1;
    } else if (s_pattern == BZ_PULSE) {
        on = ((HAL_GetTick() / 200) & 1) ? 1 : 0;
    }
    HAL_GPIO_WritePin(BUZZER_PORT, BUZZER_PIN, on ? BZ_LEVEL_ON : BZ_LEVEL_OFF);
}
