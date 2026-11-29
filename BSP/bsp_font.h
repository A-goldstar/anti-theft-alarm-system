/* bsp_font.h -- 字模声明，由 tools/gen_font.py 自动生成，请勿手改 */
#ifndef __BSP_FONT_H
#define __BSP_FONT_H

#include <stdint.h>

#define FONT_ASCII_OFFSET  0x20    /* ASCII 表下标偏移 */

/* 16x16 中文子集：枚举 ID（显示串用 ID 拼，规避源码编码问题） */
typedef enum {
    CH_ZHI = 0,
    CH_NENG,
    CH_FANG,
    CH_THEFT,
    CH_ALARM,
    CH_WARN,
    CH_SYSTEM,
    CH_TONG,
    CH_ARM,
    CH_MID,
    CH_STATE,
    CH_TAI,
    CH_RECOVER,
    CH_FU,
    CH_HOLD,
    CH_PRESS,
    CH_KEY,
    CH_VIEW,
    CH_RECORD,
    CH_LOG,
    CH_CHECK,
    CH_MEASURE,
    CH_ARRIVE,
    CH_SHIFT,
    CH_MOTION,
    CH_OPEN,
    CH_DOOR,
    CH_SEC,
    CH_LATER,
    CH_DOING,
    CH_ING,
    CH_INPUT,
    CH_ENTER,
    CH_SECRET,
    CH_PASSWD,
    CH_SOLVE,
    CH_DISARM,
    CH_CONFIRM,
    CH_REN,
    CH_PREV,
    CH_ONE,
    CH_ITEM,
    CH_QUIT,
    CH_LEAVE,
    CH_TIME,
    CH_CLOCK,
    CH_UNSET,
    CH_SET,
    CH_DEV,
    CH_NONE,
    CH_WRONG,
    CH_ERROR,
} CN_ID_t;

#define CN_FONT_COUNT (52)

extern const uint8_t g_font6x8[95][8];        /* 6x8  ASCII，下标 = 字符码 - 0x20 */
extern const uint8_t g_font8x16[95][16];      /* 8x16 ASCII，下标 = 字符码 - 0x20 */
extern const uint8_t cn_font16x16[CN_FONT_COUNT][32]; /* 16x16 中文，下标 = CN_ID_t */

#endif /* __BSP_FONT_H */
