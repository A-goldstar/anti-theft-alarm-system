/* bsp_light.h -- 光敏电阻开门检测（ADC1_IN0/PA0）。
 * 双阈值滞回：亮度越过 OPEN_TH 判开门，低于 CLOSE_TH 判关门；
 * 连续 3 次采样越过对侧阈值才翻转（抗抖动）。
 *
 * 光敏极性：不同模块的 AO 输出方向相反，用 LIGHT_BRIGHT_UP 选择：
 *   1 = 越亮 ADC 越大（分压：3.3V—光敏—PA0—10k—GND）
 *   0 = 越亮 ADC 越小（多数光敏模块的 AO 输出，本项目实测属于这种）
 * 两个阈值都按"归一化亮度"（bsp_light_brightness()，0..4095，越亮越大）配置，
 * 与极性无关，标定时看串口 'l' 打印的 bright 列即可。 */
#ifndef __BSP_LIGHT_H
#define __BSP_LIGHT_H

#include <stdint.h>

#define LIGHT_BRIGHT_UP 0       /* 1=越亮值越大；0=越亮值越小（常见模块） */

/* 阈值：按现场标定（串口 'l' 的 bright 列）。实测暗 736 / 亮 3471，
 * 取 OPEN=2500、CLOSE=1500，滞回区 1000。 */
#define LIGHT_TH_OPEN   2500    /* 开门（亮）阈值 */
#define LIGHT_TH_CLOSE  2000    /* 关门（暗）阈值，与 OPEN 之间为滞回区 */

void     bsp_light_init(void);
void     bsp_light_scan100ms(void);          /* 100ms 周期调用 */
uint16_t bsp_light_raw(void);                /* 最新原始 ADC（标定参考） */
uint16_t bsp_light_brightness(void);         /* 归一化亮度（越亮越大，标定用） */
uint8_t  bsp_light_is_open(void);            /* 当前门态：1=开 */
uint8_t  bsp_light_get_trigger(void);        /* 查询并清除"关门->开门"上升沿 */
uint8_t  bsp_light_get_close_trigger(void);  /* 查询并清除"开门->关门"下降沿 */

#endif /* __BSP_LIGHT_H */
