/* bsp_key.c -- 每键独立消抖状态机（10ms 节拍）。
 * 消抖：连续 3 次采样电平一致（30ms）。
 * 短按事件在【释放】时产生（按住不连续触发）；
 * 长按事件在【持续 2s 的瞬间】产生，长按释放不补发短按。
 */
#include "bsp_key.h"
#include "stm32f1xx_hal.h"

#define KEY_LONG_MS     2000
#define DEBOUNCE_CNT    3           /* 连续 3 次一致 */

typedef enum {
    KS_IDLE,
    KS_DEBOUNCE,    /* 按下消抖 */
    KS_PRESSED,     /* 已确认按下，等待释放/长按 */
    KS_LONG         /* 已触发长按，等待释放 */
} key_state_t;

typedef struct {
    key_state_t state;
    uint8_t     press_cnt;      /* 按下一致计数 */
    uint8_t     release_cnt;    /* 释放一致计数 */
    uint32_t    down_tick;
} key_t;

static key_t s_key[2];
static uint8_t s_pending;
static volatile uint16_t s_press_cnt[2];   /* 调试：累计短按事件数（不受 500ms 打印采样影响） */

static GPIO_TypeDef *const s_port[2] = { GPIOA, GPIOB };
/* KEY1=PA2, KEY2=PB11（两者错开，避免排针相邻插不下） */
static const uint16_t s_pin[2] = { GPIO_PIN_2, GPIO_PIN_11 };
/* 备用探测引脚（GPIOB 的 PB0/PB10 是历史候选键位）：配置成上拉输入，
 * 仅用于串口 'k' 命令判断按键实际接在哪根线上，不影响功能。 */
static const uint16_t s_probe_pin[2] = { GPIO_PIN_0, GPIO_PIN_10 };

static void key_set_event(uint8_t i, uint8_t ev)
{
    s_pending |= (i == 0) ? ev : (ev << 2);   /* KEY1 占 bit0/1，KEY2 占 bit2/3 */
}

void bsp_key_init(void)
{
    GPIO_InitTypeDef g = {0};
    for (uint8_t i = 0; i < 2; i++) {
        g.Pin = s_pin[i];
        g.Mode = GPIO_MODE_INPUT;
        g.Pull = GPIO_PULLUP;
        HAL_GPIO_Init(s_port[i], &g);
        s_key[i].state = KS_IDLE;
        s_key[i].press_cnt = 0;
        s_key[i].release_cnt = 0;
        s_press_cnt[i] = 0;

        /* 备用探测引脚：上拉输入，供 'k' 命令判断按键实际接线位置 */
        g.Pin = s_probe_pin[i];
        HAL_GPIO_Init(GPIOB, &g);
    }
}

void bsp_key_scan10ms(void)
{
    for (uint8_t i = 0; i < 2; i++) {
        uint8_t pressed = (HAL_GPIO_ReadPin(s_port[i], s_pin[i]) == GPIO_PIN_RESET);
        key_t *k = &s_key[i];

        switch (k->state) {
        case KS_IDLE:
            if (pressed) {
                k->press_cnt = 1;
                k->state = KS_DEBOUNCE;
            }
            break;

        case KS_DEBOUNCE:
            if (pressed) {
                if (++k->press_cnt >= DEBOUNCE_CNT) {
                    k->state = KS_PRESSED;
                    k->down_tick = HAL_GetTick();
                    k->release_cnt = 0;
                }
            } else {
                k->state = KS_IDLE;
            }
            break;

        case KS_PRESSED:
            if (!pressed) {
                if (++k->release_cnt >= DEBOUNCE_CNT) {
                    key_set_event(i, KEY_EV_KEY1_PRESS);   /* 释放时补发短按 */
                    s_press_cnt[i]++;
                    k->state = KS_IDLE;
                }
            } else if ((uint32_t)(HAL_GetTick() - k->down_tick) >= KEY_LONG_MS) {
                key_set_event(i, KEY_EV_KEY1_LONG);        /* 到 2s 瞬间触发长按 */
                k->state = KS_LONG;
                k->release_cnt = 0;
            }
            break;

        case KS_LONG:
            if (!pressed) {
                if (++k->release_cnt >= DEBOUNCE_CNT) {
                    k->state = KS_IDLE;
                }
            } else {
                k->release_cnt = 0;
            }
            break;
        }
    }
}

uint8_t bsp_key_get_event(void)
{
    uint8_t ev = s_pending;
    s_pending = 0;
    return ev;
}

/* 调试：累计短按事件数（i=0 KEY1, i=1 KEY2），用于确认软件是否收到按键 */
uint16_t bsp_key_press_count(uint8_t i)
{
    return (i < 2) ? s_press_cnt[i] : 0;
}

/* 调试用：直接反映引脚电平，不经消抖。
 * bit0=PA2(KEY1)，bit1=PB11(KEY2)，bit2=PB0(备用)，bit3=PB10(备用)；
 * 1=高电平（未按），0=低电平（按下）。 */
uint8_t bsp_key_levels(void)
{
    uint8_t lv = 0;
    if (HAL_GPIO_ReadPin(s_port[0], s_pin[0]) == GPIO_PIN_SET) {
        lv |= 0x01;
    }
    if (HAL_GPIO_ReadPin(s_port[1], s_pin[1]) == GPIO_PIN_SET) {
        lv |= 0x02;
    }
    if (HAL_GPIO_ReadPin(GPIOB, s_probe_pin[0]) == GPIO_PIN_SET) {
        lv |= 0x04;
    }
    if (HAL_GPIO_ReadPin(GPIOB, s_probe_pin[1]) == GPIO_PIN_SET) {
        lv |= 0x08;
    }
    return lv;
}
