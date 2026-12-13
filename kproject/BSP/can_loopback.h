#ifndef CAN_LOOPBACK_H
#define CAN_LOOPBACK_H

#include <stdint.h>

typedef enum {
    CAN_LOOPBACK_IDLE = 0,
    CAN_LOOPBACK_BUSY,
    CAN_LOOPBACK_PASS,
    CAN_LOOPBACK_INIT_TIMEOUT,
    CAN_LOOPBACK_START_TIMEOUT,
    CAN_LOOPBACK_TX_TIMEOUT,
    CAN_LOOPBACK_TX_ERROR,
    CAN_LOOPBACK_RX_TIMEOUT,
    CAN_LOOPBACK_MISMATCH
} can_loopback_result_t;

/* One owner in main, using board_millis(). Start once after board_init().
 * Owns/resets CAN1 and its filters; requires APB1 = BOARD_CORE_CLOCK_HZ.
 * Silent loopback, nominal 125 kbit/s, no GPIO remap/pin configuration.
 * Sends one standard DATA frame: ID 0x123, DLC 8, 11 22 33 44 55 66 77 88.
 * poll never waits: each phase has a 100 ms unsigned-time timeout.
 * PASS requires TXOK plus a matching frame read from hardware FIFO0.
 * Result remains latched until start; finish requests initialization mode.
 * This self-test cannot be used concurrently with native USB or other CAN use.
 */
void can_loopback_start(uint32_t now_ms);
can_loopback_result_t can_loopback_poll(uint32_t now_ms);

#endif
