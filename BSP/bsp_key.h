/* bsp_key.h -- 2 个独立按键（PA2=KEY1, PB11=KEY2，内部上拉，按下接 GND 低电平） */
#ifndef __BSP_KEY_H
#define __BSP_KEY_H

#include <stdint.h>

#define KEY_EV_KEY1_PRESS  0x01
#define KEY_EV_KEY1_LONG   0x02
#define KEY_EV_KEY2_PRESS  0x04
#define KEY_EV_KEY2_LONG   0x08

void    bsp_key_init(void);
void    bsp_key_scan10ms(void);                 /* 每 10ms 调用 */
uint8_t bsp_key_get_event(void);                /* 返回并清除事件位掩码 */
uint8_t bsp_key_levels(void);                   /* 调试：bit0=PA2 bit1=PB11 bit2=PB0 bit3=PB10；1=高(未按) */
uint16_t bsp_key_press_count(uint8_t i);        /* 调试：累计短按事件数（0=KEY1, 1=KEY2） */

#endif /* __BSP_KEY_H */
