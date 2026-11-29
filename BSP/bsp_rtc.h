/* bsp_rtc.h -- STM32F103 内置 RTC 日历（LSE 优先，起振失败自动回退 LSI） */
#ifndef __BSP_RTC_H
#define __BSP_RTC_H

#include <stdint.h>

typedef struct {
    uint16_t year;          /* 完整年份，如 2026 */
    uint8_t  mon, day, hour, min, sec;
} bsp_datetime_t;

void         bsp_rtc_init(void);
void         bsp_rtc_get(bsp_datetime_t *dt);
int          bsp_rtc_set(uint16_t y, uint8_t mo, uint8_t d,
                         uint8_t h, uint8_t mi, uint8_t s);      /* 1=成功 */
uint8_t      bsp_rtc_time_valid(void);    /* 掉电复位后时间丢失 => 0 */
const char  *bsp_rtc_clock_src(void);     /* "LSE" / "LSI" */

#endif /* __BSP_RTC_H */
