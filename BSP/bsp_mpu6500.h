/* bsp_mpu6500.h -- MPU6500 加速度读取 + 移动检测
 * （PB8/PB9 软件 I2C，与 OLED 共用总线；地址 0x68/0x69 自动扫描；
 *   按 WHO_AM_I 兼容 6050/9250/9255 同族芯片） */
#ifndef __BSP_MPU6500_H
#define __BSP_MPU6500_H

#include <stdint.h>

int     bsp_mpu6500_init(void);       /* 0 = 成功 */
void    bsp_mpu6500_scan50ms(void);   /* 50ms 周期调用：读加速度，更新移动判定 */
uint8_t bsp_mpu6500_moved(void);      /* 查询并清除移动标志（连续 2 次采样偏离） */
uint8_t bsp_mpu6500_quiet(void);      /* 最近 3 次采样均正常（供重新布防判定） */
void    bsp_mpu6500_get_accel(float *ax, float *ay, float *az); /* 单位 g */
float   bsp_mpu6500_norm_g(void);     /* 当前模长(g)，标定打印用 */
uint8_t bsp_mpu6500_who(void);        /* WHO_AM_I 实测值（0x70=6500，0x71=9250…） */

#endif /* __BSP_MPU6500_H */
