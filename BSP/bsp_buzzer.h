/* bsp_buzzer.h -- 有源蜂鸣器（PB12，GPIO 电平控制，低电平触发响） */
#ifndef __BSP_BUZZER_H
#define __BSP_BUZZER_H

#include <stdint.h>

#define BZ_OFF      0   /* 静音 */
#define BZ_CONT     1   /* 持续响 */
#define BZ_PULSE    2   /* 200ms 响 / 200ms 停 */

void bsp_buzzer_init(void);
void bsp_buzzer_set(uint8_t pattern);
uint8_t bsp_buzzer_pattern(void);
void bsp_buzzer_scan10ms(void);     /* 驱动 PULSE 波形 */

#endif /* __BSP_BUZZER_H */
