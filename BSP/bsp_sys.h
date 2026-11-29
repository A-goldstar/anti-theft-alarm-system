/* bsp_sys.h -- 软件节拍调度（消费式，主循环阻塞后节拍不堆积） */
#ifndef __BSP_SYS_H
#define __BSP_SYS_H

#include <stdint.h>

void    bsp_sys_init(void);        /* 复位各节拍计数器，main 调用一次 */
uint8_t bsp_sys_tick10ms(void);    /* 距上次消费 >= 10ms 返回 1 */
uint8_t bsp_sys_tick50ms(void);
uint8_t bsp_sys_tick100ms(void);
uint8_t bsp_sys_tick200ms(void);
uint8_t bsp_sys_tick500ms(void);
uint8_t bsp_sys_tick1s(void);

#endif /* __BSP_SYS_H */
