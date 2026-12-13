#ifndef CAN_COMMANDS_H
#define CAN_COMMANDS_H

#include "can_bus.h"
#include "door_light.h"

#define CAN_COMMAND_REQUEST_ID UINT16_C(0x200)
#define CAN_COMMAND_REPLY_ID UINT16_C(0x201)

typedef enum {
    CAN_COMMAND_STATUS = 0,
    CAN_COMMAND_DOOR_OPEN = 1,
    CAN_COMMAND_DOOR_CLOSE = 2,
    CAN_COMMAND_MODE_AUTO = 3,
    CAN_COMMAND_MODE_ON = 4,
    CAN_COMMAND_MODE_OFF = 5
} can_command_t;

typedef enum {
    CAN_COMMAND_OK = 0,
    CAN_COMMAND_BAD_LENGTH = 1,
    CAN_COMMAND_UNKNOWN = 2
} can_command_result_t;

typedef enum {
    CAN_COMMANDS_IGNORED = 0,
    CAN_COMMANDS_QUEUED,
    CAN_COMMANDS_BUSY
} can_commands_receive_result_t;

typedef struct {
    can_bus_frame_t reply;
    bool reply_pending;
} can_commands_t;

/* One main-loop owner; no hardware access, waiting, or allocation.
 * All pointers must be valid. RX must be a standard DATA frame from can_bus.
 * 0x200 accepts exactly one byte, one of the can_command_t wire codes above.
 * 0x201 replies with DLC=8:
 *   [command, result, mode, door_open, lamp_on, delay_active, 0, 0].
 * mode: 0=AUTO, 1=FORCE_ON, 2=FORCE_OFF. Boolean fields are 0/1.
 * Empty requests use command=0xFF in their BAD_LENGTH reply. Other malformed
 * lengths echo data[0]. BAD_LENGTH takes precedence over UNKNOWN.
 * Only valid commands service the timer and apply the existing light setters.
 * A reply is a state snapshot at handling time, not physical GPIO feedback.
 * 0x321 -> 0x322 echo remains supported, with DLC 0..8.
 *
 * One pending reply is shared by command responses and echoes. BUSY changes
 * neither the light nor the pending reply. Unrelated IDs are IGNORED.
 * Peek retains ownership: consume only after can_bus_try_send accepts it.
 * A later TX failure does not undo the command or automatically retry it.
 */
void can_commands_init(can_commands_t *commands);
can_commands_receive_result_t can_commands_receive(
    can_commands_t *commands, door_light_t *light,
    const can_bus_frame_t *request, uint32_t now_ms);
const can_bus_frame_t *can_commands_reply_peek(const can_commands_t *commands);
void can_commands_reply_consume(can_commands_t *commands);

#endif
