#ifndef UART_H
#define UART_H

#include <stdbool.h>
#include <stdint.h>

#define UART_BAUD_RATE UINT32_C(9600)

typedef enum {
    UART_READ_NONE = 0,
    UART_READ_BYTE,
    UART_READ_ERROR
} uart_read_result_t;

/* USART1 default mapping: PA9 TX, PA10 RX; 9600 baud, 8N1, no flow control.
 * Call after board_init(); APB2 must use BOARD_CORE_CLOCK_HZ without division.
 * Poll from one main-loop context. None of these functions waits for a byte.
 * Deliver a read error to the line parser before processing later bytes.
 */
void uart_init(void);
uart_read_result_t uart_try_read(uint8_t *byte);
bool uart_try_write(uint8_t byte);

#endif
