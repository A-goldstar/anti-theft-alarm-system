/* bsp_uart.h -- printf 重定向 + 串口行接收（USART1 115200-8N1） */
#ifndef __BSP_UART_H
#define __BSP_UART_H

#include <stdint.h>

void    bsp_uart_init(void);                       /* 启动逐字节 RX 中断接收 */
void    bsp_uart_send(const uint8_t *p, uint16_t n);
uint8_t bsp_uart_get_line(char *buf, uint8_t max); /* 1 = 收到一行（\r/\n 结尾已去掉） */

#endif /* __BSP_UART_H */
