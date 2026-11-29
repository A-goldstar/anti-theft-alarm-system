/* bsp_soft_i2c.h -- PB8/PB9 软件 I2C 总线（开漏 + 模块上拉，约 250kHz）。
 * OLED(0x3C) 与 MPU6500(0x68/0x69) 共用此总线；只在主循环内顺序调用，无中断竞争。 */
#ifndef __BSP_SOFT_I2C_H
#define __BSP_SOFT_I2C_H

#include <stdint.h>

void    bsp_i2c_init(void);          /* GPIO/DWT 初始化，可重复调用 */

/* 寄存器式读写（与 HAL_I2C_Mem_Write/Mem_Read 同义：先写 reg，再连续读写 len 字节） */
uint8_t bsp_i2c_write(uint8_t addr7, uint8_t reg, const uint8_t *buf, uint16_t len); /* 0=OK */
uint8_t bsp_i2c_read(uint8_t addr7, uint8_t reg, uint8_t *buf, uint16_t len);        /* 0=OK */

void    bsp_i2c_bus_recover(void);   /* 总线挂死恢复：9 个时钟脉冲 + STOP */

#endif /* __BSP_SOFT_I2C_H */
