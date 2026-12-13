#include "board.h"

/* Register layout checked against the STM32F10xxx reference manual. */
#ifdef BOARD_TEST
uint32_t *board_test_register(uint32_t address);
#define REG32(address) (*board_test_register(address))
#else
#define REG32(address) (*(volatile uint32_t *)(address))
#endif
#define RCC_CR        REG32(0x40021000UL)
#define RCC_CFGR      REG32(0x40021004UL)
#define RCC_CIR       REG32(0x40021008UL)
#define RCC_APB2ENR   REG32(0x40021018UL)
#define GPIOA_CRL     REG32(0x40010800UL)
#define GPIOA_IDR     REG32(0x40010808UL)
#define GPIOA_BSRR    REG32(0x40010810UL)
#define GPIOB_CRH     REG32(0x40010C04UL)
#define GPIOB_BSRR    REG32(0x40010C10UL)
#define GPIOC_CRH     REG32(0x40011004UL)
#define GPIOC_BSRR    REG32(0x40011010UL)
#define SCB_VTOR      REG32(0xE000ED08UL)
#define SYSTICK_CTRL  REG32(0xE000E010UL)
#define SYSTICK_LOAD  REG32(0xE000E014UL)
#define SYSTICK_VAL   REG32(0xE000E018UL)

#define BUTTON_PIN      (UINT32_C(1) << 2)
#define MODE_BUTTON_PIN (UINT32_C(1) << 4)
#define LED_PIN         (UINT32_C(1) << 8)
#define RUN_LED_PIN     (UINT32_C(1) << 13)

static volatile uint32_t milliseconds;

/* Called by the ST startup before C data initialization: no globals used here. */
void SystemInit(void)
{
    uint32_t attempts;

    /* Start safely on HSI, then use the user-confirmed 8 MHz crystal.
     * Both sources run at 8 MHz: UART/SysTick divisors stay the same.
     * If HSE fails, main still runs on HSI and reports CAN disabled.
     */
    RCC_CR |= UINT32_C(1);
    while ((RCC_CR & (UINT32_C(1) << 1)) == 0U) {
    }

    RCC_CFGR &= ~UINT32_C(3);
    while ((RCC_CFGR & UINT32_C(0x0C)) != 0U) {
    }
    RCC_CFGR = 0U; /* HSI, AHB /1, APB1 /1, APB2 /1. */
    RCC_CR &= ~((UINT32_C(1) << 16) | (UINT32_C(1) << 18) |
                (UINT32_C(1) << 19) | (UINT32_C(1) << 24));
    RCC_CIR = UINT32_C(0x009F0000);
    RCC_CR |= UINT32_C(1) << 16;
    attempts = UINT32_C(250000);
    while ((RCC_CR & (UINT32_C(1) << 17)) == 0U && attempts != 0U) {
        --attempts;
    }
    if ((RCC_CR & (UINT32_C(1) << 17)) != 0U) {
        RCC_CFGR = UINT32_C(1); /* HSE, AHB /1, APB1 /1, APB2 /1. */
        attempts = UINT32_C(250000);
        while ((RCC_CFGR & UINT32_C(0x0C)) != UINT32_C(4) && attempts != 0U) {
            --attempts;
        }
        if ((RCC_CFGR & UINT32_C(0x0C)) != UINT32_C(4)) {
            RCC_CFGR &= ~UINT32_C(3); /* Request HSI on a switch failure. */
        }
    }
    SCB_VTOR = UINT32_C(0x08000000);
}

void board_init(void)
{
    uint32_t enabled;

    RCC_APB2ENR |= (UINT32_C(1) << 2) | (UINT32_C(1) << 3) |
                   (UINT32_C(1) << 4);
    enabled = RCC_APB2ENR; /* Read back after enabling the GPIO clocks. */
    (void)enabled;

    /* Set output latches before changing pin modes, keeping PB8 initially low. */
    /* ODR=0 selects the pull-down for both active-high inputs. */
    GPIOA_BSRR = (BUTTON_PIN | MODE_BUTTON_PIN) << 16;
    GPIOB_BSRR = LED_PIN << 16;
    GPIOC_BSRR = RUN_LED_PIN; /* Onboard PC13 LED starts off (active low). */
    GPIOA_CRL = (GPIOA_CRL & ~((UINT32_C(0xF) << 8) |
                              (UINT32_C(0xF) << 16))) |
                (UINT32_C(0x8) << 8) | (UINT32_C(0x8) << 16);
    /* PA2 and PA4: CNF=10, MODE=00 (input pull-up/pull-down). */
    GPIOB_CRH = (GPIOB_CRH & ~UINT32_C(0xF)) |
                UINT32_C(0x2); /* PB8: general push-pull, max 2 MHz. */
    GPIOC_CRH = (GPIOC_CRH & ~(UINT32_C(0xF) << 20)) |
                (UINT32_C(0x2) << 20); /* PC13: push-pull, max 2 MHz. */

    milliseconds = 0U;
    SYSTICK_CTRL = 0U;
    SYSTICK_LOAD = BOARD_CORE_CLOCK_HZ / UINT32_C(1000) - 1U;
    SYSTICK_VAL = 0U;
    SYSTICK_CTRL = UINT32_C(7); /* HCLK, interrupt enabled, counter enabled. */
}

void SysTick_Handler(void)
{
    ++milliseconds;
}

uint32_t board_millis(void)
{
    return milliseconds;
}

bool board_external_clock_ready(void)
{
    return (RCC_CR & (UINT32_C(1) << 17)) != 0U &&
           (RCC_CFGR & UINT32_C(0x0C)) == UINT32_C(4);
}

bool board_button_pressed(void)
{
    return (GPIOA_IDR & BUTTON_PIN) != 0U;
}

bool board_mode_button_pressed(void)
{
    return (GPIOA_IDR & MODE_BUTTON_PIN) != 0U;
}

void board_led_write(bool on)
{
    GPIOB_BSRR = on ? LED_PIN : (LED_PIN << 16);
}

void board_run_led_write(bool on)
{
    /* The usual onboard PC13 LED is lit by sinking current. */
    GPIOC_BSRR = on ? (RUN_LED_PIN << 16) : RUN_LED_PIN;
}
