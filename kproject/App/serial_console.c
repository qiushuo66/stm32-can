#include "serial_console.h"

#include <stddef.h>
#include <stdio.h>
#include <string.h>

typedef enum {
    COMMAND_UNKNOWN = 0,
    COMMAND_STATUS,
    COMMAND_DOOR_OPEN,
    COMMAND_DOOR_CLOSE,
    COMMAND_MODE_AUTO,
    COMMAND_MODE_ON,
    COMMAND_MODE_OFF
} command_t;

static const char tx_full_notice[] = "ERR TX_FULL\r\n";

static uint16_t next_tx_index(uint16_t index)
{
    ++index;
    return index == SERIAL_CONSOLE_TX_CAPACITY ? 0U : index;
}

static size_t tx_free(const serial_console_t *console)
{
    size_t used;

    if (console->tx_head >= console->tx_tail) {
        used = (size_t)(console->tx_head - console->tx_tail);
    } else {
        used = SERIAL_CONSOLE_TX_CAPACITY - console->tx_tail + console->tx_head;
    }
    return SERIAL_CONSOLE_TX_CAPACITY - 1U - used;
}

/* Publish the new head only after all bytes fit and have been copied. */
static bool try_queue_line(serial_console_t *console, const char *line,
                            size_t length)
{
    uint16_t head = console->tx_head;
    size_t index;

    if (length > tx_free(console)) {
        return false;
    }
    for (index = 0U; index < length; ++index) {
        console->tx[head] = (uint8_t)line[index];
        head = next_tx_index(head);
    }
    console->tx_head = head;
    return true;
}

static void record_dropped_line(serial_console_t *console)
{
    ++console->dropped_responses;
    console->overflow_pending = true;
}

static void queue_text(serial_console_t *console, const char *text)
{
    if (!try_queue_line(console, text, strlen(text))) {
        record_dropped_line(console);
    }
}

static const char *mode_name(door_light_mode_t mode)
{
    switch (mode) {
    case DOOR_LIGHT_MODE_FORCE_ON:
        return "FORCE_ON";
    case DOOR_LIGHT_MODE_FORCE_OFF:
        return "FORCE_OFF";
    case DOOR_LIGHT_MODE_AUTO:
    default:
        return "AUTO";
    }
}

static void queue_state(serial_console_t *console, const char *prefix,
                         const door_light_t *light)
{
    char line[128];
    int length = snprintf(line, sizeof(line),
                          "%s MODE=%s DOOR=%s LAMP=%s TIMER=%s\r\n",
                          prefix, mode_name(light->mode),
                          light->door_open ? "OPEN" : "CLOSED",
                          light->lamp_on ? "ON" : "OFF",
                          light->delay_active ? "WAIT" : "IDLE");

    if (length < 0 || (size_t)length >= sizeof(line)) {
        record_dropped_line(console);
        return;
    }
    if (!try_queue_line(console, line, (size_t)length)) {
        record_dropped_line(console);
    }
}

static void save_snapshot(serial_console_t *console, const door_light_t *light)
{
    console->last_mode = light->mode;
    console->last_door_open = light->door_open;
    console->last_lamp_on = light->lamp_on;
    console->last_delay_active = light->delay_active;
}

static command_t parse_command(const char *line)
{
    if (strcmp(line, "STATUS") == 0) {
        return COMMAND_STATUS;
    }
    if (strcmp(line, "DOOR OPEN") == 0) {
        return COMMAND_DOOR_OPEN;
    }
    if (strcmp(line, "DOOR CLOSE") == 0) {
        return COMMAND_DOOR_CLOSE;
    }
    if (strcmp(line, "MODE AUTO") == 0) {
        return COMMAND_MODE_AUTO;
    }
    if (strcmp(line, "MODE ON") == 0) {
        return COMMAND_MODE_ON;
    }
    if (strcmp(line, "MODE OFF") == 0) {
        return COMMAND_MODE_OFF;
    }
    return COMMAND_UNKNOWN;
}

static void execute_command(serial_console_t *console, door_light_t *light,
                             command_t command, uint32_t now_ms)
{
    door_light_tick(light, now_ms);
    switch (command) {
    case COMMAND_DOOR_OPEN:
        door_light_set_door(light, true, now_ms);
        break;
    case COMMAND_DOOR_CLOSE:
        door_light_set_door(light, false, now_ms);
        break;
    case COMMAND_MODE_AUTO:
        door_light_set_mode(light, DOOR_LIGHT_MODE_AUTO, now_ms);
        break;
    case COMMAND_MODE_ON:
        door_light_set_mode(light, DOOR_LIGHT_MODE_FORCE_ON, now_ms);
        break;
    case COMMAND_MODE_OFF:
        door_light_set_mode(light, DOOR_LIGHT_MODE_FORCE_OFF, now_ms);
        break;
    case COMMAND_STATUS:
    default:
        break;
    }
    queue_state(console, "OK", light);
    save_snapshot(console, light);
}

static void finish_line(serial_console_t *console, door_light_t *light,
                         uint32_t now_ms)
{
    size_t first = 0U;
    size_t end = console->line_length;
    command_t command;

    switch (console->discard_reason) {
    case SERIAL_CONSOLE_DISCARD_LINE_TOO_LONG:
        queue_text(console, "ERR LINE_TOO_LONG\r\n");
        return;
    case SERIAL_CONSOLE_DISCARD_BAD_INPUT:
        queue_text(console, "ERR BAD_INPUT\r\n");
        return;
    case SERIAL_CONSOLE_DISCARD_UART_RX:
        queue_text(console, "ERR UART_RX\r\n");
        return;
    case SERIAL_CONSOLE_DISCARD_NONE:
    default:
        break;
    }

    while (first < end && console->line[first] == ' ') {
        ++first;
    }
    while (end > first && console->line[end - 1U] == ' ') {
        --end;
    }
    if (first == end) {
        return;
    }
    console->line[end] = '\0';
    command = parse_command(console->line + first);
    if (command == COMMAND_UNKNOWN) {
        queue_text(console, "ERR UNKNOWN_COMMAND\r\n");
        return;
    }
    execute_command(console, light, command, now_ms);
}

void serial_console_init(serial_console_t *console, const door_light_t *light)
{
    memset(console, 0, sizeof(*console));
    queue_text(console, "READY\r\n");
    queue_state(console, "STATE", light);
    save_snapshot(console, light);
}

void serial_console_feed(serial_console_t *console, door_light_t *light,
                         uint8_t byte, uint32_t now_ms)
{
    if (byte == (uint8_t)'\n' && console->after_cr) {
        console->after_cr = false;
        return;
    }
    if (byte == (uint8_t)'\r' || byte == (uint8_t)'\n') {
        console->after_cr = byte == (uint8_t)'\r';
        finish_line(console, light, now_ms);
        console->line_length = 0U;
        console->discard_reason = SERIAL_CONSOLE_DISCARD_NONE;
        return;
    }
    console->after_cr = false;
    if (console->discard_reason != SERIAL_CONSOLE_DISCARD_NONE) {
        return;
    }
    if (byte < UINT8_C(0x20) || byte > UINT8_C(0x7E)) {
        console->discard_reason = SERIAL_CONSOLE_DISCARD_BAD_INPUT;
        console->line_length = 0U;
        return;
    }
    if (console->line_length >= SERIAL_CONSOLE_LINE_CAPACITY - 1U) {
        console->discard_reason = SERIAL_CONSOLE_DISCARD_LINE_TOO_LONG;
        console->line_length = 0U;
        return;
    }
    console->line[console->line_length] = (char)byte;
    ++console->line_length;
}

void serial_console_rx_error(serial_console_t *console)
{
    console->discard_reason = SERIAL_CONSOLE_DISCARD_UART_RX;
    console->line_length = 0U;
    console->after_cr = false;
}

void serial_console_log_line(serial_console_t *console, const char *line)
{
    queue_text(console, line);
}

void serial_console_observe(serial_console_t *console,
                            const door_light_t *light)
{
    if (console->last_mode != light->mode ||
        console->last_door_open != light->door_open ||
        console->last_lamp_on != light->lamp_on ||
        console->last_delay_active != light->delay_active) {
        queue_state(console, "EVT", light);
        save_snapshot(console, light);
    }
}

bool serial_console_tx_peek(serial_console_t *console, uint8_t *byte)
{
    if (console->overflow_pending &&
        try_queue_line(console, tx_full_notice, sizeof(tx_full_notice) - 1U)) {
        console->overflow_pending = false;
    }
    if (console->tx_tail == console->tx_head) {
        return false;
    }
    *byte = console->tx[console->tx_tail];
    return true;
}

void serial_console_tx_pop(serial_console_t *console)
{
    if (console->tx_tail != console->tx_head) {
        console->tx_tail = next_tx_index(console->tx_tail);
    }
}
