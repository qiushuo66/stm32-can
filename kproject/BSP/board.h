#ifndef BOARD_H
#define BOARD_H

#include <stdbool.h>
#include <stdint.h>

/* PA2: door key; PA4: mode key; both active high. PB8 lights the LED high. */
/* PC13: onboard run LED, using the usual active-low board wiring. */
#define BOARD_CORE_CLOCK_HZ UINT32_C(8000000)

void SystemInit(void);
void SysTick_Handler(void);
void board_init(void);
uint32_t board_millis(void);
/* True only when the user-confirmed external 8 MHz crystal drives SYSCLK. */
bool board_external_clock_ready(void);
bool board_button_pressed(void);
bool board_mode_button_pressed(void);
void board_led_write(bool on);
void board_run_led_write(bool on);

#endif
