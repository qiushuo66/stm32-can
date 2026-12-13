#include "uart.h"
#include "board.h"

/* USART1 register layout checked against the project's STM32 reference manual. */
#define REG32(address) (*(volatile uint32_t *)(address))
#define RCC_APB2ENR REG32(0x40021018UL)
#define GPIOA_CRH   REG32(0x40010804UL)
#define GPIOA_BSRR  REG32(0x40010810UL)
#define USART1_SR   REG32(0x40013800UL)
#define USART1_DR   REG32(0x40013804UL)
#define USART1_BRR  REG32(0x40013808UL)
#define USART1_CR1  REG32(0x4001380CUL)
#define USART1_CR2  REG32(0x40013810UL)
#define USART1_CR3  REG32(0x40013814UL)

#define USART_RXNE (UINT32_C(1) << 5)
#define USART_TXE  (UINT32_C(1) << 7)
#define USART_RX_ERRORS UINT32_C(0x0F) /* PE, FE, NE, ORE. */

void uart_init(void)
{
    uint32_t readback;

    RCC_APB2ENR |= (UINT32_C(1) << 2) | (UINT32_C(1) << 14);
    readback = RCC_APB2ENR;
    (void)readback;

    USART1_CR1 = 0U;
    USART1_CR2 = 0U; /* One stop bit. */
    USART1_CR3 = 0U; /* No DMA, interrupts, RTS or CTS. */
    USART1_BRR = (BOARD_CORE_CLOCK_HZ + UART_BAUD_RATE / 2U) / UART_BAUD_RATE;

    /* TX idles high. RX has no internal pull: this preserves PA10 FT use
     * with compatible 3.3 V / 5 V TTL sources while the MCU is powered.
     */
    GPIOA_BSRR = UINT32_C(1) << 9;
    GPIOA_CRH = (GPIOA_CRH & ~((UINT32_C(0xF) << 4) |
                              (UINT32_C(0xF) << 8))) |
                (UINT32_C(0xA) << 4) | (UINT32_C(0x4) << 8);
    /* PA9: alternate push-pull 2 MHz; PA10: floating digital input. */

    readback = USART1_SR;
    readback = USART1_DR; /* Clear any stale receive flags, in SR then DR order. */
    (void)readback;
    USART1_CR1 = (UINT32_C(1) << 13) | (UINT32_C(1) << 3) |
                 (UINT32_C(1) << 2); /* UE, TE, RE; 8 data bits, no parity. */
}

uart_read_result_t uart_try_read(uint8_t *byte)
{
    uint32_t status = USART1_SR;

    if ((status & USART_RX_ERRORS) != 0U) {
        uint32_t discarded = USART1_DR;
        (void)discarded;
        return UART_READ_ERROR;
    }
    if ((status & USART_RXNE) == 0U) {
        return UART_READ_NONE;
    }
    *byte = (uint8_t)USART1_DR;
    return UART_READ_BYTE;
}

bool uart_try_write(uint8_t byte)
{
    if ((USART1_SR & USART_TXE) == 0U) {
        return false;
    }
    USART1_DR = byte;
    return true;
}
