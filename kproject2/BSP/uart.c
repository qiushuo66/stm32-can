#include "uart.h"
#include "board.h"

#ifdef UART_TEST
uint32_t uart_test_read(uint32_t address);
void uart_test_write(uint32_t address, uint32_t value);
#define READ32(a) uart_test_read(a)
#define WRITE32(a, v) uart_test_write(a, v)
#else
#define READ32(a) (*(volatile uint32_t *)(a))
#define WRITE32(a, v) (*(volatile uint32_t *)(a) = (v))
#endif

#define AHB1 UINT32_C(0x40023830)
#define APB2 UINT32_C(0x40023844)
#define MODER UINT32_C(0x40020000)
#define OTYPER UINT32_C(0x40020004)
#define PUPDR UINT32_C(0x4002000C)
#define BSRR UINT32_C(0x40020018)
#define AFRH UINT32_C(0x40020024)
#define SR UINT32_C(0x40011000)
#define DR UINT32_C(0x40011004)
#define BRR UINT32_C(0x40011008)
#define CR1 UINT32_C(0x4001100C)
#define CR2 UINT32_C(0x40011010)
#define CR3 UINT32_C(0x40011014)

void uart_init(void)
{
    WRITE32(AHB1, READ32(AHB1) | UINT32_C(1));
    (void)READ32(AHB1);
    WRITE32(APB2, READ32(APB2) | (UINT32_C(1) << 4));
    (void)READ32(APB2);
    WRITE32(CR1, 0U);
    WRITE32(CR2, 0U);
    WRITE32(CR3, 0U);
    WRITE32(BRR, (board_uart_clock_hz() + UART_BAUD_RATE / 2U) / UART_BAUD_RATE);
    WRITE32(BSRR, UINT32_C(1) << 9);
    WRITE32(OTYPER, READ32(OTYPER) & ~UINT32_C(0x600));
    /* No internal pulls: CH340C may drive RX at 5 V; PA10 is FT. */
    WRITE32(PUPDR, READ32(PUPDR) & ~UINT32_C(0x3C0000));
    WRITE32(AFRH, (READ32(AFRH) & ~UINT32_C(0xFF0)) | UINT32_C(0x770));
    WRITE32(MODER, (READ32(MODER) & ~UINT32_C(0x3C0000)) | UINT32_C(0x280000));
    (void)READ32(SR);
    (void)READ32(DR);
    WRITE32(CR1, UINT32_C(0x200C)); /* UE, TE, RE; 9600 8N1. */
}

uart_read_result_t uart_try_read(uint8_t *byte)
{
    uint32_t status = READ32(SR);
    if ((status & UINT32_C(0xF)) != 0U) {
        (void)READ32(DR);
        return UART_READ_ERROR;
    }
    if ((status & UINT32_C(0x20)) == 0U) {
        return UART_READ_NONE;
    }
    *byte = (uint8_t)READ32(DR);
    return UART_READ_BYTE;
}

bool uart_try_write(uint8_t byte)
{
    if ((READ32(SR) & UINT32_C(0x80)) == 0U) {
        return false;
    }
    WRITE32(DR, byte);
    return true;
}
