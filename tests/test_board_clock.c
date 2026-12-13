#include "board.h"

#include <stddef.h>
#include <stdio.h>

#define CR UINT32_C(0x40021000)
#define CFGR UINT32_C(0x40021004)

typedef struct { uint32_t address; uint32_t value; } reg_t;
static reg_t regs[24];
static size_t count;
static bool crystal_present, switch_works;
static unsigned int checks, failures, tests, accesses;

static void check(bool ok, const char *name, int line)
{
    ++checks;
    if (!ok) { ++failures; printf("line %d: %s\n", line, name); }
}
#define CHECK(x) check((x), #x, __LINE__)

uint32_t *board_test_register(uint32_t address)
{
    size_t i;
    ++accesses;
    for (i = 0U; i < count; ++i) if (regs[i].address == address) break;
    if (i == count) {
        if (count >= sizeof(regs) / sizeof(regs[0])) {
            CHECK(false); return &regs[0].value;
        }
        regs[count].address = address; regs[count++].value = 0U;
    }
    if (address == CR) {
        if ((regs[i].value & 1U) != 0U) regs[i].value |= 2U;
        if ((regs[i].value & UINT32_C(0x10000)) != 0U && crystal_present)
            regs[i].value |= UINT32_C(0x20000);
        else regs[i].value &= ~UINT32_C(0x20000);
    }
    if (address == CFGR) {
        uint32_t source = regs[i].value & 3U;
        if (source == 0U) regs[i].value &= ~UINT32_C(0xC);
        if (source == 1U && crystal_present && switch_works)
            regs[i].value = (regs[i].value & ~UINT32_C(0xC)) | 4U;
    }
    return &regs[i].value;
}

static void setup(bool present, bool can_switch)
{
    count = 0U; accesses = 0U;
    crystal_present = present; switch_works = can_switch;
    *board_test_register(CR) = 1U;
}

int main(void)
{
    ++tests; setup(true, true); SystemInit();
    CHECK(board_external_clock_ready());
    CHECK((*board_test_register(CFGR) & UINT32_C(0xFFF0)) == 0U);
    CHECK(*board_test_register(UINT32_C(0xE000ED08)) == UINT32_C(0x08000000));
    CHECK(accesses < 100U);

    ++tests; setup(false, false); SystemInit();
    CHECK(!board_external_clock_ready());
    CHECK((*board_test_register(CFGR) & 0xFU) == 0U);
    CHECK(accesses < 250100U); /* HSE failure must not hang startup. */
    board_init(); SysTick_Handler(); SysTick_Handler();
    CHECK(board_millis() == 2U);
    CHECK(*board_test_register(UINT32_C(0xE000E014)) == 7999U);

    ++tests; setup(true, false); SystemInit();
    CHECK(!board_external_clock_ready());
    CHECK((*board_test_register(CFGR) & 3U) == 0U);
    CHECK(accesses < 250100U);

    printf("Board clock: %u tests, %u checks, %u failures\n", tests, checks, failures);
    return failures == 0U ? 0 : 1;
}
