/* bsp_w25q64.c -- SPI1 主模式，模式 0，软件 CS。
 * 关键点：写/擦前必须 WREN；每次操作后轮询 WIP 位清零（不固定延时）；
 * 页编程不可跨 256B 页边界（自动拆分）。 */
#include "bsp_w25q64.h"
#include "stm32f1xx_hal.h"

extern SPI_HandleTypeDef hspi1;

#define W25Q64_CS_PORT      GPIOA
#define W25Q64_CS_PIN       GPIO_PIN_4

#define CMD_WRITE_ENABLE    0x06
#define CMD_READ_STATUS     0x05
#define CMD_READ_DATA       0x03
#define CMD_PAGE_PROGRAM    0x02
#define CMD_SECTOR_ERASE    0x20
#define CMD_JEDEC_ID        0x9F

static void cs_low(void)  { HAL_GPIO_WritePin(W25Q64_CS_PORT, W25Q64_CS_PIN, GPIO_PIN_RESET); }
static void cs_high(void) { HAL_GPIO_WritePin(W25Q64_CS_PORT, W25Q64_CS_PIN, GPIO_PIN_SET); }

static void spi_tx(const uint8_t *d, uint16_t n)
{
    HAL_SPI_Transmit(&hspi1, (uint8_t *)d, n, 50);
}

static void spi_rx(uint8_t *d, uint16_t n)
{
    HAL_SPI_Receive(&hspi1, d, n, 50);
}

static void w25q64_write_enable(void)
{
    uint8_t cmd = CMD_WRITE_ENABLE;
    cs_low();
    spi_tx(&cmd, 1);
    cs_high();
}

static uint8_t w25q64_read_status(void)
{
    uint8_t cmd = CMD_READ_STATUS;
    uint8_t st;
    cs_low();
    spi_tx(&cmd, 1);
    spi_rx(&st, 1);
    cs_high();
    return st;
}

static void w25q64_wait_busy(void)
{
    uint32_t t0 = HAL_GetTick();
    while (w25q64_read_status() & 0x01) {
        if ((uint32_t)(HAL_GetTick() - t0) > 1000) {
            break;                  /* 超时兜底（正常擦除约 45ms，最坏 400ms） */
        }
    }
}

static void send_addr(uint32_t addr)
{
    uint8_t a[3] = { (uint8_t)(addr >> 16), (uint8_t)(addr >> 8), (uint8_t)addr };
    spi_tx(a, 3);
}

uint32_t bsp_w25q64_read_id(void)
{
    uint8_t cmd = CMD_JEDEC_ID;
    uint8_t id[3];
    cs_low();
    spi_tx(&cmd, 1);
    spi_rx(id, 3);
    cs_high();
    return ((uint32_t)id[0] << 16) | ((uint32_t)id[1] << 8) | id[2];
}

uint8_t bsp_w25q64_init(void)
{
    uint32_t id = bsp_w25q64_read_id();
    uint8_t manuf = (uint8_t)(id >> 16);
    /* 华邦 EF；GD(兆易) C8 常见克隆。高低字节不校验（同厂不同容量） */
    return (manuf == 0xEF || manuf == 0xC8) ? 0 : 1;
}

void bsp_w25q64_read(uint32_t addr, uint8_t *buf, uint32_t len)
{
    uint8_t cmd = CMD_READ_DATA;
    cs_low();
    spi_tx(&cmd, 1);
    send_addr(addr);
    spi_rx(buf, (uint16_t)len);
    cs_high();
}

void bsp_w25q64_page_program(uint32_t addr, const uint8_t *buf, uint32_t len)
{
    while (len > 0) {
        uint32_t chunk = W25Q64_PAGE_SIZE - (addr % W25Q64_PAGE_SIZE);
        if (chunk > len) {
            chunk = len;
        }
        w25q64_write_enable();
        uint8_t cmd = CMD_PAGE_PROGRAM;
        cs_low();
        spi_tx(&cmd, 1);
        send_addr(addr);
        spi_tx(buf, (uint16_t)chunk);
        cs_high();
        w25q64_wait_busy();
        addr += chunk;
        buf += chunk;
        len -= chunk;
    }
}

void bsp_w25q64_sector_erase(uint32_t addr)
{
    w25q64_write_enable();
    uint8_t cmd = CMD_SECTOR_ERASE;
    cs_low();
    spi_tx(&cmd, 1);
    send_addr(addr);
    cs_high();
    w25q64_wait_busy();
}
