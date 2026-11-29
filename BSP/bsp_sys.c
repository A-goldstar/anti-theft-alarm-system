/* bsp_sys.c -- 基于 HAL_GetTick 的软件节拍。
 * 采用"消费式"接口：每次返回 1 后把消费时刻更新为当前值，
 * 主循环偶发阻塞（如 W25Q64 扇区擦除约 45ms）不会造成节拍堆积。 */
#include "bsp_sys.h"
#include "stm32f1xx_hal.h"

static uint32_t s_t10, s_t50, s_t100, s_t200, s_t500, s_t1s;

void bsp_sys_init(void)
{
    uint32_t now = HAL_GetTick();
    s_t10 = s_t50 = s_t100 = s_t200 = s_t500 = s_t1s = now;
}

static uint8_t tick_consume(uint32_t *last, uint32_t period)
{
    uint32_t now = HAL_GetTick();
    if ((uint32_t)(now - *last) >= period) {
        *last = now;
        return 1;
    }
    return 0;
}

uint8_t bsp_sys_tick10ms(void)  { return tick_consume(&s_t10,  10); }
uint8_t bsp_sys_tick50ms(void)  { return tick_consume(&s_t50,  50); }
uint8_t bsp_sys_tick100ms(void) { return tick_consume(&s_t100, 100); }
uint8_t bsp_sys_tick200ms(void) { return tick_consume(&s_t200, 200); }
uint8_t bsp_sys_tick500ms(void) { return tick_consume(&s_t500, 500); }
uint8_t bsp_sys_tick1s(void)    { return tick_consume(&s_t1s, 1000); }
