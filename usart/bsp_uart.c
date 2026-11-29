/* bsp_uart.c -- USART1：printf 重定向 + 中断逐字节接收 + 行缓冲。
 *
 * 注意：
 *  - Keil 必须勾选 Use MicroLIB，printf 才走 fputc。
 *  - 只在主循环调用 printf（阻塞发送）；ISR 内禁止 printf。
 *  - HAL_UART_RxCpltCallback 由本文件提供（同名覆盖 HAL 弱函数），
 *    请勿在 CubeMX 生成的 main.c 中再定义同名回调。
 */
#include "bsp_uart.h"
#include "stm32f1xx_hal.h"
#include <stdio.h>

extern UART_HandleTypeDef huart1;   /* main.c 定义，CubeMX 工程中为 extern */

/* ---------------- printf 重定向 ---------------- */
int fputc(int ch, FILE *f)
{
    (void)f;
    uint8_t b = (uint8_t)ch;
    HAL_UART_Transmit(&huart1, &b, 1, 20);
    return ch;
}

/* ---------------- RX 行接收 ---------------- */
#define UART_LINE_MAX  63

static uint8_t  s_rx_byte;
static volatile char s_line[UART_LINE_MAX + 1];
static volatile uint8_t s_len;          /* 正在接收的字节数 */
static volatile uint8_t s_ready_len;    /* 已完成行的长度（ISR 收尾时保存） */
static volatile uint8_t s_line_ready;

void bsp_uart_init(void)
{
    s_len = 0;
    s_ready_len = 0;
    s_line_ready = 0;
    HAL_UART_Receive_IT(&huart1, &s_rx_byte, 1);
}

void bsp_uart_send(const uint8_t *p, uint16_t n)
{
    HAL_UART_Transmit(&huart1, (uint8_t *)p, n, 50);
}

/* ISR 上下文调用（HAL_UART_RxCpltCallback） */
void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart)
{
    if (huart != &huart1) {
        return;
    }
    if (s_rx_byte == '\r' || s_rx_byte == '\n') {
        if (s_len) {                /* 有内容才算一行（过滤 CRLF 的第二字节） */
            s_ready_len = s_len;    /* 先保存长度，再清接收计数 */
            s_line_ready = 1;
            s_len = 0;
        }
    } else if (s_len < UART_LINE_MAX) {
        s_line[s_len++] = (char)s_rx_byte;
    }
    HAL_UART_Receive_IT(&huart1, &s_rx_byte, 1);
}

/* UART 错误回调（溢出 ORE / 噪声 NE / 帧错误 FE）：
 * HAL 出错后会停止接收，若不重新武装，串口从此收不到任何数据。 */
void HAL_UART_ErrorCallback(UART_HandleTypeDef *huart)
{
    if (huart != &huart1) {
        return;
    }
    __HAL_UART_CLEAR_OREFLAG(huart);
    __HAL_UART_CLEAR_NEFLAG(huart);
    __HAL_UART_CLEAR_FEFLAG(huart);
    __HAL_UART_CLEAR_PEFLAG(huart);
    s_len = 0;
    HAL_UART_Receive_IT(&huart1, &s_rx_byte, 1);
}

uint8_t bsp_uart_get_line(char *buf, uint8_t max)
{
    if (!s_line_ready) {
        return 0;
    }
    uint8_t n = s_ready_len;        /* 完成行的长度（s_len 已被 ISR 清零） */
    for (uint8_t i = 0; i < n && i < max - 1; i++) {
        buf[i] = s_line[i];
    }
    buf[n < max - 1 ? n : max - 1] = '\0';
    s_line_ready = 0;
    return 1;
}
