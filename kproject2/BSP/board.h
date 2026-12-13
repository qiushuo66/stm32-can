#ifndef BOARD_H
#define BOARD_H

#include <stdbool.h>
#include <stdint.h>

/* KF56-12: KEY0 PE4, KEY1 PE3; DS0 PF9, DS1 PF10; all active low. */
#define BOARD_CORE_CLOCK_HZ UINT32_C(168000000)
#define BOARD_APB1_CLOCK_HZ UINT32_C(42000000)
#define BOARD_APB2_CLOCK_HZ UINT32_C(84000000)

void SystemInit(void);
void SysTick_Handler(void);
void board_init(void);
uint32_t board_millis(void);
uint32_t board_core_clock_hz(void);
uint32_t board_uart_clock_hz(void);
bool board_external_clock_ready(void);
bool board_button_pressed(void);
bool board_mode_button_pressed(void);
void board_led_write(bool on);
void board_run_led_write(bool on);
/* Startup-only delay. Never used to implement door-light timing. */
void board_startup_delay_ms(uint32_t delay_ms);

#endif
