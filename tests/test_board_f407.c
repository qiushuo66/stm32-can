#include "board.h"
#include <stddef.h>
#include <stdio.h>
#include <string.h>

typedef struct { uint32_t address, value; } reg_t;
static reg_t registers[32];
static size_t used;
static bool hse_ok, pll_ok, switch_ok;
static unsigned int checks, failures, tests;
#define CHECK(x) do { ++checks; if (!(x)) { ++failures; printf("line %d: %s\n", __LINE__, #x); } } while (0)

uint32_t *board_test_register(uint32_t address)
{
    size_t i;
    uint32_t *p;
    for (i = 0U; i < used; ++i) if (registers[i].address == address) break;
    if (i == used) {
        if (used >= sizeof(registers) / sizeof(registers[0])) {
            puts("Register fixture exhausted");
            return &registers[0].value;
        }
        registers[used].address = address;
        registers[used++].value = 0U;
    }
    p = &registers[i].value;
    if (address == UINT32_C(0x40023800)) {
        *p |= 2U;
        if (hse_ok && (*p & (1UL << 16)) != 0U) *p |= 1UL << 17;
        else *p &= ~(UINT32_C(1) << 17);
        if (pll_ok && (*p & (1UL << 24)) != 0U) *p |= 1UL << 25;
        else *p &= ~(UINT32_C(1) << 25);
    }
    if (address == UINT32_C(0x40023808)) {
        uint32_t sw = *p & 3U;
        *p &= ~UINT32_C(0xC);
        if (sw == 2U && switch_ok) *p |= 8U;
    }
    return p;
}
#define REG(a) (*board_test_register(UINT32_C(a)))

static void reset(bool hse, bool pll, bool clock_switch)
{
    memset(registers, 0, sizeof(registers)); used = 0U;
    hse_ok = hse; pll_ok = pll; switch_ok = clock_switch;
    SystemInit(); board_init();
}

int main(void)
{
    ++tests; reset(true, true, true);
    CHECK(board_external_clock_ready());
    CHECK(board_core_clock_hz() == 168000000U);
    CHECK(board_uart_clock_hz() == 84000000U);
    CHECK((REG(0x40023C00) & 7U) == 5U);
    CHECK(REG(0xE000E014) == 167999U);
    CHECK(REG(0xE000ED08) == UINT32_C(0x08000000));
    CHECK((REG(0x40021000) & 0x3C0U) == 0U);
    CHECK((REG(0x4002100C) & 0x3C0U) == 0x140U);
    CHECK((REG(0x40021400) & 0x3C0000U) == 0x140000U);
    ++tests;
    REG(0x40021010) = 0x18U;
    CHECK(!board_button_pressed() && !board_mode_button_pressed());
    REG(0x40021010) = 0x08U;
    CHECK(board_button_pressed() && !board_mode_button_pressed());
    REG(0x40021010) = 0x10U;
    CHECK(!board_button_pressed() && board_mode_button_pressed());
    board_led_write(true); CHECK(REG(0x40021418) == (1UL << 25));
    board_led_write(false); CHECK(REG(0x40021418) == (1UL << 9));
    board_run_led_write(true); CHECK(REG(0x40021418) == (1UL << 26));
    board_run_led_write(false); CHECK(REG(0x40021418) == (1UL << 10));
    ++tests;
    CHECK(board_millis() == 0U); SysTick_Handler(); SysTick_Handler();
    CHECK(board_millis() == 2U);
    ++tests; reset(false, true, true);
    CHECK(!board_external_clock_ready()); CHECK(board_core_clock_hz() == 16000000U);
    CHECK(board_uart_clock_hz() == 16000000U); CHECK(REG(0xE000E014) == 15999U);
    ++tests; reset(true, false, true);
    CHECK(!board_external_clock_ready()); CHECK(board_core_clock_hz() == 16000000U);
    CHECK(board_uart_clock_hz() == 16000000U); CHECK(REG(0xE000E014) == 15999U);
    ++tests; reset(true, true, false);
    CHECK(!board_external_clock_ready()); CHECK(board_uart_clock_hz() == 16000000U);
    CHECK(REG(0xE000E014) == 15999U);
    printf("F407 board: %u tests, %u checks, %u failures\n", tests, checks, failures);
    return failures == 0U ? 0 : 1;
}
