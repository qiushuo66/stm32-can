#ifndef CAN_BUS_H
#define CAN_BUS_H

#include <stdbool.h>
#include <stdint.h>

#define CAN_BUS_BITRATE UINT32_C(125000)

typedef struct {
    uint16_t id;
    uint8_t dlc;
    uint8_t data[8];
} can_bus_frame_t;

typedef enum {
    CAN_BUS_OFF = 0,
    CAN_BUS_STARTING,
    CAN_BUS_READY,
    CAN_BUS_INIT_TIMEOUT,
    CAN_BUS_START_TIMEOUT
} can_bus_status_t;

typedef enum {
    CAN_BUS_TX_NONE = 0,
    CAN_BUS_TX_OK,
    CAN_BUS_TX_ERROR,
    CAN_BUS_TX_TIMEOUT
} can_bus_tx_result_t;

/* One main-loop owner. Owns CAN1/filter banks and PA11 RX / PA12 TX.
 * Requires a verified external 8 MHz source, with APB1 = core clock.
 * Normal mode, 125 kbit/s, 87.5% sample point, SJW 1 TQ.
 * Standard DATA frames only, DLC 0..8. FIFO0 accepts all standard DATA IDs.
 * Single TX mailbox, one-shot transmission, automatic bus-off recovery.
 * Poll never waits; initialization/start/TX each time out after 100 ms.
 * Consume the previous TX result before trying another frame.
 * Cannot run concurrently with internal loopback or native USB.
 */
void can_bus_start(uint32_t now_ms);
can_bus_status_t can_bus_poll(uint32_t now_ms);
bool can_bus_try_send(const can_bus_frame_t *frame, uint32_t now_ms);
can_bus_tx_result_t can_bus_take_tx_result(void);
bool can_bus_try_receive(can_bus_frame_t *frame);
bool can_bus_take_overrun(void);
uint32_t can_bus_error_status(void);

#endif
