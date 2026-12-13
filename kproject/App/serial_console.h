#ifndef SERIAL_CONSOLE_H
#define SERIAL_CONSOLE_H

#include "door_light.h"

#include <stdbool.h>
#include <stdint.h>

#define SERIAL_CONSOLE_LINE_CAPACITY 64U
#define SERIAL_CONSOLE_TX_CAPACITY 512U

typedef enum {
    SERIAL_CONSOLE_DISCARD_NONE = 0,
    SERIAL_CONSOLE_DISCARD_LINE_TOO_LONG,
    SERIAL_CONSOLE_DISCARD_BAD_INPUT,
    SERIAL_CONSOLE_DISCARD_UART_RX
} serial_console_discard_t;

typedef struct {
    char line[SERIAL_CONSOLE_LINE_CAPACITY];
    uint8_t line_length;
    serial_console_discard_t discard_reason;
    bool after_cr;

    uint8_t tx[SERIAL_CONSOLE_TX_CAPACITY];
    uint16_t tx_head;
    uint16_t tx_tail;
    uint32_t dropped_responses;
    bool overflow_pending;

    door_light_mode_t last_mode;
    bool last_door_open;
    bool last_lamp_on;
    bool last_delay_active;
} serial_console_t;

/*
 * One main-loop owner calls every function below; these functions are not ISR
 * safe and must not run concurrently. Pass valid pointers and an initialized
 * door_light_t. There is no allocation, UART access, waiting, or clock source.
 * now_ms uses the same monotonic uint32_t clock as door_light, with rollover.
 *
 * Input is printable ASCII only, at most 63 bytes before CR or LF. CRLF ends
 * one line. Empty lines, including lines containing only spaces, are ignored.
 * Leading/trailing ASCII spaces are trimmed; internal spaces and uppercase
 * spelling must match one of these complete commands exactly:
 *   STATUS
 *   DOOR OPEN
 *   DOOR CLOSE
 *   MODE AUTO
 *   MODE ON
 *   MODE OFF
 *
 * A valid command services the light timer first, then applies its setter.
 * Repeating a door/mode request preserves the setters' no-op semantics.
 * Every valid command produces one status line, including no-op commands:
 *   OK MODE=<mode> DOOR=<door> LAMP=<lamp> TIMER=<timer>\r\n
 * <mode> is AUTO, FORCE_ON, or FORCE_OFF; <door> is OPEN or CLOSED;
 * <lamp> is ON or OFF; <timer> is WAIT or IDLE.
 *
 * init queues READY\r\n followed by the same status format prefixed STATE
 * instead of OK, and saves its snapshot. observe queues the format prefixed
 * EVT only when mode, door, lamp, or timer changed. Valid commands update that
 * snapshot too, avoiding a duplicate EVT for their resulting state. A snapshot
 * advances even if TX cannot accept the associated line.
 *
 * Errors are complete CRLF-terminated lines:
 *   ERR UNKNOWN_COMMAND\r\n
 *   ERR LINE_TOO_LONG\r\n
 *   ERR BAD_INPUT\r\n
 *   ERR UART_RX\r\n
 * A nonprintable byte (including NUL, tab, backspace, DEL, or non-ASCII) or an
 * oversized line discards the entire line until its next CR/LF. The first line
 * error wins; rx_error explicitly replaces it with UART_RX and likewise waits
 * for CR/LF. rx_error must be delivered before later received bytes.
 *
 * TX is a 512-byte ring with one slot empty (511 usable). Complete output lines
 * are queued atomically. A line that cannot fit is dropped in full, increments
 * dropped_responses, and sets overflow_pending. tx_peek appends one deferred
 * ERR TX_FULL\r\n behind queued bytes as soon as it fits, then clears pending;
 * this notice itself never increments the dropped count. Multiple drops may
 * share one notice. tx_peek does not consume a byte: call tx_pop once only after
 * the UART accepted that byte. tx_pop on an empty ring is harmless.
 */
void serial_console_init(serial_console_t *console, const door_light_t *light);
void serial_console_feed(serial_console_t *console, door_light_t *light,
                         uint8_t byte, uint32_t now_ms);
void serial_console_rx_error(serial_console_t *console);
/* Queue a caller-supplied, complete ASCII CRLF line using the same TX queue.
 * Copy completes during this call. A full queue drops the whole line and
 * records overflow exactly like a command response. One main-loop owner only.
 */
void serial_console_log_line(serial_console_t *console, const char *line);
void serial_console_observe(serial_console_t *console,
                            const door_light_t *light);
bool serial_console_tx_peek(serial_console_t *console, uint8_t *byte);
void serial_console_tx_pop(serial_console_t *console);

#endif
