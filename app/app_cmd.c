/* app_cmd.c -- 串口命令：
 *   h                 帮助
 *   r                 打印最近 50 条记录（新在前）
 *   R                 打印全部记录（最多 8192 条，耗时，勿在报警中操作）
 *   T 2026-08-14 12:00:05   设置 RTC 时间
 *   m                 开/关 500ms 周期打印 MPU6500 模长(g)（移动阈值标定）
 *   l                 开/关 500ms 周期打印光敏 ADC 值（开门阈值标定）
 *   k                 开/关 500ms 周期打印按键原始电平（按键接线排查）
 *   f                 格式化 W25Q64 记录区（清空全部记录）
 */
#include "app_cmd.h"
#include "bsp_uart.h"
#include "bsp_sys.h"
#include "bsp_rtc.h"
#include "bsp_mpu6500.h"
#include "bsp_light.h"
#include "bsp_key.h"
#include "bsp_flash_record.h"
#include "bsp_w25q64.h"
#include "stm32f1xx_hal.h"
#include <stdio.h>
#include <string.h>

extern SPI_HandleTypeDef hspi1;

static uint8_t s_print_mpu;
static uint8_t s_print_light;
static uint8_t s_print_key;

static void cmd_help(void)
{
    /* 注意：串口文案一律用 ASCII，避免 Keil/ARMCC 对 UTF-8 源码的
     * "invalid multibyte character sequence" 警告与乱码输出。 */
    printf("-- Smart Anti-Theft Alarm System --\r\n"
           "h                    help\r\n"
           "r                    print latest 50 records\r\n"
           "R                    print all records\r\n"
           "T 2026-08-14 12:00:05  set RTC time\r\n"
           "m                    toggle MPU norm print (motion threshold)\r\n"
           "l                    toggle light ADC print (door threshold)\r\n"
           "k                    toggle key raw level print (wiring check)\r\n"
           "w                    dump W25Q64 ID + first record raw bytes\r\n"
           "j                    bit-bang SPI JEDEC ID test (bypass HAL SPI)\r\n"
           "f                    format record area\r\n");
}

static void print_one_rec(const record_t *r)
{
    printf("[%05lu] ", (unsigned long)r->seq);
    if (r->year != 0xFF) {
        printf("%04u-%02u-%02u %02u:%02u:%02u ",
               2000 + r->year, r->mon, r->day, r->hour, r->min, r->sec);
    } else {
        printf("(time unset) ");
    }
    printf("%s\r\n", r->type == REC_TYPE_MOVE ? "MOVE" : "OPEN");
}

static void cmd_records(uint32_t limit)
{
    uint32_t count = bsp_record_count();
    if (count == 0) {
        printf("no records\r\n");
        return;
    }
    printf("total %lu record(s)\r\n", (unsigned long)count);
    uint32_t start = (count > limit) ? count - limit : 0;
    for (uint32_t i = count; i-- > start; ) {       /* 新在前 */
        record_t r;
        if (bsp_record_get_latest(i, &r)) {
            print_one_rec(&r);
        }
    }
}

static void cmd_set_time(const char *line)
{
    unsigned y, mo, d, h, mi, s;
    if (sscanf(line, "T %u-%u-%u %u:%u:%u", &y, &mo, &d, &h, &mi, &s) == 6) {
        if (bsp_rtc_set((uint16_t)y, (uint8_t)mo, (uint8_t)d,
                        (uint8_t)h, (uint8_t)mi, (uint8_t)s)) {
            printf("OK, time set to %u-%02u-%02u %02u:%02u:%02u\r\n",
                   y, mo, d, h, mi, s);
        } else {
            printf("ERR: bad value, use: T 2026-08-14 12:00:05\r\n");
        }
    } else {
        printf("ERR: use: T 2026-08-14 12:00:05\r\n");
    }
}

/* ---------------- 软件 SPI 自检（绕过硬件 SPI） ----------------
 * 把 PA4/PA5/PA7 改成普通 GPIO、PA6 输入，用纯软件时序读 JEDEC ID。
 * 用途：区分"芯片/接线问题"与"硬件 SPI 配置问题"。
 * 测完自动 HAL_SPI_Init 恢复硬件 SPI。 */

static void bb_delay(void)
{
    for (volatile uint32_t i = 0; i < 30; i++) {
    }
}

static uint8_t bb_xfer(uint8_t out)
{
    uint8_t in = 0;
    for (uint8_t b = 0; b < 8; b++) {
        HAL_GPIO_WritePin(GPIOA, GPIO_PIN_7,
                          (out & 0x80U) ? GPIO_PIN_SET : GPIO_PIN_RESET);
        out <<= 1;
        bb_delay();
        HAL_GPIO_WritePin(GPIOA, GPIO_PIN_5, GPIO_PIN_SET);
        bb_delay();
        in = (uint8_t)((in << 1) |
             ((HAL_GPIO_ReadPin(GPIOA, GPIO_PIN_6) == GPIO_PIN_SET) ? 1U : 0U));
        HAL_GPIO_WritePin(GPIOA, GPIO_PIN_5, GPIO_PIN_RESET);
        bb_delay();
    }
    return in;
}

static void cmd_bb_jedec(void)
{
    GPIO_InitTypeDef g = {0};
    uint8_t id[3];

    HAL_SPI_DeInit(&hspi1);                 /* 释放 SPI1，引脚改普通 GPIO */

    g.Pin = GPIO_PIN_4 | GPIO_PIN_5 | GPIO_PIN_7;
    g.Mode = GPIO_MODE_OUTPUT_PP;
    g.Speed = GPIO_SPEED_FREQ_HIGH;
    HAL_GPIO_Init(GPIOA, &g);

    g.Pin = GPIO_PIN_6;
    g.Mode = GPIO_MODE_INPUT;
    g.Pull = GPIO_NOPULL;
    HAL_GPIO_Init(GPIOA, &g);

    HAL_GPIO_WritePin(GPIOA, GPIO_PIN_5, GPIO_PIN_RESET);   /* SCK 低 */
    HAL_GPIO_WritePin(GPIOA, GPIO_PIN_7, GPIO_PIN_RESET);   /* MOSI 低 */
    HAL_GPIO_WritePin(GPIOA, GPIO_PIN_4, GPIO_PIN_RESET);   /* CS 低 */
    bb_delay();

    (void)bb_xfer(0x9F);                    /* JEDEC ID 命令 */
    id[0] = bb_xfer(0xFF);
    id[1] = bb_xfer(0xFF);
    id[2] = bb_xfer(0xFF);

    HAL_GPIO_WritePin(GPIOA, GPIO_PIN_4, GPIO_PIN_SET);     /* CS 高 */
    HAL_SPI_Init(&hspi1);                   /* 恢复硬件 SPI（MspInit 重配引脚） */

    printf("BB JEDEC id=%02X %02X %02X\r\n", id[0], id[1], id[2]);
}

static void cmd_dispatch(const char *line)
{
    if (line[0] == 'h') {
        cmd_help();
    } else if (line[0] == 'r') {
        cmd_records(50);
    } else if (line[0] == 'R') {
        cmd_records(0xFFFFFFFFUL);
    } else if (line[0] == 'T' || line[0] == 't') {
        cmd_set_time(line);
    } else if (line[0] == 'm') {
        s_print_mpu = !s_print_mpu;
        printf("MPU norm print %s\r\n", s_print_mpu ? "ON" : "OFF");
    } else if (line[0] == 'l') {
        s_print_light = !s_print_light;
        printf("light print %s\r\n", s_print_light ? "ON" : "OFF");
    } else if (line[0] == 'k') {
        s_print_key = !s_print_key;
        printf("key raw print %s\r\n", s_print_key ? "ON" : "OFF");
    } else if (line[0] == 'j') {
        cmd_bb_jedec();
    } else if (line[0] == 'w') {
        /* 调试：打印芯片 ID 和第一条记录的原始 16 字节，
         * 用于判断"写没写进去"（全 FF）还是"读回校验错"（数据有但不符）。 */
        uint8_t b[16];
        printf("W25Q64 id=0x%06lX\r\n", (unsigned long)bsp_w25q64_read_id());
        bsp_w25q64_read(0x000000UL, b, 16);
        printf("record[0]:");
        for (uint8_t i = 0; i < 16; i++) {
            printf(" %02X", (unsigned)b[i]);
        }
        printf("\r\n");
    } else if (line[0] == 'f') {
        bsp_record_format();
        printf("record area formatted\r\n");
    } else {
        printf("unknown cmd '%s' (h for help)\r\n", line);
    }
}

void app_cmd_init(void)
{
    s_print_mpu = 0;
    s_print_light = 0;
    s_print_key = 0;
}

void app_cmd_loop(void)
{
    static char line[64];
    if (bsp_uart_get_line(line, sizeof(line))) {
        cmd_dispatch(line);
    }

    if (bsp_sys_tick500ms()) {          /* 连续标定打印 */
        if (s_print_mpu) {
            printf("MPU norm=%.3f g\r\n", (double)bsp_mpu6500_norm_g());
        }
        if (s_print_light) {
            printf("LIGHT raw=%u bright=%u\r\n",
                   bsp_light_raw(), bsp_light_brightness());
        }
        if (s_print_key) {
            uint8_t lv = bsp_key_levels();
            printf("KEY level: PA2=%u PB11=%u | PB0=%u PB10=%u | press: K1=%u K2=%u\r\n",
                   (unsigned)((lv >> 0) & 0x01U), (unsigned)((lv >> 1) & 0x01U),
                   (unsigned)((lv >> 2) & 0x01U), (unsigned)((lv >> 3) & 0x01U),
                   (unsigned)bsp_key_press_count(0), (unsigned)bsp_key_press_count(1));
        }
    }
}
