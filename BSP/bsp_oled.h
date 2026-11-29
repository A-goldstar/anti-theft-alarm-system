/* bsp_oled.h -- SSD1306 0.96寸 I2C OLED 驱动
 * （128x64；PB8=SCL, PB9=SDA 软件 I2C，与 MPU6500 共用总线） */
#ifndef __BSP_OLED_H
#define __BSP_OLED_H

#include <stdint.h>
#include "bsp_font.h"

#define OLED_I2C_ADDR   0x3C        /* 部分模块为 0x3D，以实测为准 */
#define OLED_WIDTH      128
#define OLED_HEIGHT     64
#define OLED_PAGES      8           /* 64/8 */

void    bsp_oled_init(void);                                  /* 初始化序列 + 清屏 */
void    bsp_oled_clear(void);                                 /* 清显存（不刷屏） */
void    bsp_oled_flush(void);                                 /* 显存全量刷到屏幕 */

uint8_t bsp_oled_show_ascii(uint8_t x, uint8_t y, const char *s); /* 8x16 ASCII，返回结束 x */
uint8_t bsp_oled_show_ascii6(uint8_t x, uint8_t y, const char *s);/* 6x8 ASCII */
uint8_t bsp_oled_show_cn(uint8_t x, uint8_t y, CN_ID_t id);       /* 16x16 单字，返回结束 x */
uint8_t bsp_oled_show_cns(uint8_t x, uint8_t y, const CN_ID_t *ids, uint8_t n);
void    bsp_oled_show_num(uint8_t x, uint8_t y, uint32_t v, uint8_t w); /* 8x16 十进制，前导 0 */

#endif /* __BSP_OLED_H */
