/* bsp_flash_record.h -- W25Q64 环形报警记录区（前 128KB）。
 * 记录固定 16 字节，每扇区 256 条，全区 8192 条。
 * 采用"惰性扇区擦除"：向某扇区写第一条前才擦除，环形回绕无需特殊分支，
 * 避免整区擦除造成的长时间冻结。 */
#ifndef __BSP_FLASH_RECORD_H
#define __BSP_FLASH_RECORD_H

#include <stdint.h>

#define REC_TYPE_MOVE       1   /* 移动报警 */
#define REC_TYPE_OPEN       2   /* 开门报警 */

typedef struct {
    uint32_t seq;           /* 全局序号，从 1 递增，回绕后不归零 */
    uint8_t  type;          /* REC_TYPE_* */
    uint8_t  year;          /* 2000 年偏移；0xFF = 时间未设置 */
    uint8_t  mon, day, hour, min, sec;
} record_t;

int      bsp_record_init(void);            /* 开机扫描，恢复写指针/序号/计数 */
int      bsp_record_add(uint8_t type);     /* 追加一条（取当前 RTC 时间） */
int      bsp_record_format(void);          /* 整区擦除（UART 'f' 调试用） */
uint32_t bsp_record_count(void);           /* 当前可读记录数 */
uint32_t bsp_record_next_seq(void);        /* 下一个序号 */
int      bsp_record_get_latest(uint32_t n, record_t *out); /* n=0 最新，1 次新… */

#endif /* __BSP_FLASH_RECORD_H */
