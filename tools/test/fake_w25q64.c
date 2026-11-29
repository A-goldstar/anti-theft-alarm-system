/* fake_w25q64.c -- 宿主机测试用：RAM 模拟 W25Q64。
 * 编程语义与真实 NOR Flash 一致：编程只能清位（&），擦除置 0xFF。 */
#include "bsp_w25q64.h"
#include <string.h>

static uint8_t s_flash[512 * 1024];

void fake_flash_clear(void)
{
    memset(s_flash, 0xFF, sizeof(s_flash));
}

uint8_t *fake_flash_ptr(void)
{
    return s_flash;
}

uint32_t bsp_w25q64_read_id(void) { return 0xEF4017; }
uint8_t  bsp_w25q64_init(void)    { return 0; }

void bsp_w25q64_read(uint32_t addr, uint8_t *buf, uint32_t len)
{
    memcpy(buf, s_flash + addr, len);
}

void bsp_w25q64_page_program(uint32_t addr, const uint8_t *buf, uint32_t len)
{
    while (len > 0) {
        uint32_t chunk = W25Q64_PAGE_SIZE - (addr % W25Q64_PAGE_SIZE);
        if (chunk > len) {
            chunk = len;
        }
        for (uint32_t i = 0; i < chunk; i++) {
            s_flash[addr + i] &= buf[i];
        }
        addr += chunk;
        buf += chunk;
        len -= chunk;
    }
}

void bsp_w25q64_sector_erase(uint32_t addr)
{
    memset(s_flash + addr, 0xFF, W25Q64_SECTOR_SIZE);
}
