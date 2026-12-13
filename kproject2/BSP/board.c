#include "board.h"

#ifdef BOARD_TEST
uint32_t *board_test_register(uint32_t address);
#define REG32(address) (*board_test_register(address))
#else
#define REG32(address) (*(volatile uint32_t *)(address))
#endif

/* STM32F407 / RM0090. HSE=8 MHz, PLL=168 MHz, APB1=42, APB2=84 MHz. */
#define RCC_CR       REG32(0x40023800UL)
#define RCC_PLLCFGR  REG32(0x40023804UL)
#define RCC_CFGR     REG32(0x40023808UL)
#define RCC_AHB1ENR  REG32(0x40023830UL)
#define RCC_APB1ENR  REG32(0x40023840UL)
#define PWR_CR       REG32(0x40007000UL)
#define FLASH_ACR    REG32(0x40023C00UL)
#define GPIOE_MODER  REG32(0x40021000UL)
#define GPIOE_PUPDR  REG32(0x4002100CUL)
#define GPIOE_IDR    REG32(0x40021010UL)
#define GPIOF_MODER  REG32(0x40021400UL)
#define GPIOF_OTYPER REG32(0x40021404UL)
#define GPIOF_PUPDR  REG32(0x4002140CUL)
#define GPIOF_BSRR   REG32(0x40021418UL)
#define SCB_VTOR     REG32(0xE000ED08UL)
#define SCB_CPACR    REG32(0xE000ED88UL)
#define SYSTICK_CTRL REG32(0xE000E010UL)
#define SYSTICK_LOAD REG32(0xE000E014UL)
#define SYSTICK_VAL  REG32(0xE000E018UL)

#define PLL_CONFIG UINT32_C(0x07405408) /* M=8,N=336,P=2,Q=7,HSE. */
#define CLOCK_ATTEMPTS UINT32_C(250000)
#define KEY_MASK UINT32_C(0x3C0)  /* PE3/4 mode and pull fields. */
#define LED_MASK UINT32_C(0x3C0000) /* PF9/10 mode and pull fields. */

static volatile uint32_t milliseconds;

static bool wait_bits(uint32_t address, uint32_t mask, uint32_t expected)
{
    uint32_t remaining = CLOCK_ATTEMPTS;
    while ((REG32(address) & mask) != expected && remaining != 0U) {
        --remaining;
    }
    return (REG32(address) & mask) == expected;
}

/* Called by startup before initialized C data exists: no globals are used. */
void SystemInit(void)
{
    SCB_CPACR |= UINT32_C(0x00F00000);
#ifndef BOARD_TEST
    __asm { DSB }
    __asm { ISB }
#endif
    SCB_VTOR = UINT32_C(0x08000000);
    RCC_CR |= UINT32_C(1);
    (void)wait_bits(UINT32_C(0x40023800), UINT32_C(2), UINT32_C(2));
    RCC_CFGR &= ~UINT32_C(3);
    if (!wait_bits(UINT32_C(0x40023808), UINT32_C(0xC), 0U)) {
        return;
    }
    RCC_CFGR = 0U;
    RCC_CR &= ~UINT32_C(0x010D0000); /* PLL, CSS, HSE bypass and HSE off. */
    if (!wait_bits(UINT32_C(0x40023800), UINT32_C(0x02000000), 0U)) {
        return;
    }
    RCC_APB1ENR |= UINT32_C(1) << 28;
    (void)RCC_APB1ENR;
    PWR_CR |= UINT32_C(1) << 14; /* Voltage scale 1 at 3.3 V. */
    FLASH_ACR = UINT32_C(0x705); /* 5 wait states, prefetch, I/D cache. */
    RCC_CR |= UINT32_C(1) << 16;
    if (!wait_bits(UINT32_C(0x40023800), UINT32_C(1) << 17,
                   UINT32_C(1) << 17)) {
        return; /* HSI 16 MHz keeps GPIO/UART usable; CAN remains disabled. */
    }
    RCC_PLLCFGR = PLL_CONFIG;
    RCC_CFGR = UINT32_C(0x9400); /* HCLK /1, APB1 /4, APB2 /2. */
    RCC_CR |= UINT32_C(1) << 24;
    if (!wait_bits(UINT32_C(0x40023800), UINT32_C(1) << 25,
                   UINT32_C(1) << 25)) {
        RCC_CFGR = 0U;
        RCC_CR &= ~(UINT32_C(1) << 24);
        return;
    }
    RCC_CFGR = (RCC_CFGR & ~UINT32_C(3)) | UINT32_C(2);
    if (!wait_bits(UINT32_C(0x40023808), UINT32_C(0xC), UINT32_C(8))) {
        RCC_CFGR &= ~UINT32_C(3);
        if (wait_bits(UINT32_C(0x40023808), UINT32_C(0xC), 0U)) {
            RCC_CFGR = 0U;
            RCC_CR &= ~(UINT32_C(1) << 24);
        }
    }
}

bool board_external_clock_ready(void)
{
    return (RCC_CFGR & UINT32_C(0xFCFC)) == UINT32_C(0x9408) &&
           (RCC_CR & UINT32_C(0x02020000)) == UINT32_C(0x02020000) &&
           RCC_PLLCFGR == PLL_CONFIG;
}

uint32_t board_core_clock_hz(void)
{
    /* SystemInit deliberately returns to HSI on supported clock failures. */
    return board_external_clock_ready() ? BOARD_CORE_CLOCK_HZ : UINT32_C(16000000);
}

uint32_t board_uart_clock_hz(void)
{
    return board_external_clock_ready() ? BOARD_APB2_CLOCK_HZ : UINT32_C(16000000);
}

void board_init(void)
{
    RCC_AHB1ENR |= (UINT32_C(1) << 4) | (UINT32_C(1) << 5);
    (void)RCC_AHB1ENR;
    GPIOF_BSRR = (UINT32_C(1) << 9) | (UINT32_C(1) << 10);
    GPIOF_OTYPER &= ~UINT32_C(0x600);
    GPIOF_PUPDR &= ~LED_MASK;
    GPIOF_MODER = (GPIOF_MODER & ~LED_MASK) | UINT32_C(0x140000);
    GPIOE_MODER &= ~KEY_MASK;
    GPIOE_PUPDR = (GPIOE_PUPDR & ~KEY_MASK) | UINT32_C(0x140);
    milliseconds = 0U;
    SYSTICK_CTRL = 0U;
    SYSTICK_LOAD = board_core_clock_hz() / UINT32_C(1000) - 1U;
    SYSTICK_VAL = 0U;
    SYSTICK_CTRL = UINT32_C(7);
}

void SysTick_Handler(void) { ++milliseconds; }
uint32_t board_millis(void) { return milliseconds; }
bool board_button_pressed(void) { return (GPIOE_IDR & (UINT32_C(1) << 4)) == 0U; }
bool board_mode_button_pressed(void) { return (GPIOE_IDR & (UINT32_C(1) << 3)) == 0U; }
void board_led_write(bool on) { GPIOF_BSRR = UINT32_C(1) << (on ? 25 : 9); }
void board_run_led_write(bool on) { GPIOF_BSRR = UINT32_C(1) << (on ? 26 : 10); }

void board_startup_delay_ms(uint32_t delay_ms)
{
    uint32_t started = board_millis();
    while ((uint32_t)(board_millis() - started) < delay_ms) {
        /* LCD reset/sleep-out only, before the event loop starts. */
    }
}
