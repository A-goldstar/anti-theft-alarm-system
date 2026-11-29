/* bsp_w25q64.h -- W25Q64 SPI Flash 驱动（SPI1，软件 CS=PA4） */
#ifndef __BSP_W25Q64_H
#define __BSP_W25Q64_H

#include <stdint.h>

#define W25Q64_PAGE_SIZE       256
#define W25Q64_SECTOR_SIZE     4096

uint32_t bsp_w25q64_read_id(void);                          /* JEDEC ID，如 0xEF4017 */
uint8_t  bsp_w25q64_init(void);                             /* 读 ID 校验，0 = 成功 */
void     bsp_w25q64_read(uint32_t addr, uint8_t *buf, uint32_t len);
void     bsp_w25q64_page_program(uint32_t addr, const uint8_t *buf, uint32_t len);
                                                            /* 自动拆 256B 页，写后等忙 */
void     bsp_w25q64_sector_erase(uint32_t addr);            /* 4KB 对齐，阻塞等忙 */

#endif /* __BSP_W25Q64_H */
