/* bsp_mpu6500.c -- 移动检测原理：
 * 柜子被拿起/搬动时姿态改变，三轴加速度模长偏离 1g。
 * 判据（±2g 量程，16384 LSB/g，用平方比较避免 sqrt）：
 *   mag2 < (G-T)^2 或 mag2 > (G+T)^2  连续 2 次采样 → 移动。
 * 上电后丢弃前 4 个采样；I2C 连续 5 次失败自动做 9 时钟脉冲总线恢复。
 * 总线：PB8/PB9 软件 I2C（与 OLED 共用，见 bsp_soft_i2c.c）。
 *
 * MPU6500 与 MPU6050 的差异（驱动按 WHO_AM_I 自适应）：
 *  - WHO_AM_I：6050=0x68，6500=0x70，9250=0x71，9255=0x73
 *    （市面上不少"MPU6500"模块实为 MPU9250，寄存器兼容，直接可用）。
 *  - 加速度配置寄存器两者都是 0x1C；6500 家族另有 0x1D=ACCEL_CONFIG_2（加速度 DLPF），
 *    6050 无此寄存器（跳过）。
 *  - 6500 唤醒后 CLKSEL=1（自动选 PLL）为官方推荐；加速度数据寄存器 0x3B 起完全一致。
 */
#include "bsp_mpu6500.h"
#include "bsp_soft_i2c.h"
#include "stm32f1xx_hal.h"
#include <math.h>

#define MPU_WHO_AM_I      0x75
#define MPU_SMPLRT_DIV    0x19
#define MPU_CONFIG        0x1A
#define MPU_GYRO_CONFIG   0x1B
#define MPU_ACCEL_CONFIG  0x1C
#define MPU_ACCEL_CONFIG2 0x1D    /* 仅 6500 家族（6050 无此寄存器） */
#define MPU_PWR_MGMT_1    0x6B
#define MPU_ACCEL_XOUT_H  0x3B

#define WHO_6050  0x68
#define WHO_6500  0x70
#define WHO_9250  0x71
#define WHO_9255  0x73

#define MOTION_TH_G     0.15f       /* 阈值（g） */
#define G_LSB           16384.0f    /* ±2g */
#define DISCARD_SAMPLES 4           /* 上电丢弃采样数 */
#define I2C_ERR_LIMIT   5           /* 连续失败上限 */

static uint8_t s_addr;
static uint8_t s_who;
static uint8_t s_moved;
static uint8_t s_quiet3;
static uint8_t s_discard;
static uint8_t s_i2c_err;
static int16_t s_acc[3];
static float s_norm_g = 1.0f;

static uint8_t reg_read(uint8_t reg, uint8_t *buf, uint8_t len)
{
    return bsp_i2c_read(s_addr, reg, buf, len);
}

static uint8_t reg_write(uint8_t reg, uint8_t val)
{
    return bsp_i2c_write(s_addr, reg, &val, 1);
}

/* 连续失败后拉 9 个时钟脉冲帮从机退出挂死的读状态（杜邦线/热插拔常见） */
static void i2c_recover(void)
{
    bsp_i2c_bus_recover();
    s_i2c_err = 0;
}

static uint8_t who_valid(uint8_t who)
{
    return who == WHO_6050 || who == WHO_6500 || who == WHO_9250 || who == WHO_9255;
}

int bsp_mpu6500_init(void)
{
    uint8_t who;
    uint8_t try_addr = 0x68;        /* AD0=GND 默认；部分模块悬空漂移，扫描 0x69 */

    bsp_i2c_init();                 /* 与 OLED 共用同一总线，重复初始化无害 */
    s_addr = try_addr;
    if (reg_read(MPU_WHO_AM_I, &who, 1) || !who_valid(who)) {
        s_addr = 0x69;
        if (reg_read(MPU_WHO_AM_I, &who, 1) || !who_valid(who)) {
            return -1;
        }
    }
    s_who = who;

    reg_write(MPU_PWR_MGMT_1, 0x80);    /* 复位 */
    HAL_Delay(100);
    reg_write(MPU_PWR_MGMT_1, 0x01);    /* 唤醒，CLKSEL=1 自动选 PLL（6500 官方推荐） */
    HAL_Delay(100);                     /* 上电稳定（约 200ms） */
    reg_write(MPU_SMPLRT_DIV, 0x09);    /* 100Hz 采样 */
    reg_write(MPU_CONFIG, 0x03);        /* DLPF 41Hz（6500 家族：陀螺带宽） */
    reg_write(MPU_GYRO_CONFIG, 0x00);   /* ±250dps */
    reg_write(MPU_ACCEL_CONFIG, 0x00);  /* ±2g（6050/6500 同寄存器） */
    if (s_who != WHO_6050) {
        reg_write(MPU_ACCEL_CONFIG2, 0x03); /* 6500 家族：加速度 DLPF 41Hz */
    }

    s_moved = 0;
    s_quiet3 = 0;
    s_discard = DISCARD_SAMPLES;
    s_i2c_err = 0;
    return 0;
}

void bsp_mpu6500_scan50ms(void)
{
    uint8_t buf[6];
    if (reg_read(MPU_ACCEL_XOUT_H, buf, 6)) {
        if (++s_i2c_err >= I2C_ERR_LIMIT) {
            i2c_recover();
        }
        return;
    }
    s_i2c_err = 0;

    s_acc[0] = (int16_t)((buf[0] << 8) | buf[1]);
    s_acc[1] = (int16_t)((buf[2] << 8) | buf[3]);
    s_acc[2] = (int16_t)((buf[4] << 8) | buf[5]);

    if (s_discard > 0) {            /* 丢弃上电初期不稳定采样 */
        s_discard--;
        return;
    }

    float ax = s_acc[0] / G_LSB;
    float ay = s_acc[1] / G_LSB;
    float az = s_acc[2] / G_LSB;
    float mag2 = ax * ax + ay * ay + az * az;
    s_norm_g = sqrtf(mag2);

    static uint8_t strike;
    if (mag2 < (1.0f - MOTION_TH_G) * (1.0f - MOTION_TH_G) ||
        mag2 > (1.0f + MOTION_TH_G) * (1.0f + MOTION_TH_G)) {
        if (++strike >= 2) {
            s_moved = 1;
        }
    } else {
        strike = 0;
    }

    /* 最近 3 次采样是否全部正常（重新布防判定用） */
    static uint8_t quiet_cnt;
    if (strike == 0) {
        if (++quiet_cnt >= 3) {
            s_quiet3 = 1;
        }
    } else {
        quiet_cnt = 0;
        s_quiet3 = 0;
    }
}

uint8_t bsp_mpu6500_moved(void)
{
    uint8_t m = s_moved;
    s_moved = 0;
    return m;
}

uint8_t bsp_mpu6500_quiet(void)
{
    return s_quiet3;
}

void bsp_mpu6500_get_accel(float *ax, float *ay, float *az)
{
    *ax = s_acc[0] / G_LSB;
    *ay = s_acc[1] / G_LSB;
    *az = s_acc[2] / G_LSB;
}

float bsp_mpu6500_norm_g(void)
{
    return s_norm_g;
}

uint8_t bsp_mpu6500_who(void)
{
    return s_who;
}
