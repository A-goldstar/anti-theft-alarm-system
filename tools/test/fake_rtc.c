/* fake_rtc.c -- 宿主机测试用：bsp_rtc 桩（固定时间，有效） */
#include "bsp_rtc.h"

static uint8_t s_valid = 1;

void bsp_rtc_get(bsp_datetime_t *dt)
{
    dt->year = 2026;
    dt->mon = 8;
    dt->day = 14;
    dt->hour = 10;
    dt->min = 30;
    dt->sec = 0;
}

uint8_t bsp_rtc_time_valid(void)
{
    return s_valid;
}
