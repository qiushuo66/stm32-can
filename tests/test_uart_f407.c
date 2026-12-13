#include "uart.h"
#include <stddef.h>
#include <stdio.h>
#include <string.h>

typedef struct { uint32_t address, value; } reg_t;
static reg_t registers[32];
static size_t used;
static uint32_t clock_hz;
static unsigned int checks, failures, tests, data_reads;
#define CHECK(x) do { ++checks; if (!(x)) { ++failures; printf("line %d: %s\n", __LINE__, #x); } } while (0)

static uint32_t *reg(uint32_t address)
{
    size_t i;
    for (i = 0U; i < used; ++i) if (registers[i].address == address) return &registers[i].value;
    if (used >= sizeof(registers) / sizeof(registers[0])) return &registers[0].value;
    registers[used].address = address; registers[used].value = 0U;
    return &registers[used++].value;
}
#define REG(a) (*reg(UINT32_C(a)))
uint32_t board_uart_clock_hz(void) { return clock_hz; }
uint32_t uart_test_read(uint32_t address)
{
    uint32_t value = *reg(address);
    if (address == UINT32_C(0x40011004)) {
        ++data_reads;
        REG(0x40011000) &= ~UINT32_C(0x2F);
    }
    return value;
}
void uart_test_write(uint32_t address, uint32_t value) { *reg(address) = value; }

int main(void)
{
    uint8_t value = 0U;
    ++tests; clock_hz = 84000000U;
    REG(0x40020000) = UINT32_C(0xAA800000);
    REG(0x40020024) = UINT32_C(0xAA000000);
    uart_init();
    CHECK(REG(0x40011008) == 8750U); /* APB2, not CPU clock. */
    CHECK(REG(0x4001100C) == 0x200CU);
    CHECK((REG(0x40020000) & ~UINT32_C(0x3C0000)) == UINT32_C(0xAA800000));
    CHECK((REG(0x40020000) & UINT32_C(0x3C0000)) == UINT32_C(0x280000));
    CHECK(REG(0x40020024) == UINT32_C(0xAA000770));
    CHECK((REG(0x4002000C) & UINT32_C(0x3C0000)) == 0U);
    ++tests; clock_hz = 16000000U; uart_init();
    CHECK(REG(0x40011008) == 1667U);
    ++tests; REG(0x40011000) = 0U;
    CHECK(uart_try_read(&value) == UART_READ_NONE);
    REG(0x40011004) = 0xA5U; REG(0x40011000) = 0x20U;
    CHECK(uart_try_read(&value) == UART_READ_BYTE); CHECK(value == 0xA5U);
    CHECK(uart_try_read(&value) == UART_READ_NONE);
    ++tests; REG(0x40011000) = 0x28U; value = 0x55U;
    CHECK(uart_try_read(&value) == UART_READ_ERROR); CHECK(value == 0x55U);
    CHECK(data_reads >= 4U); CHECK(uart_try_read(&value) == UART_READ_NONE);
    ++tests; REG(0x40011000) = 0U; REG(0x40011004) = 0x33U;
    CHECK(!uart_try_write(0x44U)); CHECK(REG(0x40011004) == 0x33U);
    REG(0x40011000) = 0x80U;
    CHECK(uart_try_write(0x44U)); CHECK(REG(0x40011004) == 0x44U);
    printf("F407 UART: %u tests, %u checks, %u failures\n", tests, checks, failures);
    return failures == 0U ? 0 : 1;
}
