/* bsp_oled.c -- SSD1306 I2C 驱动（128x64，挂 PB8/PB9 软件 I2C 总线，与 MPU6500 共用）。
 * 显存 fb[page][col]，页寻址模式刷屏；显示函数把字模"横展开"写入显存列字节。
 * 中文字模约定（与 tools/gen_font.py 一致）：
 *   glyph[2r]   = 第 r 行左 8 位（col0..7，  MSB=col0）
 *   glyph[2r+1] = 第 r 行右 8 位（col8..15， MSB=col8）
 * 若字形左右镜像调 0xA1/0xA0，上下镜像调 0xC8/0xC0。
 */
#include "bsp_oled.h"
#include "bsp_font.h"
#include "bsp_soft_i2c.h"
#include <stdio.h>

static uint8_t fb[OLED_PAGES][OLED_WIDTH];

/* ---------------- 显示参数（按屏幕体质微调） ---------------- */
/* 对比度 0x00..0xFF：偏大时亮像素会发虚/带光晕，0x7F~0x9F 通常最锐利；
 * 觉得偏暗可加到 0xAF~0xCF，泛白/拖影则降到 0x6F。 */
#define OLED_CONTRAST    0x8F
/* 预充电周期：常见取值 0xF1 或 0x22，观感略有差异，可互换比较 */
#define OLED_PRECHARGE   0xF1
/* VCOMH：0x20/0x30/0x40，越大越亮；泛白或发虚时调小一档 */
#define OLED_VCOMH       0x30

/* SSD1306 控制字节：0x00 = 后续是命令，0x40 = 后续是显存数据 */
static void oled_cmd(uint8_t cmd)
{
    bsp_i2c_write(OLED_I2C_ADDR, 0x00, &cmd, 1);
}

void bsp_oled_init(void)
{
    bsp_i2c_init();

    static const uint8_t init_seq[] = {
        0xAE,             /* 关显示 */
        0xD5, 0x80,       /* 时钟分频 */
        0xA8, 0x3F,       /* 多路 64 */
        0xD3, 0x00,       /* 显示偏移 0 */
        0x40,             /* 起始行 0 */
        0x8D, 0x14,       /* 电荷泵开 */
        0x20, 0x02,       /* 页寻址模式 */
        0xA1,             /* 段重映射（col127<->0，常规模块） */
        0xC8,             /* COM 扫描方向（正常显示方向） */
        0xDA, 0x12,       /* COM 引脚硬件配置 */
        0x81, OLED_CONTRAST,   /* 对比度 */
        0xD9, OLED_PRECHARGE,  /* 预充电周期 */
        0xDB, OLED_VCOMH,      /* VCOMH */
        0xA4,             /* 关闭整屏显示 */
        0xA6,             /* 正常显示（非反显） */
        0xAF              /* 开显示 */
    };
    for (uint8_t i = 0; i < sizeof(init_seq); i++) {
        oled_cmd(init_seq[i]);
    }
    bsp_oled_clear();
    bsp_oled_flush();
}

void bsp_oled_clear(void)
{
    for (uint8_t p = 0; p < OLED_PAGES; p++) {
        for (uint8_t c = 0; c < OLED_WIDTH; c++) {
            fb[p][c] = 0;
        }
    }
}

void bsp_oled_flush(void)
{
    for (uint8_t p = 0; p < OLED_PAGES; p++) {
        oled_cmd(0xB0 + p);
        oled_cmd(0x00);
        oled_cmd(0x10);
        bsp_i2c_write(OLED_I2C_ADDR, 0x40, fb[p], OLED_WIDTH);
    }
}

/* ---------------- 字模绘制 ---------------- */

/* ASCII：每行 1 字节（w<=8），bit7 为最左像素 */
static void draw_ascii_bits(uint8_t x, uint8_t y,
                            const uint8_t *glyph, uint8_t w, uint8_t h)
{
    for (uint8_t r = 0; r < h; r++) {
        for (uint8_t c = 0; c < w; c++) {
            if (glyph[r] & (0x80 >> c)) {
                uint8_t page = y / 8 + r / 8;
                uint8_t col  = x + c;
                if (page < OLED_PAGES && col < OLED_WIDTH) {
                    fb[page][col] |= (uint8_t)(1 << (r % 8));
                }
            }
        }
    }
}

/* 16x16 中文：glyph[2r]=第 r 行左 8 位，glyph[2r+1]=右 8 位 */
static void draw_cn_bits(uint8_t x, uint8_t y, const uint8_t *glyph)
{
    for (uint8_t r = 0; r < 16; r++) {
        for (uint8_t c = 0; c < 16; c++) {
            if (glyph[r * 2 + c / 8] & (0x80 >> (c % 8))) {
                uint8_t page = y / 8 + r / 8;
                uint8_t col  = x + c;
                if (page < OLED_PAGES && col < OLED_WIDTH) {
                    fb[page][col] |= (uint8_t)(1 << (r % 8));
                }
            }
        }
    }
}

/* ---------------- 文本 ---------------- */
uint8_t bsp_oled_show_ascii(uint8_t x, uint8_t y, const char *s)
{
    while (*s) {
        char c = *s++;
        if (c < 0x20 || c > 0x7E) {
            c = '?';
        }
        draw_ascii_bits(x, y, g_font8x16[c - FONT_ASCII_OFFSET], 8, 16);
        x += 8;
        if (x > OLED_WIDTH - 8) {
            break;
        }
    }
    return x;
}

uint8_t bsp_oled_show_ascii6(uint8_t x, uint8_t y, const char *s)
{
    while (*s) {
        char c = *s++;
        if (c < 0x20 || c > 0x7E) {
            c = '?';
        }
        draw_ascii_bits(x, y, g_font6x8[c - FONT_ASCII_OFFSET], 6, 8);
        x += 6;
        if (x > OLED_WIDTH - 6) {
            break;
        }
    }
    return x;
}

uint8_t bsp_oled_show_cn(uint8_t x, uint8_t y, CN_ID_t id)
{
    if (id >= CN_FONT_COUNT) {
        return x;
    }
    draw_cn_bits(x, y, cn_font16x16[id]);
    return x + 16;
}

uint8_t bsp_oled_show_cns(uint8_t x, uint8_t y, const CN_ID_t *ids, uint8_t n)
{
    for (uint8_t i = 0; i < n; i++) {
        x = bsp_oled_show_cn(x, y, ids[i]);
        if (x > OLED_WIDTH - 16) {
            break;
        }
    }
    return x;
}

void bsp_oled_show_num(uint8_t x, uint8_t y, uint32_t v, uint8_t w)
{
    char buf[12];
    snprintf(buf, sizeof(buf), "%0*lu", w, (unsigned long)v);
    bsp_oled_show_ascii(x, y, buf);
}
