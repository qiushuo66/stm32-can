#include "display.h"
#include "board.h"
#include "lcd.h"

#include <stdio.h>
#include <string.h>

#define ROWS 12U
#define COLS 30U

static char wanted[ROWS][COLS];
static char painted[ROWS][COLS];
static char text[COLS + 1U];
static unsigned int next_cell;
static uint32_t formatted_at_ms;
static uint16_t panel_id;
static bool first;

static void row_text(unsigned int row, const char *value)
{
    size_t length = strlen(value);
    if (length > COLS) {
        length = COLS;
    }
    memset(wanted[row], ' ', COLS);
    memcpy(wanted[row], value, length);
}

uint16_t display_init(void)
{
    panel_id = lcd_init();
    memset(painted, 0, sizeof(painted));
    memset(wanted, ' ', sizeof(wanted));
    next_cell = 0U;
    first = true;
    return panel_id;
}

void display_poll(const door_light_t *light, const display_can_t *can,
                  uint32_t now_ms)
{
    unsigned int scanned;
    if (first || (uint32_t)(now_ms - formatted_at_ms) >= UINT32_C(100)) {
        uint32_t elapsed = now_ms - light->closed_at_ms;
        uint32_t remaining = light->delay_active && elapsed < DOOR_LIGHT_OFF_DELAY_MS ?
                             DOOR_LIGHT_OFF_DELAY_MS - elapsed : 0U;
        const char *can_state = "STARTING";
        first = false;
        formatted_at_ms = now_ms;
        row_text(0U, "STM32F407  CAN DOOR LIGHT");
        (void)snprintf(text, sizeof(text), "LCD ID: %04X  %s", (unsigned int)panel_id,
                       panel_id == 0x9341U ? "ILI9341" : "CHECK PANEL");
        row_text(1U, text);
        (void)snprintf(text, sizeof(text), "DOOR: %s", light->door_open ? "OPEN" : "CLOSED");
        row_text(2U, text);
        (void)snprintf(text, sizeof(text), "MODE: %s",
                       light->mode == DOOR_LIGHT_MODE_AUTO ? "AUTO" :
                       light->mode == DOOR_LIGHT_MODE_FORCE_ON ? "FORCE ON" : "FORCE OFF");
        row_text(3U, text);
        (void)snprintf(text, sizeof(text), "LAMP: %s", light->lamp_on ? "ON" : "OFF");
        row_text(4U, text);
        (void)snprintf(text, sizeof(text), "OFF DELAY: %lu.%lu s",
                       (unsigned long)(remaining / 1000U),
                       (unsigned long)((remaining % 1000U) / 100U));
        row_text(5U, text);
        if (!board_external_clock_ready()) {
            can_state = "CLOCK FAIL / DISABLED";
        } else if (can->status == CAN_BUS_READY) {
            can_state = (can_bus_error_status() & UINT32_C(4)) != 0U ? "BUS OFF" : "READY 125k";
        } else if (can->status == CAN_BUS_INIT_TIMEOUT || can->status == CAN_BUS_START_TIMEOUT) {
            can_state = "INIT TIMEOUT";
        }
        (void)snprintf(text, sizeof(text), "CAN: %s", can_state);
        row_text(6U, text);
        (void)snprintf(text, sizeof(text), "RX:%lu TX:%lu",
                       (unsigned long)can->rx_count, (unsigned long)can->tx_count);
        row_text(7U, text);
        (void)snprintf(text, sizeof(text), "LAST:%03X DLC:%u DATA:%02X",
                       (unsigned int)can->rx_id, (unsigned int)can->rx_dlc,
                       (unsigned int)can->rx_first);
        row_text(8U, text);
        (void)snprintf(text, sizeof(text), "TX FAIL:%lu ESR:%08lX",
                       (unsigned long)can->tx_faults, (unsigned long)can_bus_error_status());
        row_text(9U, text);
        row_text(10U, "KEY0: DOOR   KEY1: MODE");
        (void)snprintf(text, sizeof(text), "UART:9600  UPTIME:%lu s",
                       (unsigned long)(now_ms / 1000U));
        row_text(11U, text);
    }
    for (scanned = 0U; scanned < ROWS * COLS; ++scanned) {
        unsigned int row = next_cell / COLS;
        unsigned int col = next_cell % COLS;
        next_cell = (next_cell + 1U) % (ROWS * COLS);
        if (wanted[row][col] != painted[row][col]) {
            lcd_draw_char((uint16_t)(col * 8U), (uint16_t)(8U + row * 25U),
                          wanted[row][col], row == 0U ? 0x07FFU : 0xFFFFU, 0U);
            painted[row][col] = wanted[row][col];
            break;
        }
    }
}
