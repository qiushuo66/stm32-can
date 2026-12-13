#include "can_commands.h"

#include <stddef.h>

static void make_status_reply(can_bus_frame_t *reply, uint8_t command,
                              can_command_result_t result,
                              const door_light_t *light)
{
    uint8_t mode;

    switch (light->mode) {
    case DOOR_LIGHT_MODE_AUTO: mode = 0U; break;
    case DOOR_LIGHT_MODE_FORCE_ON: mode = 1U; break;
    case DOOR_LIGHT_MODE_FORCE_OFF: mode = 2U; break;
    default: mode = UINT8_C(0xFF); break;
    }
    reply->id = CAN_COMMAND_REPLY_ID;
    reply->dlc = 8U;
    reply->data[0] = command;
    reply->data[1] = (uint8_t)result;
    reply->data[2] = mode;
    reply->data[3] = light->door_open ? 1U : 0U;
    reply->data[4] = light->lamp_on ? 1U : 0U;
    reply->data[5] = light->delay_active ? 1U : 0U;
    reply->data[6] = 0U;
    reply->data[7] = 0U;
}

void can_commands_init(can_commands_t *commands)
{
    commands->reply_pending = false;
}

can_commands_receive_result_t can_commands_receive(
    can_commands_t *commands, door_light_t *light,
    const can_bus_frame_t *request, uint32_t now_ms)
{
    can_command_result_t result = CAN_COMMAND_OK;
    uint8_t command;

    if (request->id != CAN_COMMAND_REQUEST_ID &&
        request->id != UINT16_C(0x321)) {
        return CAN_COMMANDS_IGNORED;
    }
    if (commands->reply_pending) {
        return CAN_COMMANDS_BUSY;
    }

    if (request->id == UINT16_C(0x321)) {
        if (request->dlc > 8U) {
            return CAN_COMMANDS_IGNORED;
        }
        commands->reply = *request;
        commands->reply.id = UINT16_C(0x322);
    } else {
        command = request->dlc != 0U ? request->data[0] : UINT8_C(0xFF);
        if (request->dlc != 1U) {
            result = CAN_COMMAND_BAD_LENGTH;
        } else {
            switch (command) {
            case CAN_COMMAND_STATUS:
                door_light_tick(light, now_ms);
                break;
            case CAN_COMMAND_DOOR_OPEN:
                door_light_set_door(light, true, now_ms);
                break;
            case CAN_COMMAND_DOOR_CLOSE:
                door_light_set_door(light, false, now_ms);
                break;
            case CAN_COMMAND_MODE_AUTO:
                door_light_set_mode(light, DOOR_LIGHT_MODE_AUTO, now_ms);
                break;
            case CAN_COMMAND_MODE_ON:
                door_light_set_mode(light, DOOR_LIGHT_MODE_FORCE_ON, now_ms);
                break;
            case CAN_COMMAND_MODE_OFF:
                door_light_set_mode(light, DOOR_LIGHT_MODE_FORCE_OFF, now_ms);
                break;
            default:
                result = CAN_COMMAND_UNKNOWN;
                break;
            }
        }
        make_status_reply(&commands->reply, command, result, light);
    }
    commands->reply_pending = true;
    return CAN_COMMANDS_QUEUED;
}

const can_bus_frame_t *can_commands_reply_peek(const can_commands_t *commands)
{
    return commands->reply_pending ? &commands->reply : NULL;
}

void can_commands_reply_consume(can_commands_t *commands)
{
    commands->reply_pending = false;
}
