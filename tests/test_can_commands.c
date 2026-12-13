#include "can_commands.h"
#include "serial_console.h"

#include <stddef.h>
#include <stdio.h>

static unsigned int tests, checks, failures;
static can_commands_t commands;
static door_light_t light;
static serial_console_t console;

static void check(bool ok, const char *expression, int line)
{
    ++checks;
    if (!ok) {
        ++failures;
        printf("line %d: %s\n", line, expression);
    }
}
#define CHECK(x) check((x), #x, __LINE__)

static void setup(void)
{
    can_commands_init(&commands);
    door_light_init(&light);
}

static const can_bus_frame_t *command(uint8_t code, uint32_t now_ms)
{
    can_bus_frame_t request = {CAN_COMMAND_REQUEST_ID, 1U, {0U}};
    request.data[0] = code;
    /* Emulate the transport having accepted the previous queued reply. */
    can_commands_reply_consume(&commands);
    CHECK(can_commands_receive(&commands, &light, &request, now_ms) ==
          CAN_COMMANDS_QUEUED);
    return can_commands_reply_peek(&commands);
}

static void expect_reply(const can_bus_frame_t *reply, uint8_t code,
                         uint8_t result, uint8_t mode, uint8_t door,
                         uint8_t lamp, uint8_t timer)
{
    const uint8_t expected[8] = {code, result, mode, door, lamp, timer, 0U, 0U};
    unsigned int i;
    CHECK(reply != NULL);
    if (reply == NULL) return;
    CHECK(reply->id == UINT16_C(0x201));
    CHECK(reply->dlc == 8U);
    for (i = 0U; i < 8U; ++i) CHECK(reply->data[i] == expected[i]);
}

static void expect_same_light(const door_light_t *saved)
{
    CHECK(light.mode == saved->mode);
    CHECK(light.door_open == saved->door_open);
    CHECK(light.lamp_on == saved->lamp_on);
    CHECK(light.delay_active == saved->delay_active);
    CHECK(light.closed_at_ms == saved->closed_at_ms);
    CHECK(light.last_pressed == saved->last_pressed);
    CHECK(light.last_mode_pressed == saved->last_mode_pressed);
}

static void initial_queue_is_empty(void)
{
    setup();
    CHECK(can_commands_reply_peek(&commands) == NULL);
    can_commands_reply_consume(&commands);
    CHECK(can_commands_reply_peek(&commands) == NULL);
}

static void status_reports_initial_state(void)
{
    setup();
    expect_reply(command(0U, 10U), 0U, 0U, 0U, 0U, 0U, 0U);
}

static void open_applies_state_before_reply(void)
{
    setup();
    expect_reply(command(1U, 10U), 1U, 0U, 0U, 1U, 1U, 0U);
    CHECK(light.door_open && light.lamp_on && !light.delay_active);
}

static void close_arms_five_second_delay(void)
{
    setup();
    (void)command(1U, 10U);
    expect_reply(command(2U, 20U), 2U, 0U, 0U, 0U, 1U, 1U);
    CHECK(light.closed_at_ms == 20U);
}

static void status_services_exact_timer_boundary(void)
{
    setup();
    (void)command(1U, 10U);
    (void)command(2U, 20U);
    expect_reply(command(0U, 5019U), 0U, 0U, 0U, 0U, 1U, 1U);
    expect_reply(command(0U, 5020U), 0U, 0U, 0U, 0U, 0U, 0U);
}

static void reopen_cancels_delay(void)
{
    setup();
    (void)command(1U, 10U);
    (void)command(2U, 20U);
    expect_reply(command(1U, 4000U), 1U, 0U, 0U, 1U, 1U, 0U);
    expect_reply(command(0U, 7000U), 0U, 0U, 0U, 1U, 1U, 0U);
}

static void repeated_close_does_not_extend_timer(void)
{
    setup();
    (void)command(1U, 10U);
    (void)command(2U, 20U);
    (void)command(2U, 1000U);
    CHECK(light.closed_at_ms == 20U);
    expect_reply(command(0U, 5020U), 0U, 0U, 0U, 0U, 0U, 0U);
}

static void force_on_remembers_door_without_timing(void)
{
    setup();
    expect_reply(command(4U, 10U), 4U, 0U, 1U, 0U, 1U, 0U);
    (void)command(1U, 20U);
    expect_reply(command(2U, 30U), 2U, 0U, 1U, 0U, 1U, 0U);
    expect_reply(command(0U, 10000U), 0U, 0U, 1U, 0U, 1U, 0U);
}

static void force_off_remembers_open_door(void)
{
    setup();
    expect_reply(command(5U, 10U), 5U, 0U, 2U, 0U, 0U, 0U);
    expect_reply(command(1U, 20U), 1U, 0U, 2U, 1U, 0U, 0U);
}

static void auto_with_open_door_lights_immediately(void)
{
    setup();
    (void)command(5U, 10U);
    (void)command(1U, 20U);
    expect_reply(command(3U, 30U), 3U, 0U, 0U, 1U, 1U, 0U);
}

static void auto_with_closed_door_does_not_invent_timer(void)
{
    setup();
    (void)command(4U, 10U);
    expect_reply(command(3U, 20U), 3U, 0U, 0U, 0U, 0U, 0U);
}

static void repeated_auto_preserves_closing_timer(void)
{
    setup();
    (void)command(1U, 10U);
    (void)command(2U, 20U);
    expect_reply(command(3U, 2000U), 3U, 0U, 0U, 0U, 1U, 1U);
    CHECK(light.closed_at_ms == 20U);
    expect_reply(command(0U, 5020U), 0U, 0U, 0U, 0U, 0U, 0U);
}

static void unknown_codes_are_rejected_without_changing_state(void)
{
    unsigned int code;
    door_light_t saved;
    setup();
    (void)command(1U, 10U);
    (void)command(2U, 20U);
    saved = light;
    for (code = 6U; code <= 255U; ++code) {
        expect_reply(command((uint8_t)code, 7000U),
                     (uint8_t)code, 2U, 0U, 0U, 1U, 1U);
        expect_same_light(&saved);
    }
}

static void bad_lengths_do_not_execute_first_byte(void)
{
    unsigned int length;
    can_bus_frame_t request = {CAN_COMMAND_REQUEST_ID, 0U, {1U}};
    door_light_t saved;
    setup();
    saved = light;
    for (length = 0U; length <= 9U; ++length) {
        if (length == 1U) continue;
        request.dlc = (uint8_t)length;
        can_commands_reply_consume(&commands);
        CHECK(can_commands_receive(&commands, &light, &request, 10U) ==
              CAN_COMMANDS_QUEUED);
        expect_reply(can_commands_reply_peek(&commands),
                     length == 0U ? UINT8_C(0xFF) : 1U,
                     1U, 0U, 0U, 0U, 0U);
        expect_same_light(&saved);
    }
    request.dlc = 2U;
    request.data[0] = UINT8_C(0xFF);
    can_commands_reply_consume(&commands);
    CHECK(can_commands_receive(&commands, &light, &request, 10U) ==
          CAN_COMMANDS_QUEUED);
    expect_reply(can_commands_reply_peek(&commands), 0xFFU, 1U, 0U, 0U, 0U, 0U);
}

static void unrelated_ids_leave_state_and_queue_unchanged(void)
{
    const uint16_t ids[] = {0U, 0x123U, 0x201U, 0x322U, 0x7FFU};
    can_bus_frame_t request = {0U, 1U, {1U}};
    door_light_t saved;
    unsigned int i;
    setup();
    saved = light;
    for (i = 0U; i < sizeof(ids) / sizeof(ids[0]); ++i) {
        request.id = ids[i];
        CHECK(can_commands_receive(&commands, &light, &request, 10U) ==
              CAN_COMMANDS_IGNORED);
        CHECK(can_commands_reply_peek(&commands) == NULL);
        expect_same_light(&saved);
    }
    (void)command(0U, 20U);
    request.id = UINT16_C(0x123);
    CHECK(can_commands_receive(&commands, &light, &request, 30U) ==
          CAN_COMMANDS_IGNORED);
    expect_reply(can_commands_reply_peek(&commands), 0U, 0U, 0U, 0U, 0U, 0U);
}

static void echo_retains_payloads_and_does_not_change_light(void)
{
    can_bus_frame_t request = {0x321U, 0U, {0U}};
    const can_bus_frame_t *reply;
    door_light_t saved;
    unsigned int length, i;
    setup();
    saved = light;
    for (i = 0U; i < 8U; ++i) request.data[i] = (uint8_t)(0x10U + i);
    for (length = 0U; length <= 8U; ++length) {
        request.dlc = (uint8_t)length;
        can_commands_reply_consume(&commands);
        CHECK(can_commands_receive(&commands, &light, &request, 10U) ==
              CAN_COMMANDS_QUEUED);
        reply = can_commands_reply_peek(&commands);
        CHECK(reply != NULL);
        if (reply == NULL) continue;
        CHECK(reply->id == UINT16_C(0x322));
        CHECK(reply->dlc == length);
        for (i = 0U; i < length; ++i) CHECK(reply->data[i] == request.data[i]);
        expect_same_light(&saved);
    }
    can_commands_reply_consume(&commands);
    request.dlc = 9U;
    CHECK(can_commands_receive(&commands, &light, &request, 10U) ==
          CAN_COMMANDS_IGNORED);
    CHECK(can_commands_reply_peek(&commands) == NULL);
}

static void busy_request_cannot_execute_or_overwrite_reply(void)
{
    can_bus_frame_t request = {CAN_COMMAND_REQUEST_ID, 1U, {1U}};
    door_light_t saved;
    setup();
    (void)command(0U, 10U);
    saved = light;
    CHECK(can_commands_receive(&commands, &light, &request, 20U) ==
          CAN_COMMANDS_BUSY);
    expect_same_light(&saved);
    expect_reply(can_commands_reply_peek(&commands), 0U, 0U, 0U, 0U, 0U, 0U);
    can_commands_reply_consume(&commands);
    CHECK(can_commands_receive(&commands, &light, &request, 20U) ==
          CAN_COMMANDS_QUEUED);
    expect_reply(can_commands_reply_peek(&commands), 1U, 0U, 0U, 1U, 1U, 0U);
}

static void echo_and_command_share_one_reply_slot(void)
{
    can_bus_frame_t echo = {0x321U, 2U, {0xAAU, 0x55U}};
    can_bus_frame_t request = {CAN_COMMAND_REQUEST_ID, 1U, {1U}};
    const can_bus_frame_t *reply;
    setup();
    CHECK(can_commands_receive(&commands, &light, &echo, 10U) ==
          CAN_COMMANDS_QUEUED);
    CHECK(can_commands_receive(&commands, &light, &request, 20U) ==
          CAN_COMMANDS_BUSY);
    CHECK(!light.door_open);
    reply = can_commands_reply_peek(&commands);
    CHECK(reply != NULL);
    if (reply != NULL) {
        CHECK(reply->id == 0x322U && reply->dlc == 2U);
        CHECK(reply->data[0] == 0xAAU && reply->data[1] == 0x55U);
    }
    (void)command(1U, 30U);
    CHECK(can_commands_receive(&commands, &light, &echo, 40U) ==
          CAN_COMMANDS_BUSY);
    expect_reply(can_commands_reply_peek(&commands), 1U, 0U, 0U, 1U, 1U, 0U);
}

static void peek_retains_snapshot_until_transport_accepts(void)
{
    const can_bus_frame_t *reply;
    setup();
    reply = command(1U, 10U);
    CHECK(can_commands_reply_peek(&commands) == reply);
    /* Later inputs may change the light; they must not rewrite this reply. */
    door_light_set_mode(&light, DOOR_LIGHT_MODE_FORCE_OFF, 20U);
    expect_reply(can_commands_reply_peek(&commands), 1U, 0U, 0U, 1U, 1U, 0U);
    can_commands_reply_consume(&commands);
    CHECK(can_commands_reply_peek(&commands) == NULL);
}

static void timer_survives_millisecond_rollover(void)
{
    const uint32_t closed_at = UINT32_C(0xFFFFFFF0);
    setup();
    (void)command(1U, closed_at - 1U);
    (void)command(2U, closed_at);
    expect_reply(command(0U, closed_at + UINT32_C(4999)),
                 0U, 0U, 0U, 0U, 1U, 1U);
    expect_reply(command(0U, closed_at + UINT32_C(5000)),
                 0U, 0U, 0U, 0U, 0U, 0U);
}

static void uart_and_buttons_share_the_same_state_machine(void)
{
    const char *text;
    setup();
    serial_console_init(&console, &light);
    door_light_update(&light, true, false, 1U);
    expect_reply(command(5U, 2U), 5U, 0U, 2U, 1U, 0U, 0U);
    CHECK(light.last_pressed && !light.last_mode_pressed);
    door_light_update(&light, true, true, 3U);
    CHECK(light.mode == DOOR_LIGHT_MODE_AUTO);
    CHECK(light.door_open && light.lamp_on);
    for (text = "MODE ON\r\n"; *text != '\0'; ++text)
        serial_console_feed(&console, &light, (uint8_t)*text, 4U);
    expect_reply(command(2U, 5U), 2U, 0U, 1U, 0U, 1U, 0U);
    for (text = "MODE AUTO\r\n"; *text != '\0'; ++text)
        serial_console_feed(&console, &light, (uint8_t)*text, 6U);
    expect_reply(command(0U, 7U), 0U, 0U, 0U, 0U, 0U, 0U);
    CHECK(light.last_pressed && light.last_mode_pressed);
}

static void reinitialize_discards_old_reply(void)
{
    setup();
    (void)command(1U, 10U);
    can_commands_init(&commands);
    CHECK(can_commands_reply_peek(&commands) == NULL);
    CHECK(light.door_open && light.lamp_on);
    expect_reply(command(0U, 20U), 0U, 0U, 0U, 1U, 1U, 0U);
}

#define RUN(name) do { \
    unsigned int before = failures; \
    ++tests; name(); \
    printf("[%s] %s\n", failures == before ? "PASS" : "FAIL", #name); \
} while (0)

int main(void)
{
    RUN(initial_queue_is_empty);
    RUN(status_reports_initial_state);
    RUN(open_applies_state_before_reply);
    RUN(close_arms_five_second_delay);
    RUN(status_services_exact_timer_boundary);
    RUN(reopen_cancels_delay);
    RUN(repeated_close_does_not_extend_timer);
    RUN(force_on_remembers_door_without_timing);
    RUN(force_off_remembers_open_door);
    RUN(auto_with_open_door_lights_immediately);
    RUN(auto_with_closed_door_does_not_invent_timer);
    RUN(repeated_auto_preserves_closing_timer);
    RUN(unknown_codes_are_rejected_without_changing_state);
    RUN(bad_lengths_do_not_execute_first_byte);
    RUN(unrelated_ids_leave_state_and_queue_unchanged);
    RUN(echo_retains_payloads_and_does_not_change_light);
    RUN(busy_request_cannot_execute_or_overwrite_reply);
    RUN(echo_and_command_share_one_reply_slot);
    RUN(peek_retains_snapshot_until_transport_accepts);
    RUN(timer_survives_millisecond_rollover);
    RUN(uart_and_buttons_share_the_same_state_machine);
    RUN(reinitialize_discards_old_reply);
    printf("CAN commands: %u tests, %u checks, %u failures\n", tests, checks, failures);
    return failures == 0U ? 0 : 1;
}
