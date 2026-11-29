/* bsp_flash_record.c -- 环形记录区协议。
 *
 * 【物理布局】地址 0x000000..0x01FFFF（128KB = 32 扇区 x 4KB），16B/条，每扇区 256 条。
 *   [0]=0xAA 有效标志 | [1..4]=seq 小端 | [5]=type | [6..11]=年月日时分秒(2000偏移,
 *   未设置=0xFF) | [12..14]=0xFF | [15]=字节 0..14 的 CRC8 校验
 *
 * 【核心不变式】写指针 write_pos 递增前，若 write_pos%256==0（进入新扇区），
 * 先擦除该扇区 —— 即"惰性擦除"。由此扇区序列恒为：
 *   [新代记录扇区 0..m] [旧代记录扇区 m+1..n] [未使用扇区 n+1..31]
 * 新代记录 seq >= 首条新代记录 seq（记 base），旧代记录 seq < base。
 * 谓词 P(i) = (valid) && (seq >= base) 在 0..8191 上单调（真区在前），可二分定位写指针。
 *
 * 【开机扫描】读 rec[0]：无效 => 全新区（write_pos=0, seq=1, count=0）；
 * 否则二分找最大 k 使 P(k) 为真，校验失败回退 k-1（掉电半写），
 * 再向前线性补扫最多 256 槽（覆盖扇区擦除中断的角落情况）；
 * count = 回绕 ? 8192 : k+1；回绕 = rec[k+1] 仍有效。
 */
#include "bsp_flash_record.h"
#include "bsp_w25q64.h"
#include "bsp_rtc.h"

#define RECORD_BASE         0x000000UL
#define RECORD_REGION_SIZE  (128UL * 1024UL)
#define RECORD_SIZE         16
#define REC_PER_SECTOR      256         /* 4096 / 16 */
#define RECORD_SLOTS        8192        /* 128KB / 16 */
#define RECORD_MAGIC        0xAA

static uint32_t s_write_pos;            /* 下一空闲槽 [0..8191]，满盘为 8192 */
static uint32_t s_seq_next;
static uint32_t s_count;
static uint8_t  s_wrapped;              /* 区内已有旧代记录（回绕过） */

/* CRC8: 多项式 0x07，初值 0 */
static uint8_t crc8(uint8_t crc, const uint8_t *data, uint32_t len)
{
    while (len--) {
        crc ^= *data++;
        for (uint8_t i = 0; i < 8; i++) {
            crc = (crc & 0x80) ? (uint8_t)((crc << 1) ^ 0x07) : (uint8_t)(crc << 1);
        }
    }
    return crc;
}

static uint32_t rec_seq(const uint8_t *b)
{
    return (uint32_t)b[1] | ((uint32_t)b[2] << 8) |
           ((uint32_t)b[3] << 16) | ((uint32_t)b[4] << 24);
}

/* 槽位校验：标志 + CRC */
static uint8_t slot_valid(uint32_t slot, uint8_t *b)
{
    if (slot >= RECORD_SLOTS) {
        return 0;
    }
    bsp_w25q64_read(RECORD_BASE + slot * RECORD_SIZE, b, RECORD_SIZE);
    return (b[0] == RECORD_MAGIC) && (crc8(0, b, 15) == b[15]);
}

static void rec_decode(const uint8_t *b, record_t *out)
{
    out->seq   = rec_seq(b);
    out->type  = b[5];
    out->year  = b[6];
    out->mon   = b[7];
    out->day   = b[8];
    out->hour  = b[9];
    out->min   = b[10];
    out->sec   = b[11];
}

static void rec_encode(uint8_t *b, uint32_t seq, uint8_t type,
                       const bsp_datetime_t *dt)
{
    b[0] = RECORD_MAGIC;
    b[1] = (uint8_t)seq;
    b[2] = (uint8_t)(seq >> 8);
    b[3] = (uint8_t)(seq >> 16);
    b[4] = (uint8_t)(seq >> 24);
    b[5] = type;
    if (dt != 0 && bsp_rtc_time_valid()) {
        b[6]  = (uint8_t)(dt->year - 2000);
        b[7]  = dt->mon;
        b[8]  = dt->day;
        b[9]  = dt->hour;
        b[10] = dt->min;
        b[11] = dt->sec;
    } else {
        b[6] = b[7] = b[8] = b[9] = b[10] = b[11] = 0xFF;
    }
    b[12] = b[13] = b[14] = 0xFF;
    b[15] = crc8(0, b, 15);
}

/* ---------------- 开机扫描 ---------------- */
int bsp_record_init(void)
{
    uint8_t b[RECORD_SIZE];

    if (!slot_valid(0, b)) {            /* 全新/空区 */
        s_write_pos = 0;
        s_seq_next = 1;
        s_count = 0;
        s_wrapped = 0;
        return 0;
    }

    uint32_t base = rec_seq(b);
    uint32_t lo = 0, hi = RECORD_SLOTS;         /* P(0..lo) 真，P(lo+1..) 假 */

    while (lo + 1 < hi) {
        uint32_t mid = (lo + hi) / 2;
        if (slot_valid(mid, b) && rec_seq(b) >= base) {
            lo = mid;
        } else {
            hi = mid;
        }
    }

    /* 掉电半写防护：末条校验失败则回退 */
    uint32_t k = lo;
    while (k > 0 && !slot_valid(k, b)) {
        k--;
    }

    /* 扇区擦除中断的角落情况：向前补扫，把仍有效的记录纳入 */
    for (uint32_t i = k + 1; i < RECORD_SLOTS && i < k + 1 + REC_PER_SECTOR; i++) {
        if (!(slot_valid(i, b) && rec_seq(b) >= base)) {
            break;
        }
        k = i;
    }

    slot_valid(k, b);                   /* 重读槽 k 内容 */
    s_write_pos = k + 1;
    s_seq_next  = rec_seq(b) + 1;

    /* 回绕判定：写指针所在扇区的【下一扇区】若仍有有效记录（旧代）则为回绕。
     * 注意不能查 write_pos 本身——回绕后当前扇区可能被整扇擦除，紧跟的槽位是 0xFF
     * 空洞（旧代记录从下一扇区才重新出现）；也可能恰逢扇区边界尚未擦除。 */
    uint32_t m = s_write_pos / REC_PER_SECTOR;
    s_wrapped = 0;
    if (s_write_pos < RECORD_SLOTS) {
        uint32_t next_slot = (m + 1) * REC_PER_SECTOR;
        if (next_slot < RECORD_SLOTS) {
            s_wrapped = slot_valid(next_slot, b);
        }
    }
    /* 回绕后 count = 新代条数 + 旧代扇区数 x 256：
     *  - write_pos 恰为扇区边界（%256==0）：该扇区尚未被惰性擦除，仍为旧代，共 32-m 个
     *  - 否则：该扇区已擦除并部分重写，旧代共 31-m 个
     * （write_pos=0 且回绕不可观测：回绕加写原子完成，槽 0 必有效） */
    uint32_t old_sectors = (s_write_pos % REC_PER_SECTOR == 0)
                           ? (32U - m)
                           : (31U - m);
    s_count = s_wrapped
              ? (s_write_pos + old_sectors * REC_PER_SECTOR)
              : (k + 1);
    return (int)s_count;
}

/* ---------------- 追加 ---------------- */
int bsp_record_add(uint8_t type)
{
    if (s_write_pos >= RECORD_SLOTS) {  /* 满盘回绕 */
        s_write_pos = 0;
        s_wrapped = 1;
    }
    if (s_write_pos % REC_PER_SECTOR == 0) {
        if (s_wrapped) {                /* 擦掉的是最旧 256 条 */
            s_count -= REC_PER_SECTOR;
        }
        bsp_w25q64_sector_erase(RECORD_BASE + (s_write_pos / REC_PER_SECTOR) * 4096);
    }

    bsp_datetime_t dt;
    bsp_rtc_get(&dt);

    uint8_t b[RECORD_SIZE];
    rec_encode(b, s_seq_next++, type, &dt);
    bsp_w25q64_page_program(RECORD_BASE + s_write_pos * RECORD_SIZE, b, RECORD_SIZE);

    s_write_pos++;
    s_count++;
    return 0;
}

int bsp_record_format(void)
{
    for (uint32_t i = 0; i < RECORD_REGION_SIZE / 4096; i++) {
        bsp_w25q64_sector_erase(RECORD_BASE + i * 4096);
    }
    s_write_pos = 0;
    s_seq_next = 1;
    s_count = 0;
    s_wrapped = 0;
    return 0;
}

uint32_t bsp_record_count(void)
{
    return s_count;
}

uint32_t bsp_record_next_seq(void)
{
    return s_seq_next;
}

/* n=0 最新：槽位 = (write_pos - 1 - n) mod 8192 */
int bsp_record_get_latest(uint32_t n, record_t *out)
{
    uint8_t b[RECORD_SIZE];
    if (n >= s_count) {
        return 0;
    }
    uint32_t slot = (s_write_pos + RECORD_SLOTS - 1 - n) % RECORD_SLOTS;
    if (!slot_valid(slot, b)) {
        return 0;
    }
    rec_decode(b, out);
    return 1;
}
