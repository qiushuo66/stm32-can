#include "board.h"
#include "button_debounce.h"
#include "can_bus.h"
#include "can_commands.h"
#include "door_light.h"
#include "serial_console.h"
#include "uart.h"

#include <stdio.h>

#define RUN_LED_HALF_PERIOD_MS UINT32_C(500)

/* Keep the line buffer and TX queue out of the small main stack. */
static serial_console_t console;
static char can_log[96];
static can_commands_t can_commands;
static const can_bus_frame_t heartbeat = {
    UINT16_C(0x123), 8U, {0x11, 0x22, 0x33, 0x44, 0x55, 0x66, 0x77, 0x88}
};

static void log_can_receive(const can_bus_frame_t *frame)
{
    unsigned int i;
    unsigned int used = (unsigned int)snprintf(can_log, sizeof(can_log),
        "CAN RX ID=%03X DLC=%u DATA=", (unsigned int)frame->id,
        (unsigned int)frame->dlc);

    for (i = 0U; i < frame->dlc; ++i) {
        used += (unsigned int)snprintf(can_log + used, sizeof(can_log) - used,
            "%s%02X", i == 0U ? "" : " ", (unsigned int)frame->data[i]);
    }
    (void)snprintf(can_log + used, sizeof(can_log) - used, "\r\n");
    serial_console_log_line(&console, can_log);
}

int main(void)
{
    button_debounce_t door_button;
    button_debounce_t mode_button;
    door_light_t light;
    uint32_t startup_ms;
    uint32_t run_led_changed_at_ms;
    bool run_led_on = true;
    bool can_enabled;
    bool was_bus_off = false;
    can_bus_status_t last_can_status = CAN_BUS_OFF;
    uint32_t heartbeat_at_ms;
    uint16_t tx_id = 0U;

    board_init();
    board_run_led_write(run_led_on);
    uart_init();
    startup_ms = board_millis();
    run_led_changed_at_ms = startup_ms;
    button_debounce_init(&door_button, board_button_pressed(), startup_ms);
    button_debounce_init(&mode_button, board_mode_button_pressed(), startup_ms);
    door_light_init(&light);
    serial_console_init(&console, &light);
    can_commands_init(&can_commands);
    heartbeat_at_ms = startup_ms;
    can_enabled = board_external_clock_ready();
    if (can_enabled) {
        serial_console_log_line(&console, "CLOCK HSE 8000000\r\n");
        serial_console_log_line(&console, "CAN NORMAL START BITRATE=125000\r\n");
        serial_console_log_line(&console, "CAN CONTROL READY REQ=200 RSP=201 DLC=1\r\n");
        can_bus_start(startup_ms);
    } else {
        serial_console_log_line(&console, "CLOCK FAIL HSE_NOT_READY; CAN DISABLED\r\n");
    }

    for (;;) {
        bool raw_door_pressed = board_button_pressed();
        bool raw_mode_pressed = board_mode_button_pressed();
        uint32_t now_ms = board_millis();
        bool door_pressed = button_debounce_update(&door_button,
                                                   raw_door_pressed, now_ms);
        bool mode_pressed = button_debounce_update(&mode_button,
                                                   raw_mode_pressed, now_ms);
        uint8_t byte;
        unsigned int received;

        /* Blink from main, so an interrupt alone cannot fake a running loop. */
        if ((uint32_t)(now_ms - run_led_changed_at_ms) >=
            RUN_LED_HALF_PERIOD_MS) {
            run_led_changed_at_ms = now_ms;
            run_led_on = !run_led_on;
            board_run_led_write(run_led_on);
        }

        /* Independent debouncers feed one serialized state-machine update. */
        door_light_update(&light, door_pressed, mode_pressed, now_ms);

        if (can_enabled) {
            can_bus_status_t can_status = can_bus_poll(now_ms);
            can_bus_tx_result_t result = can_bus_take_tx_result();
            unsigned int drained;
            can_bus_frame_t frame;
            const can_bus_frame_t *reply;
            bool bus_off = (can_bus_error_status() & UINT32_C(4)) != 0U;

            if (can_status != last_can_status) {
                if (can_status == CAN_BUS_READY) {
                    serial_console_log_line(&console, "CAN NORMAL READY\r\n");
                } else if (can_status == CAN_BUS_INIT_TIMEOUT) {
                    serial_console_log_line(&console, "CAN FAIL INIT_TIMEOUT\r\n");
                } else if (can_status == CAN_BUS_START_TIMEOUT) {
                    serial_console_log_line(&console, "CAN FAIL START_TIMEOUT\r\n");
                }
                last_can_status = can_status;
            }
            if (bus_off != was_bus_off) {
                serial_console_log_line(&console, bus_off ?
                    "CAN BUS_OFF\r\n" : "CAN BUS_RECOVERED\r\n");
                was_bus_off = bus_off;
            }
            if (result != CAN_BUS_TX_NONE) {
                if (result == CAN_BUS_TX_OK) {
                    (void)snprintf(can_log, sizeof(can_log),
                        "CAN TX OK ID=%03X\r\n", (unsigned int)tx_id);
                } else {
                    (void)snprintf(can_log, sizeof(can_log),
                        "CAN TX %s ID=%03X ESR=%08lX\r\n",
                        result == CAN_BUS_TX_TIMEOUT ? "TIMEOUT" : "ERROR",
                        (unsigned int)tx_id, (unsigned long)can_bus_error_status());
                }
                serial_console_log_line(&console, can_log);
            }
            if (can_bus_take_overrun()) {
                serial_console_log_line(&console, "CAN RX OVERRUN\r\n");
            }
            /* Reserve reply space before applying any CAN command. */
            for (drained = 0U; drained < 3U; ++drained) {
                if (!can_bus_try_receive(&frame)) {
                    break;
                }
                log_can_receive(&frame);
                if (can_commands_receive(&can_commands, &light, &frame,
                                         now_ms) == CAN_COMMANDS_BUSY) {
                    serial_console_log_line(&console, "CAN REPLY DROP BUSY\r\n");
                }
            }
            reply = can_commands_reply_peek(&can_commands);
            if (reply != NULL) {
                if (can_bus_try_send(reply, now_ms)) {
                    tx_id = reply->id;
                    can_commands_reply_consume(&can_commands);
                }
            } else if ((uint32_t)(now_ms - heartbeat_at_ms) >= UINT32_C(1000) &&
                       can_bus_try_send(&heartbeat, now_ms)) {
                tx_id = heartbeat.id;
                heartbeat_at_ms = now_ms;
            }
        }

        /* A bounded amount of RX work keeps button/timer service responsive.
         * Ordering is buttons, CAN, then UART; the latest complete command wins.
         */
        for (received = 0U; received < 8U; ++received) {
            uart_read_result_t result = uart_try_read(&byte);
            if (result == UART_READ_NONE) {
                break;
            }
            if (result == UART_READ_ERROR) {
                serial_console_rx_error(&console);
            } else {
                serial_console_feed(&console, &light, byte, board_millis());
            }
        }

        board_led_write(light.lamp_on);
        serial_console_observe(&console, &light);
        if (serial_console_tx_peek(&console, &byte) && uart_try_write(byte)) {
            /* Do not consume queued data until the UART has accepted it. */
            serial_console_tx_pop(&console);
        }
    }
}
