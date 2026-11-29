/* test_record.c -- 宿主机单元测试：环形记录协议（扫描/回绕/掉电半写/格式化）。
 * 运行：gcc -Wall -Wextra -I tools/syntax_check -I BSP \
 *          BSP/bsp_flash_record.c tools/test/fake_w25q64.c \
 *          tools/test/fake_rtc.c tools/test/test_record.c -o /tmp/test_record
 */
#include "bsp_flash_record.h"
#include <stdio.h>

void fake_flash_clear(void);
uint8_t *fake_flash_ptr(void);

static int s_fail;

#define CHECK(cond, msg) \
    do { if (cond) { printf("ok   %s\n", msg); } \
         else { printf("FAIL %s (line %d)\n", msg, __LINE__); s_fail = 1; } } while (0)

int main(void)
{
    record_t r;

    /* ---- 全新芯片 ---- */
    fake_flash_clear();
    bsp_record_init();
    CHECK(bsp_record_count() == 0, "fresh init count=0");
    CHECK(bsp_record_next_seq() == 1, "fresh next_seq=1");

    /* ---- 100 条 ---- */
    for (uint32_t i = 0; i < 100; i++) {
        bsp_record_add(REC_TYPE_MOVE);
    }
    CHECK(bsp_record_count() == 100, "100 adds count=100");
    CHECK(bsp_record_get_latest(0, &r) && r.seq == 100, "latest seq=100");
    CHECK(bsp_record_get_latest(99, &r) && r.seq == 1, "oldest seq=1");
    CHECK(bsp_record_get_latest(100, &r) == 0, "out of range -> 0");

    /* ---- 模拟重启：重新扫描 ---- */
    bsp_record_init();
    CHECK(bsp_record_count() == 100, "re-init count=100");
    CHECK(bsp_record_next_seq() == 101, "re-init next_seq=101");
    CHECK(bsp_record_get_latest(0, &r) && r.seq == 100, "re-init latest seq=100");
    CHECK(r.type == REC_TYPE_MOVE, "type preserved");

    /* ---- 跨扇区（400 条 = 1 扇区 + 144） ---- */
    for (uint32_t i = 0; i < 300; i++) {
        bsp_record_add(REC_TYPE_OPEN);
    }
    CHECK(bsp_record_count() == 400, "400 adds count=400");
    bsp_record_init();
    CHECK(bsp_record_count() == 400, "re-init after 400 count=400");
    CHECK(bsp_record_next_seq() == 401, "re-init next_seq=401");
    CHECK(bsp_record_get_latest(399, &r) && r.seq == 1, "oldest seq=1");
    CHECK(r.type == REC_TYPE_MOVE, "oldest type=MOVE");

    /* ---- 写满 8192 条 ---- */
    for (uint32_t i = 0; i < 8192 - 400; i++) {
        bsp_record_add(REC_TYPE_MOVE);
    }
    CHECK(bsp_record_count() == 8192, "full count=8192");
    CHECK(bsp_record_next_seq() == 8193, "full next_seq=8193");

    /* ---- 回绕 10 条（擦除扇区0：-256 + 10） ---- */
    for (uint32_t i = 0; i < 10; i++) {
        bsp_record_add(REC_TYPE_OPEN);
    }
    CHECK(bsp_record_count() == 8192 - 256 + 10, "wrap count=7946");
    CHECK(bsp_record_next_seq() == 8203, "wrap next_seq=8203");
    CHECK(bsp_record_get_latest(0, &r) && r.seq == 8202, "latest seq=8202 (OPEN)");
    CHECK(r.type == REC_TYPE_OPEN, "latest type=OPEN");
    CHECK(bsp_record_get_latest(9, &r) && r.seq == 8193, "newest-old seq=8193");
    CHECK(bsp_record_get_latest(10, &r) && r.seq == 8192, "old-gen seq=8192");
    CHECK(bsp_record_get_latest(7945, &r) && r.seq == 257, "oldest seq=257");

    /* ---- 回绕状态重启扫描（关键回归点） ---- */
    bsp_record_init();
    CHECK(bsp_record_count() == 7946, "re-init after wrap count=7946");
    CHECK(bsp_record_next_seq() == 8203, "re-init after wrap next_seq=8203");
    CHECK(bsp_record_get_latest(0, &r) && r.seq == 8202, "re-init latest seq=8202");
    CHECK(bsp_record_get_latest(7945, &r) && r.seq == 257, "re-init oldest seq=257");

    /* ---- 填满扇区 0 空洞（write_pos 到 256 边界） ---- */
    for (uint32_t i = 0; i < 246; i++) {
        bsp_record_add(REC_TYPE_MOVE);
    }
    CHECK(bsp_record_count() == 8192, "refill count=8192");
    bsp_record_init();
    CHECK(bsp_record_count() == 8192, "re-init refilled count=8192");
    CHECK(bsp_record_next_seq() == 8203 + 246, "re-init next_seq=8449");

    /* ---- 第二次全周期回绕 ---- */
    for (uint32_t i = 0; i < 8192; i++) {
        bsp_record_add(REC_TYPE_OPEN);
    }
    CHECK(bsp_record_count() == 8192, "2nd cycle count=8192");
    CHECK(bsp_record_next_seq() == 8449 + 8192, "2nd cycle next_seq=16641");
    CHECK(bsp_record_get_latest(0, &r) && r.seq == 16640, "2nd cycle latest seq=16640");
    bsp_record_init();
    CHECK(bsp_record_count() == 8192, "2nd cycle re-init count=8192");
    CHECK(bsp_record_next_seq() == 16641, "2nd cycle re-init next_seq=16641");
    CHECK(bsp_record_get_latest(0, &r) && r.seq == 16640, "2nd cycle re-init latest");

    /* ---- 掉电半写：最后一条校验损坏 ---- */
    fake_flash_clear();
    bsp_record_init();
    for (uint32_t i = 0; i < 300; i++) {
        bsp_record_add(REC_TYPE_MOVE);
    }
    uint8_t *p = fake_flash_ptr();
    uint32_t last = (300 - 1) * 16;
    p[last + 0] = 0xAA;                 /* 有效标志已写 */
    for (uint32_t i = 1; i < 14; i++) { /* 数据半写（乱码） */
        p[last + i] = (uint8_t)i;
    }
    p[last + 15] = 0x00;                /* 校验必然不符 */
    bsp_record_init();
    CHECK(bsp_record_count() == 299, "half-write count=299");
    CHECK(bsp_record_next_seq() == 300, "half-write next_seq=300");

    /* ---- 格式化 ---- */
    bsp_record_format();
    bsp_record_init();
    CHECK(bsp_record_count() == 0, "format count=0");
    CHECK(bsp_record_next_seq() == 1, "format next_seq=1");

    if (s_fail) {
        printf("\n== SOME TESTS FAILED ==\n");
        return 1;
    }
    printf("\n== ALL TESTS PASSED ==\n");
    return 0;
}
