/* app_alarm.c -- 状态机核心。
 *
 * 设计要点：
 *  - STANDBY 含子态 SETTLE(恢复中)：解除后 10s 内且传感器归静才重新布防，
 *    防止"解除即再次报警"死循环（柜子仍倾斜/门仍开）。
 *  - 触发判定只在 ARMED 子态进行；WARN 倒计时结束才写记录并响蜂鸣器。
 *  - 密码输入 WARN/ALARM 共用；KEY1 短按=当前位+1，KEY2 短按=确认移位，
 *    第 4 位确认后立即校验，错误清空重输（不暂停倒计时）。
 *  - 屏幕文案用 CN_ID_t 枚举拼接，规避 Keil 对 UTF-8/GB2312 源码编码的混乱。
 */
#include "app_alarm.h"
#include "bsp_oled.h"
#include "bsp_font.h"
#include "bsp_key.h"
#include "bsp_buzzer.h"
#include "bsp_mpu6500.h"
#include "bsp_light.h"
#include "bsp_flash_record.h"
#include "bsp_rtc.h"
#include "stm32f1xx_hal.h"
#include <stdio.h>
#include <string.h>

/* ---------------- 配置 ---------------- */
#define WARN_COUNTDOWN      5       /* 触发后倒计时（秒） */
#define SETTLE_DELAY_MS     10000   /* 解除后重新布防延迟 */
#define BUZZER_BEEP_MS      200     /* 触发时短鸣提示 */
#define LED_PORT            GPIOC
#define LED_PIN             GPIO_PIN_13

/* 出厂密码 1234（改这里即可换密码） */
static const uint8_t s_password[4] = { 1, 2, 3, 4 };

/* ---------------- 状态 ---------------- */
typedef enum {
    ST_STANDBY,
    ST_WARN,
    ST_ALARM,
    ST_BROWSE
} state_t;

static state_t s_state = ST_STANDBY;
static uint8_t s_trigger;           /* REC_TYPE_MOVE / REC_TYPE_OPEN */
static int8_t  s_countdown;
static uint8_t s_pwd[4];
static uint8_t s_pwd_len;
static uint8_t s_err_flash;         /* 密码错误提示剩余秒数 */

static uint8_t s_armed;             /* STANDBY 子态：1=布防 0=恢复中 */
static uint32_t s_settle_tick;
static uint32_t s_browse_idx;
static uint32_t s_browse_cnt;
static uint32_t s_beep_tick;        /* 触发短鸣结束时刻 */

static void disarm(void);           /* 前向声明（pwd_input_key2 使用） */

/* ---------------- 屏幕文案（CN_ID_t 拼接） ---------------- */
static const CN_ID_t cn_title[]   = { CH_ZHI, CH_NENG, CH_FANG, CH_THEFT,
                                      CH_ALARM, CH_WARN, CH_SYSTEM, CH_TONG };
static const CN_ID_t cn_state[]   = { CH_STATE, CH_TAI };
static const CN_ID_t cn_armed[]   = { CH_ARM, CH_FANG, CH_MID };
static const CN_ID_t cn_settling[] = { CH_RECOVER, CH_FU, CH_MID };
static const CN_ID_t cn_hint1[]   = { CH_HOLD, CH_PRESS, CH_KEY, CH_PRESS };
static const CN_ID_t cn_hint2[]   = { CH_VIEW, CH_RECORD, CH_LOG };
static const CN_ID_t cn_move[]    = { CH_CHECK, CH_MEASURE, CH_ARRIVE,
                                      CH_SHIFT, CH_MOTION };
static const CN_ID_t cn_open[]    = { CH_CHECK, CH_MEASURE, CH_ARRIVE,
                                      CH_OPEN, CH_DOOR };
static const CN_ID_t cn_sec_after[] = { CH_SEC, CH_LATER, CH_ALARM, CH_WARN };
static const CN_ID_t cn_pwd[]     = { CH_SECRET, CH_PASSWD };
static const CN_ID_t cn_confirm[] = { CH_PRESS, CH_KEY };
static const CN_ID_t cn_sure[]    = { CH_CONFIRM, CH_REN };
static const CN_ID_t cn_wrong[]   = { CH_PASSWD, CH_WRONG, CH_ERROR };
static const CN_ID_t cn_alarming[] = { CH_WARN, CH_ALARM };
static const CN_ID_t cn_doing[]   = { CH_DOING, CH_ING, CH_ALARM, CH_WARN };
static const CN_ID_t cn_input_disarm[] = { CH_INPUT, CH_ENTER, CH_SECRET,
                                           CH_PASSWD, CH_SOLVE, CH_DISARM };
static const CN_ID_t cn_record_log[] = { CH_RECORD, CH_LOG };
static const CN_ID_t cn_move_alarm[] = { CH_SHIFT, CH_MOTION, CH_ALARM, CH_WARN };
static const CN_ID_t cn_open_alarm[] = { CH_OPEN, CH_DOOR, CH_ALARM, CH_WARN };
static const CN_ID_t cn_no_record[] = { CH_NONE, CH_RECORD, CH_LOG };
static const CN_ID_t cn_time_unset[] = { CH_TIME, CH_CLOCK, CH_UNSET, CH_SET, CH_DEV };
static const CN_ID_t cn_next1[]    = { CH_PRESS, CH_KEY };
static const CN_ID_t cn_next2[]    = { CH_PREV, CH_ONE, CH_ITEM };

/* ---------------- LED ---------------- */
static void led_on(void)  { HAL_GPIO_WritePin(LED_PORT, LED_PIN, GPIO_PIN_RESET); }
static void led_off(void) { HAL_GPIO_WritePin(LED_PORT, LED_PIN, GPIO_PIN_SET); }
static void led_toggle(void)
{
    HAL_GPIO_WritePin(LED_PORT, LED_PIN,
        (HAL_GPIO_ReadPin(LED_PORT, LED_PIN) == GPIO_PIN_SET) ? GPIO_PIN_RESET : GPIO_PIN_SET);
}

/* ---------------- 密码 ---------------- */
static uint8_t pwd_match(void)
{
    for (uint8_t i = 0; i < 4; i++) {
        if (s_pwd[i] != s_password[i]) {
            return 0;
        }
    }
    return 1;
}

static void pwd_reset(void)
{
    memset(s_pwd, 0, sizeof(s_pwd));
    s_pwd_len = 0;
}

static void pwd_input_key1(void)        /* 当前位 +1（0-9 循环） */
{
    s_pwd[s_pwd_len] = (uint8_t)((s_pwd[s_pwd_len] + 1) % 10);
}

static void pwd_input_key2(void)        /* 确认移位 / 第 4 位校验 */
{
    if (s_pwd_len < 3) {
        s_pwd_len++;
        return;
    }
    if (pwd_match()) {
        disarm();
    } else {
        s_err_flash = 1;
        pwd_reset();
    }
}

/* ---------------- 状态切换 ---------------- */
static void enter_standby(void)
{
    s_state = ST_STANDBY;
    s_armed = 0;                        /* 先进入恢复子态 */
    s_settle_tick = HAL_GetTick();
    bsp_buzzer_set(BZ_OFF);
}

static void enter_warn(void)
{
    s_state = ST_WARN;
    s_countdown = WARN_COUNTDOWN;
    pwd_reset();
    s_beep_tick = HAL_GetTick();
    bsp_buzzer_set(BZ_CONT);            /* 触发短鸣提示（200ms 后自动停） */
}

static void enter_alarm(void)
{
    bsp_record_add(s_trigger);          /* 写入报警记录（含 RTC 时间戳） */
    bsp_buzzer_set(BZ_PULSE);           /* 200ms 响/200ms 停 */
    s_state = ST_ALARM;
}

static void enter_browse(void)
{
    s_state = ST_BROWSE;
    s_browse_cnt = bsp_record_count();
    s_browse_idx = 0;
}

static void disarm(void)
{
    bsp_buzzer_set(BZ_OFF);
    enter_standby();
}

/* ---------------- 10ms：按键 + 触发 ---------------- */
void app_alarm_loop10ms(void)
{
    uint8_t ev = bsp_key_get_event();

    switch (s_state) {
    case ST_STANDBY:
        if (ev & KEY_EV_KEY2_LONG) {
            enter_browse();
        }
        if (s_armed) {
            if (bsp_mpu6500_moved()) {
                s_trigger = REC_TYPE_MOVE;
                enter_warn();
            } else if (bsp_light_get_trigger()) {
                s_trigger = REC_TYPE_OPEN;
                enter_warn();
            }
        }
        break;

    case ST_WARN:
    case ST_ALARM:
        if (ev & KEY_EV_KEY1_PRESS) {
            pwd_input_key1();
        } else if (ev & KEY_EV_KEY2_PRESS) {
            pwd_input_key2();
        }
        break;

    case ST_BROWSE:
        if (ev & KEY_EV_KEY1_PRESS) {
            if (s_browse_cnt > 0) {
                s_browse_idx = (s_browse_idx + 1) % s_browse_cnt;
            }
        } else if (ev & KEY_EV_KEY2_PRESS) {
            /* 只退出翻看，不重置布防/恢复进度：
             * 原来调用 enter_standby() 会把 10s 恢复计时清零，
             * 导致"翻看记录"之后又等满 10 秒才重新布防。 */
            s_state = ST_STANDBY;
            (void)bsp_mpu6500_moved();      /* 清掉翻看期间按键产生的移动锁存 */
        }
        break;
    }

    /* 触发短鸣 200ms 后停（WARN 期间蜂鸣器不应持续响） */
    if (bsp_buzzer_pattern() == BZ_CONT &&
        (uint32_t)(HAL_GetTick() - s_beep_tick) >= BUZZER_BEEP_MS) {
        bsp_buzzer_set(BZ_OFF);
    }
}

/* ---------------- 1s：倒计时 / LED / 重新布防 ---------------- */
void app_alarm_loop1s(void)
{
    switch (s_state) {
    case ST_WARN:
        if (--s_countdown <= 0) {
            enter_alarm();
        }
        break;

    case ST_STANDBY:
        if (!s_armed) {
            if ((uint32_t)(HAL_GetTick() - s_settle_tick) >= SETTLE_DELAY_MS &&
                bsp_mpu6500_quiet() && !bsp_light_is_open()) {
                s_armed = 1;
            }
            led_toggle();               /* 恢复中：500ms 周期闪烁 */
        } else {
            led_toggle();               /* 布防中：1s 周期闪烁 */
        }
        break;

    case ST_BROWSE:
        led_toggle();
        break;

    case ST_ALARM:
        led_on();                       /* 报警：常亮 */
        break;
    }

    if (s_err_flash > 0) {
        s_err_flash--;
    }
}

/* ---------------- 200ms：OLED ---------------- */
static void draw_pwd_line(uint8_t y)
{
    uint8_t x = bsp_oled_show_cns(0, y, cn_pwd, 2);     /* 密码 */
    x = bsp_oled_show_ascii(x, y, ":");
    char buf[8];
    for (uint8_t i = 0; i < 4; i++) {
        /* 已确认位和"正在编辑位"都显示数值（否则按 KEY1 看不到任何变化，
         * 用户会误以为按键没反应）；未输入的位显示下划线。 */
        buf[0] = (i <= s_pwd_len) ? (char)('0' + s_pwd[i]) : '_';
        buf[1] = ' ';
        buf[2] = '\0';
        x = bsp_oled_show_ascii(x, y, buf);
    }
}

static void draw_standby(void)
{
    bsp_oled_show_cns(0, 0, cn_title, 8);               /* 智能防盗报警系统 */

    uint8_t x = bsp_oled_show_cns(0, 16, cn_state, 2);  /* 状态: */
    x = bsp_oled_show_ascii(x, 16, ":");
    bsp_oled_show_cns(x, 16, s_armed ? cn_armed : cn_settling, 3);

    if (bsp_rtc_time_valid()) {                         /* MM-DD HH:MM:SS */
        bsp_datetime_t dt;
        bsp_rtc_get(&dt);
        char buf[24];
        snprintf(buf, sizeof(buf), "%02u-%02u %02u:%02u:%02u",
                 dt.mon, dt.day, dt.hour, dt.min, dt.sec);
        bsp_oled_show_ascii(8, 32, buf);
    } else {
        bsp_oled_show_cns(24, 32, cn_time_unset, 5);    /* 时间未设置 */
    }

    x = bsp_oled_show_cns(0, 48, cn_hint1, 4);          /* 长按按键 */
    x = bsp_oled_show_ascii(x, 48, "2");
    bsp_oled_show_cns(x, 48, cn_hint2, 3);              /* 看记录 */
}

static void draw_warn(void)
{
    uint8_t x = bsp_oled_show_cns(0, 0, s_trigger == REC_TYPE_MOVE ? cn_move : cn_open, 5);
    bsp_oled_show_ascii(x, 0, "!");                     /* 检测到移动!/开门! */

    char buf[8];
    snprintf(buf, sizeof(buf), "%d", s_countdown);      /* N秒后报警 */
    x = bsp_oled_show_ascii(8, 16, buf);
    bsp_oled_show_cns(x, 16, cn_sec_after, 4);

    draw_pwd_line(32);

    if (s_err_flash > 0) {
        bsp_oled_show_cns(32, 48, cn_wrong, 3);         /* 密码错误 */
    } else {
        x = bsp_oled_show_cns(8, 48, cn_confirm, 2);    /* 按键2确认 */
        x = bsp_oled_show_ascii(x, 48, "2");
        bsp_oled_show_cns(x, 48, cn_sure, 2);
    }
}

static void draw_alarm(void)
{
    uint8_t x = bsp_oled_show_cns(0, 0, cn_alarming, 2);    /* 警报!!! */
    bsp_oled_show_ascii(x, 0, "!!!");

    bsp_oled_show_cns(24, 16, cn_doing, 4);             /* 正在报警 */

    draw_pwd_line(32);

    if (s_err_flash > 0) {
        bsp_oled_show_cns(32, 48, cn_wrong, 3);         /* 密码错误 */
    } else {
        bsp_oled_show_cns(16, 48, cn_input_disarm, 6);  /* 输入密码解除 */
    }
}

static void draw_browse(void)
{
    record_t rec;
    if (s_browse_cnt == 0) {
        bsp_oled_show_cns(32, 16, cn_no_record, 3);     /* 无记录 */
        bsp_oled_show_cns(32, 48, cn_hint1, 4);
        bsp_oled_show_cns(80, 48, cn_hint2, 3);
        return;
    }
    if (!bsp_record_get_latest(s_browse_idx, &rec)) {
        /* 有记录但读不出来（W25Q64 通信/校验失败）：显示 ASCII 提示
         * 以区分"没有记录"和"记录读不出来"，也避免整屏全黑。 */
        bsp_oled_show_ascii(24, 16, "READ ERR");
        bsp_oled_show_cns(32, 48, cn_hint1, 4);
        bsp_oled_show_cns(80, 48, cn_hint2, 3);
        return;
    }
    char buf[16];
    uint8_t x = bsp_oled_show_cns(0, 0, cn_record_log, 2);   /* 记录 12/345 */
    x = bsp_oled_show_ascii(x, 0, " ");
    snprintf(buf, sizeof(buf), "%lu/%lu", (unsigned long)(s_browse_idx + 1),
             (unsigned long)s_browse_cnt);
    bsp_oled_show_ascii(x, 0, buf);

    bsp_oled_show_cns(24, 16, rec.type == REC_TYPE_MOVE ? cn_move_alarm : cn_open_alarm, 4);

    if (rec.year != 0xFF) {                             /* MM-DD HH:MM:SS */
        snprintf(buf, sizeof(buf), "%02u-%02u %02u:%02u:%02u",
                 rec.mon, rec.day, rec.hour, rec.min, rec.sec);
        bsp_oled_show_ascii(8, 32, buf);
    } else {
        bsp_oled_show_cns(24, 32, cn_time_unset, 5);
    }

    x = bsp_oled_show_cns(8, 48, cn_next1, 2);          /* 按键1下一条 */
    x = bsp_oled_show_ascii(x, 48, "1");
    bsp_oled_show_cns(x, 48, cn_next2, 3);
}

void app_alarm_loop200ms(void)
{
    bsp_oled_clear();
    switch (s_state) {
    case ST_STANDBY: draw_standby();  break;
    case ST_WARN:    draw_warn();     break;
    case ST_ALARM:   draw_alarm();    break;
    case ST_BROWSE:  draw_browse();   break;
    }
    bsp_oled_flush();
}

void app_alarm_init(void)
{
    s_state = ST_STANDBY;
    s_armed = 1;                        /* 上电直接布防（无 SETTLE 恢复） */
    s_settle_tick = HAL_GetTick();
    pwd_reset();
    s_err_flash = 0;
    led_off();
    bsp_buzzer_set(BZ_OFF);
}
