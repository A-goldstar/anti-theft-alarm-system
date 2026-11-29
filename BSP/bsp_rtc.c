/* bsp_rtc.c -- 直接操作 F1 RTC 寄存器（不依赖 HAL RTC 模块）。
 *
 * 为什么不用 HAL RTC：CubeMX 未配置 RTC 时不会复制 stm32f1xx_hal_rtc.c，
 * 每次重新生成工程都会删掉该文件并关闭 HAL_RTC_MODULE_ENABLED，导致编译失败。
 * F1 的 RTC 本质就是一个 32 位秒计数器，直接读写寄存器即可，代码更短，也不怕重新生成。
 *
 * 约定：
 *  - 计数器 = 自 2000-01-01 00:00:00 起的秒数。
 *  - 时钟：LSE 32.768kHz 优先，起振失败回退 LSI 40kHz（预分频 32767 / 39999）。
 *  - Blue Pill 无 VBAT 电池：断电后计数值清零、年份回到 2000，
 *    由 bsp_rtc_time_valid() 检出（year < 2024）。
 */
#include "bsp_rtc.h"
#include "stm32f1xx_hal.h"

static const char *s_src = "LSI";

static const uint8_t s_mdays[12] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };

static uint8_t is_leap(uint16_t y)
{
    return (uint8_t)((y % 4 == 0 && y % 100 != 0) || (y % 400 == 0));
}

static uint32_t days_in_year(uint16_t y)
{
    return is_leap(y) ? 366UL : 365UL;
}

static uint32_t days_in_month(uint16_t y, uint8_t m)
{
    return (uint32_t)s_mdays[m - 1] + ((m == 2 && is_leap(y)) ? 1UL : 0UL);
}

/* 等待都带超时（约 10ms @72MHz）：万一 RTC 时钟异常也不会把整机卡死 */
#define RTC_WAIT_GUARD  200000UL

static void rtc_wait_rtoff(void)
{
    uint32_t guard = RTC_WAIT_GUARD;
    while ((RTC->CRL & RTC_CRL_RTOFF) == 0 && --guard) {
    }
}

/* RSF：APB 侧读影子寄存器同步完成，才能正确读 CNT */
static void rtc_wait_sync(void)
{
    uint32_t guard = RTC_WAIT_GUARD;
    RTC->CRL &= ~RTC_CRL_RSF;
    while ((RTC->CRL & RTC_CRL_RSF) == 0 && --guard) {
    }
}

/* CNT 是 32 位、拆成两个 16 位寄存器，读两次 CNTH 校验一致性 */
static uint32_t rtc_read_cnt(void)
{
    uint32_t h1, h2, l;
    do {
        h1 = RTC->CNTH;
        l  = RTC->CNTL;
        h2 = RTC->CNTH;
    } while (h1 != h2);
    return (h1 << 16) | (l & 0xFFFFUL);
}

static void rtc_write_cnt(uint32_t v)
{
    rtc_wait_rtoff();
    RTC->CRL |= RTC_CRL_CNF;
    RTC->CNTH = (v >> 16) & 0xFFFFUL;
    RTC->CNTL = v & 0xFFFFUL;
    RTC->CRL &= ~RTC_CRL_CNF;
    rtc_wait_rtoff();
}

void bsp_rtc_init(void)
{
    __HAL_RCC_PWR_CLK_ENABLE();
    __HAL_RCC_BKP_CLK_ENABLE();
    HAL_PWR_EnableBkUpAccess();

    RCC_OscInitTypeDef osc = {0};
    uint32_t prediv;

    /* 尝试 LSE 32.768kHz；起振失败（克隆芯片常见）回退 LSI 40kHz */
    osc.OscillatorType = RCC_OSCILLATORTYPE_LSE;
    osc.LSEState = RCC_LSE_ON;
    if (HAL_RCC_OscConfig(&osc) == HAL_OK) {
        __HAL_RCC_RTC_CONFIG(RCC_RTCCLKSOURCE_LSE);
        prediv = 32767;                 /* 32768 / 32768 = 1Hz */
        s_src = "LSE";
    } else {
        RCC_OscInitTypeDef osc2 = {0};
        osc2.OscillatorType = RCC_OSCILLATORTYPE_LSI;
        osc2.LSIState = RCC_LSI_ON;
        HAL_RCC_OscConfig(&osc2);
        __HAL_RCC_RTC_CONFIG(RCC_RTCCLKSOURCE_LSI);
        prediv = 39999;                 /* 40000 / 40000 = 1Hz */
        s_src = "LSI";
    }
    __HAL_RCC_RTC_ENABLE();

    /* 预分频必须在配置模式（CNF=1）下写入，写完等 RTOFF */
    rtc_wait_rtoff();
    RTC->CRL |= RTC_CRL_CNF;
    RTC->PRLH = (prediv >> 16) & 0x000FUL;
    RTC->PRLL = prediv & 0xFFFFUL;
    RTC->CRL &= ~RTC_CRL_CNF;
    rtc_wait_rtoff();
    rtc_wait_sync();
}

void bsp_rtc_get(bsp_datetime_t *dt)
{
    rtc_wait_sync();
    uint32_t t = rtc_read_cnt();

    uint32_t days = t / 86400UL;
    uint32_t rem  = t % 86400UL;

    uint16_t y = 2000;
    while (days >= days_in_year(y)) {
        days -= days_in_year(y);
        y++;
    }
    uint8_t m = 1;
    while (days >= days_in_month(y, m)) {
        days -= days_in_month(y, m);
        m++;
    }

    dt->year = y;
    dt->mon  = m;
    dt->day  = (uint8_t)(days + 1);
    dt->hour = (uint8_t)(rem / 3600UL);
    dt->min  = (uint8_t)((rem % 3600UL) / 60UL);
    dt->sec  = (uint8_t)(rem % 60UL);
}

int bsp_rtc_set(uint16_t y, uint8_t mo, uint8_t d, uint8_t h, uint8_t mi, uint8_t s)
{
    if (y < 2000 || y > 2099 || mo < 1 || mo > 12 || d < 1 ||
        h > 23 || mi > 59 || s > 59) {
        return 0;
    }
    if (d > days_in_month(y, mo)) {
        return 0;
    }

    uint32_t days = 0;
    for (uint16_t yy = 2000; yy < y; yy++) {
        days += days_in_year(yy);
    }
    for (uint8_t m = 1; m < mo; m++) {
        days += days_in_month(y, m);
    }
    days += (uint32_t)(d - 1);

    rtc_write_cnt(days * 86400UL + (uint32_t)h * 3600UL +
                  (uint32_t)mi * 60UL + (uint32_t)s);
    rtc_wait_sync();
    return 1;
}

uint8_t bsp_rtc_time_valid(void)
{
    bsp_datetime_t dt;
    bsp_rtc_get(&dt);
    return (dt.year >= 2024) ? 1 : 0;   /* 掉电复位后计数器归零 => 2000 年 */
}

const char *bsp_rtc_clock_src(void)
{
    return s_src;
}
