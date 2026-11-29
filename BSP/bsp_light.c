/* bsp_light.c -- 光敏分压经 ADC 采样（12 位，239.5 周期采样时间适配高阻源）。
 * 8 次转换取均值滤波；上电首个状态只记录不触发。
 * 注意：夜间开门若室内无光照变化则无法检测（光敏的固有局限，README 已说明）。 */
#include "bsp_light.h"
#include "stm32f1xx_hal.h"

extern ADC_HandleTypeDef hadc1;

#define LIGHT_SAMPLES   8           /* 均值采样数 */
#define FLIP_COUNT      3           /* 连续 3 次越过对侧阈值才翻转 */

typedef enum {
    LIGHT_CLOSED,
    LIGHT_OPEN
} light_state_t;

static light_state_t s_state = LIGHT_CLOSED;
static uint8_t s_flip_cnt;
static uint16_t s_raw;
static uint8_t s_first = 1;
static uint8_t s_trigger;           /* 关门->开门 上升沿 */
static uint8_t s_close_trigger;     /* 开门->关门 下降沿 */

void bsp_light_init(void)
{
    s_state = LIGHT_CLOSED;
    s_flip_cnt = 0;
    s_raw = 0;
    s_first = 1;
    s_trigger = 0;
    s_close_trigger = 0;
}

uint16_t bsp_light_raw(void)
{
    return s_raw;
}

static uint16_t light_sample(void)
{
    uint32_t sum = 0;
    for (uint8_t i = 0; i < LIGHT_SAMPLES; i++) {
        HAL_ADC_Start(&hadc1);
        if (HAL_ADC_PollForConversion(&hadc1, 10) == HAL_OK) {
            sum += HAL_ADC_GetValue(&hadc1);
        }
        HAL_ADC_Stop(&hadc1);
    }
    return (uint16_t)(sum / LIGHT_SAMPLES);
}

/* 归一化成"越亮值越大"，阈值统一按亮度语义配置（见 LIGHT_BRIGHT_UP） */
static uint16_t bright_of(uint16_t raw)
{
#if LIGHT_BRIGHT_UP
    return raw;
#else
    return (uint16_t)(4095U - raw);
#endif
}

uint16_t bsp_light_brightness(void)
{
    return bright_of(s_raw);
}

void bsp_light_scan100ms(void)
{
    s_raw = light_sample();
    uint16_t b = bright_of(s_raw);      /* 越亮越大，方便统一阈值 */

    if (s_first) {                  /* 首个状态只记录，不触发 */
        s_first = 0;
        s_state = (b > LIGHT_TH_OPEN) ? LIGHT_OPEN : LIGHT_CLOSED;
        return;
    }

    light_state_t want;
    if (s_state == LIGHT_CLOSED) {
        want = (b > LIGHT_TH_OPEN) ? LIGHT_OPEN : LIGHT_CLOSED;
    } else {
        want = (b < LIGHT_TH_CLOSE) ? LIGHT_CLOSED : LIGHT_OPEN;
    }

    if (want == s_state) {
        s_flip_cnt = 0;
    } else if (++s_flip_cnt >= FLIP_COUNT) {
        s_state = want;
        s_flip_cnt = 0;
        if (s_state == LIGHT_OPEN) {
            s_trigger = 1;
        } else {
            s_close_trigger = 1;
        }
    }
}

uint8_t bsp_light_is_open(void)
{
    return (s_state == LIGHT_OPEN) ? 1 : 0;
}

uint8_t bsp_light_get_trigger(void)
{
    uint8_t t = s_trigger;
    s_trigger = 0;
    return t;
}

uint8_t bsp_light_get_close_trigger(void)
{
    uint8_t t = s_close_trigger;
    s_close_trigger = 0;
    return t;
}
