#include "serial_console.h"

#include <stddef.h>
#include <stdio.h>
#include <string.h>

#define AUTO_CLOSED_OFF "MODE=AUTO DOOR=CLOSED LAMP=OFF TIMER=IDLE\r\n"
#define AUTO_OPEN_ON "MODE=AUTO DOOR=OPEN LAMP=ON TIMER=IDLE\r\n"
#define AUTO_CLOSED_WAIT "MODE=AUTO DOOR=CLOSED LAMP=ON TIMER=WAIT\r\n"
#define FORCED_ON_CLOSED "MODE=FORCE_ON DOOR=CLOSED LAMP=ON TIMER=IDLE\r\n"
#define FORCED_OFF_CLOSED "MODE=FORCE_OFF DOOR=CLOSED LAMP=OFF TIMER=IDLE\r\n"
#define DEFAULT_OK "OK " AUTO_CLOSED_OFF
#define TX_FULL_NOTICE "ERR TX_FULL\r\n"

static unsigned int total_checks;
static unsigned int failed_checks;
static unsigned int total_tests;
static unsigned int passed_tests;

static void check(bool condition, const char *expression, int line)
{
    ++total_checks;
    if (!condition) {
        ++failed_checks;
        printf("  line %d: %s\n", line, expression);
    }
}

#define CHECK(expression) check((expression), #expression, __LINE__)

static void feed_text(serial_console_t *console, door_light_t *light,
                      const char *text, uint32_t now_ms)
{
    size_t index;

    for (index = 0U; text[index] != '\0'; ++index) {
        serial_console_feed(console, light, (uint8_t)text[index], now_ms);
    }
}

static size_t read_output(serial_console_t *console, char *output,
                          size_t capacity)
{
    size_t length = 0U;
    uint8_t byte;

    while (serial_console_tx_peek(console, &byte)) {
        if (length + 1U >= capacity) {
            CHECK(false);
            break;
        }
        output[length] = (char)byte;
        ++length;
        serial_console_tx_pop(console);
    }
    output[length] = '\0';
    return length;
}

static void expect_output(serial_console_t *console, const char *expected)
{
    char output[1024];

    (void)read_output(console, output, sizeof(output));
    if (strcmp(output, expected) != 0) {
        printf("  expected: [%s]\n  received: [%s]\n", expected, output);
    }
    CHECK(strcmp(output, expected) == 0);
}

static void expect_empty(serial_console_t *console)
{
    uint8_t byte;

    CHECK(!serial_console_tx_peek(console, &byte));
}

static void check_state(const door_light_t *light, door_light_mode_t mode,
                        bool door_open, bool lamp_on, bool delay_active)
{
    CHECK(light->mode == mode);
    CHECK(light->door_open == door_open);
    CHECK(light->lamp_on == lamp_on);
    CHECK(light->delay_active == delay_active);
}

static void fixture(serial_console_t *console, door_light_t *light)
{
    door_light_init(light);
    serial_console_init(console, light);
    expect_output(console, "READY\r\nSTATE " AUTO_CLOSED_OFF);
}

static void fill_default_queue(serial_console_t *console, door_light_t *light)
{
    unsigned int index;

    /* Eleven complete 46-byte replies use 506 of the 511 available bytes. */
    for (index = 0U; index < 11U; ++index) {
        feed_text(console, light, "STATUS\n", UINT32_C(0));
    }
}

static void repeated_default_output(char *output, unsigned int count,
                                    bool include_notice)
{
    unsigned int index;

    output[0] = '\0';
    for (index = 0U; index < count; ++index) {
        strcat(output, DEFAULT_OK);
    }
    if (include_notice) {
        strcat(output, TX_FULL_NOTICE);
    }
}

static void startup_queues_ready_then_default_state(void)
{
    door_light_t light;
    serial_console_t console;

    fixture(&console, &light);
    CHECK(console.dropped_responses == UINT32_C(0));
    CHECK(!console.overflow_pending);
    serial_console_observe(&console, &light);
    expect_empty(&console);
}

static void startup_captures_existing_waiting_state(void)
{
    door_light_t light;
    serial_console_t console;

    door_light_init(&light);
    door_light_set_door(&light, true, UINT32_C(1));
    door_light_set_door(&light, false, UINT32_C(2));
    serial_console_init(&console, &light);
    expect_output(&console, "READY\r\nSTATE " AUTO_CLOSED_WAIT);
    serial_console_observe(&console, &light);
    expect_empty(&console);
    check_state(&light, DOOR_LIGHT_MODE_AUTO, false, true, true);
}

static void status_services_timer_and_saves_snapshot(void)
{
    door_light_t light;
    serial_console_t console;

    fixture(&console, &light);
    feed_text(&console, &light, "DOOR OPEN\n", UINT32_C(1));
    expect_output(&console, "OK " AUTO_OPEN_ON);
    feed_text(&console, &light, "DOOR CLOSE\n", UINT32_C(10));
    expect_output(&console, "OK " AUTO_CLOSED_WAIT);
    feed_text(&console, &light, "STATUS\n", UINT32_C(5010));
    expect_output(&console, DEFAULT_OK);
    check_state(&light, DOOR_LIGHT_MODE_AUTO, false, false, false);
    serial_console_observe(&console, &light);
    expect_empty(&console);
}

static void all_six_commands_report_resulting_state(void)
{
    door_light_t light;
    serial_console_t console;

    fixture(&console, &light);
    feed_text(&console, &light, "STATUS\n", UINT32_C(0));
    expect_output(&console, DEFAULT_OK);
    feed_text(&console, &light, "DOOR OPEN\n", UINT32_C(1));
    expect_output(&console, "OK " AUTO_OPEN_ON);
    check_state(&light, DOOR_LIGHT_MODE_AUTO, true, true, false);
    feed_text(&console, &light, "DOOR CLOSE\n", UINT32_C(2));
    expect_output(&console, "OK " AUTO_CLOSED_WAIT);
    check_state(&light, DOOR_LIGHT_MODE_AUTO, false, true, true);
    feed_text(&console, &light, "MODE ON\n", UINT32_C(3));
    expect_output(&console, "OK " FORCED_ON_CLOSED);
    check_state(&light, DOOR_LIGHT_MODE_FORCE_ON, false, true, false);
    feed_text(&console, &light, "MODE OFF\n", UINT32_C(4));
    expect_output(&console, "OK " FORCED_OFF_CLOSED);
    check_state(&light, DOOR_LIGHT_MODE_FORCE_OFF, false, false, false);
    feed_text(&console, &light, "MODE AUTO\n", UINT32_C(5));
    expect_output(&console, DEFAULT_OK);
    check_state(&light, DOOR_LIGHT_MODE_AUTO, false, false, false);
}

static void cr_lf_crlf_and_fragmented_input_finish_one_line(void)
{
    door_light_t light;
    serial_console_t console;

    fixture(&console, &light);
    feed_text(&console, &light, "STA", UINT32_C(1));
    expect_empty(&console);
    feed_text(&console, &light, "TUS", UINT32_C(2));
    expect_empty(&console);
    serial_console_feed(&console, &light, (uint8_t)'\r', UINT32_C(3));
    expect_output(&console, DEFAULT_OK);
    serial_console_feed(&console, &light, (uint8_t)'\n', UINT32_C(4));
    expect_empty(&console);
    feed_text(&console, &light, "STATUS\nSTATUS\rSTATUS\r\n", UINT32_C(5));
    expect_output(&console, DEFAULT_OK DEFAULT_OK DEFAULT_OK);
}

static void empty_and_space_only_lines_are_ignored(void)
{
    door_light_t light;
    serial_console_t console;

    fixture(&console, &light);
    feed_text(&console, &light, "\n\r\r\n   \n  \r\n", UINT32_C(1));
    expect_empty(&console);
    check_state(&light, DOOR_LIGHT_MODE_AUTO, false, false, false);
}

static void leading_and_trailing_ascii_spaces_are_trimmed(void)
{
    door_light_t light;
    serial_console_t console;

    fixture(&console, &light);
    feed_text(&console, &light, "  DOOR OPEN   \n", UINT32_C(1));
    expect_output(&console, "OK " AUTO_OPEN_ON);
    feed_text(&console, &light, " MODE OFF \r\n", UINT32_C(2));
    expect_output(&console,
                  "OK MODE=FORCE_OFF DOOR=OPEN LAMP=OFF TIMER=IDLE\r\n");
    check_state(&light, DOOR_LIGHT_MODE_FORCE_OFF, true, false, false);
}

static void case_prefix_and_internal_space_errors_do_not_mutate(void)
{
    static const char *const invalid[] = {
        "status\n", "Status\n", "STATUS extra\n", "STATUSX\n",
        "DOOR OPEN extra\n", "DOOR  OPEN\n", "MODE\n", "MODE ONX\n",
        "DOOR\n", "XSTATUS\n"
    };
    door_light_t light;
    serial_console_t console;
    size_t index;

    door_light_init(&light);
    door_light_set_door(&light, true, UINT32_C(1));
    door_light_set_door(&light, false, UINT32_C(2));
    serial_console_init(&console, &light);
    expect_output(&console, "READY\r\nSTATE " AUTO_CLOSED_WAIT);
    for (index = 0U; index < sizeof(invalid) / sizeof(invalid[0]); ++index) {
        feed_text(&console, &light, invalid[index], UINT32_C(7000));
        expect_output(&console, "ERR UNKNOWN_COMMAND\r\n");
        check_state(&light, DOOR_LIGHT_MODE_AUTO, false, true, true);
        CHECK(light.closed_at_ms == UINT32_C(2));
    }
}

static void exactly_63_printable_bytes_are_accepted(void)
{
    door_light_t light;
    serial_console_t console;
    unsigned int index;

    fixture(&console, &light);
    for (index = 0U; index < 57U; ++index) {
        serial_console_feed(&console, &light, (uint8_t)' ', UINT32_C(1));
    }
    feed_text(&console, &light, "STATUS", UINT32_C(1));
    CHECK(console.line_length == 63U);
    expect_empty(&console);
    serial_console_feed(&console, &light, (uint8_t)'\n', UINT32_C(1));
    expect_output(&console, DEFAULT_OK);
}

static void byte_64_discards_entire_line_and_next_line_recovers(void)
{
    door_light_t light;
    serial_console_t console;
    unsigned int index;

    fixture(&console, &light);
    for (index = 0U; index < 58U; ++index) {
        serial_console_feed(&console, &light, (uint8_t)' ', UINT32_C(1));
    }
    feed_text(&console, &light, "STATUSDOOR OPEN", UINT32_C(1));
    expect_empty(&console);
    feed_text(&console, &light, "\r\n", UINT32_C(1));
    expect_output(&console, "ERR LINE_TOO_LONG\r\n");
    check_state(&light, DOOR_LIGHT_MODE_AUTO, false, false, false);
    feed_text(&console, &light, "DOOR OPEN\n", UINT32_C(2));
    expect_output(&console, "OK " AUTO_OPEN_ON);
}

static void line_too_long_remains_first_error_after_bad_byte(void)
{
    door_light_t light;
    serial_console_t console;
    unsigned int index;

    fixture(&console, &light);
    for (index = 0U; index < 64U; ++index) {
        serial_console_feed(&console, &light, (uint8_t)'A', UINT32_C(1));
    }
    serial_console_feed(&console, &light, UINT8_C(0), UINT32_C(1));
    feed_text(&console, &light, "MODE ON\n", UINT32_C(1));
    expect_output(&console, "ERR LINE_TOO_LONG\r\n");
    check_state(&light, DOOR_LIGHT_MODE_AUTO, false, false, false);
}

static void nonprintable_bytes_discard_whole_line_and_recover(void)
{
    static const uint8_t invalid[] = {
        UINT8_C(0), UINT8_C(9), UINT8_C(8), UINT8_C(31),
        UINT8_C(127), UINT8_C(128), UINT8_C(255)
    };
    door_light_t light;
    serial_console_t console;
    size_t index;

    fixture(&console, &light);
    for (index = 0U; index < sizeof(invalid) / sizeof(invalid[0]); ++index) {
        feed_text(&console, &light, "MODE ", UINT32_C(1));
        serial_console_feed(&console, &light, invalid[index], UINT32_C(1));
        feed_text(&console, &light, "ON\r\n", UINT32_C(1));
        expect_output(&console, "ERR BAD_INPUT\r\n");
        check_state(&light, DOOR_LIGHT_MODE_AUTO, false, false, false);
        feed_text(&console, &light, "STATUS\n", UINT32_C(1));
        expect_output(&console, DEFAULT_OK);
    }
}

static void bad_input_remains_first_error_after_many_printable_bytes(void)
{
    door_light_t light;
    serial_console_t console;
    unsigned int index;

    fixture(&console, &light);
    serial_console_feed(&console, &light, UINT8_C(0), UINT32_C(1));
    for (index = 0U; index < 80U; ++index) {
        serial_console_feed(&console, &light, (uint8_t)'A', UINT32_C(1));
    }
    feed_text(&console, &light, "\nSTATUS\n", UINT32_C(1));
    expect_output(&console, "ERR BAD_INPUT\r\n" DEFAULT_OK);
    check_state(&light, DOOR_LIGHT_MODE_AUTO, false, false, false);
}

static void uart_error_discards_until_newline_and_rearms_after_cr(void)
{
    door_light_t light;
    serial_console_t console;

    fixture(&console, &light);
    feed_text(&console, &light, "DOOR ", UINT32_C(1));
    serial_console_rx_error(&console);
    feed_text(&console, &light, "OPEN", UINT32_C(1));
    expect_empty(&console);
    feed_text(&console, &light, "\r\nSTATUS\r", UINT32_C(1));
    expect_output(&console, "ERR UART_RX\r\n" DEFAULT_OK);
    check_state(&light, DOOR_LIGHT_MODE_AUTO, false, false, false);
    serial_console_rx_error(&console);
    feed_text(&console, &light, "\nDOOR OPEN\n", UINT32_C(2));
    expect_output(&console, "ERR UART_RX\r\nOK " AUTO_OPEN_ON);
}

static void uart_error_overrides_previous_line_error(void)
{
    door_light_t light;
    serial_console_t console;
    unsigned int index;

    fixture(&console, &light);
    serial_console_feed(&console, &light, UINT8_C(0), UINT32_C(1));
    serial_console_rx_error(&console);
    feed_text(&console, &light, "DOOR OPEN\n", UINT32_C(1));
    expect_output(&console, "ERR UART_RX\r\n");
    for (index = 0U; index < 64U; ++index) {
        serial_console_feed(&console, &light, (uint8_t)'A', UINT32_C(2));
    }
    serial_console_rx_error(&console);
    serial_console_rx_error(&console);
    feed_text(&console, &light, "MODE ON\nSTATUS\n", UINT32_C(2));
    expect_output(&console, "ERR UART_RX\r\n" DEFAULT_OK);
    check_state(&light, DOOR_LIGHT_MODE_AUTO, false, false, false);
}

static void repeated_close_and_auto_preserve_original_deadline(void)
{
    door_light_t light;
    serial_console_t console;

    fixture(&console, &light);
    feed_text(&console, &light, "DOOR OPEN\n", UINT32_C(1));
    expect_output(&console, "OK " AUTO_OPEN_ON);
    feed_text(&console, &light, "DOOR CLOSE\n", UINT32_C(100));
    expect_output(&console, "OK " AUTO_CLOSED_WAIT);
    feed_text(&console, &light, "DOOR CLOSE\n", UINT32_C(1000));
    expect_output(&console, "OK " AUTO_CLOSED_WAIT);
    feed_text(&console, &light, "MODE AUTO\n", UINT32_C(5099));
    expect_output(&console, "OK " AUTO_CLOSED_WAIT);
    CHECK(light.closed_at_ms == UINT32_C(100));
    check_state(&light, DOOR_LIGHT_MODE_AUTO, false, true, true);
    feed_text(&console, &light, "DOOR CLOSE\n", UINT32_C(5100));
    expect_output(&console, DEFAULT_OK);
    feed_text(&console, &light, "MODE AUTO\n", UINT32_C(5101));
    expect_output(&console, DEFAULT_OK);
    check_state(&light, DOOR_LIGHT_MODE_AUTO, false, false, false);
}

static void observe_reports_each_changed_state_once(void)
{
    door_light_t light;
    serial_console_t console;

    fixture(&console, &light);
    serial_console_observe(&console, &light);
    expect_empty(&console);
    door_light_set_door(&light, true, UINT32_C(1));
    serial_console_observe(&console, &light);
    expect_output(&console, "EVT " AUTO_OPEN_ON);
    serial_console_observe(&console, &light);
    expect_empty(&console);
    door_light_set_door(&light, false, UINT32_C(2));
    serial_console_observe(&console, &light);
    expect_output(&console, "EVT " AUTO_CLOSED_WAIT);
    door_light_set_mode(&light, DOOR_LIGHT_MODE_FORCE_ON, UINT32_C(3));
    serial_console_observe(&console, &light);
    expect_output(&console, "EVT " FORCED_ON_CLOSED);
    door_light_set_mode(&light, DOOR_LIGHT_MODE_FORCE_OFF, UINT32_C(4));
    serial_console_observe(&console, &light);
    expect_output(&console, "EVT " FORCED_OFF_CLOSED);
    serial_console_observe(&console, &light);
    expect_empty(&console);
}

static void commands_do_not_generate_duplicate_events(void)
{
    door_light_t light;
    serial_console_t console;

    fixture(&console, &light);
    feed_text(&console, &light, "DOOR OPEN\n", UINT32_C(1));
    serial_console_observe(&console, &light);
    expect_output(&console, "OK " AUTO_OPEN_ON);
    feed_text(&console, &light, "STATUS\nDOOR OPEN\n", UINT32_C(2));
    serial_console_observe(&console, &light);
    expect_output(&console, "OK " AUTO_OPEN_ON "OK " AUTO_OPEN_ON);
    feed_text(&console, &light, "MODE ON\n", UINT32_C(3));
    serial_console_observe(&console, &light);
    expect_output(&console,
                  "OK MODE=FORCE_ON DOOR=OPEN LAMP=ON TIMER=IDLE\r\n");
    door_light_update(&light, true, false, UINT32_C(4));
    serial_console_observe(&console, &light);
    expect_output(&console, "EVT " FORCED_ON_CLOSED);
    serial_console_observe(&console, &light);
    expect_empty(&console);
}

static void tick_expiry_generates_one_event_at_exact_boundary(void)
{
    door_light_t light;
    serial_console_t console;

    fixture(&console, &light);
    feed_text(&console, &light, "DOOR OPEN\n", UINT32_C(1));
    expect_output(&console, "OK " AUTO_OPEN_ON);
    feed_text(&console, &light, "DOOR CLOSE\n", UINT32_C(10));
    expect_output(&console, "OK " AUTO_CLOSED_WAIT);
    door_light_tick(&light, UINT32_C(5009));
    serial_console_observe(&console, &light);
    expect_empty(&console);
    door_light_tick(&light, UINT32_C(5010));
    serial_console_observe(&console, &light);
    expect_output(&console, "EVT " AUTO_CLOSED_OFF);
    door_light_tick(&light, UINT32_C(9000));
    serial_console_observe(&console, &light);
    expect_empty(&console);
}

static void tx_peek_does_not_consume_and_pop_consumes_one_byte(void)
{
    door_light_t light;
    serial_console_t console;
    uint8_t first = UINT8_C(0);
    uint8_t again = UINT8_C(0);

    door_light_init(&light);
    serial_console_init(&console, &light);
    CHECK(serial_console_tx_peek(&console, &first));
    CHECK(first == (uint8_t)'R');
    CHECK(serial_console_tx_peek(&console, &again));
    CHECK(again == first);
    serial_console_tx_pop(&console);
    CHECK(serial_console_tx_peek(&console, &again));
    CHECK(again == (uint8_t)'E');
    expect_output(&console, "EADY\r\nSTATE " AUTO_CLOSED_OFF);
    serial_console_tx_pop(&console);
    serial_console_tx_pop(&console);
    expect_empty(&console);
    feed_text(&console, &light, "STATUS\n", UINT32_C(1));
    expect_output(&console, DEFAULT_OK);
}

static void tx_full_drops_whole_lines_and_coalesces_notice(void)
{
    door_light_t light;
    serial_console_t console;
    char expected[1024];

    fixture(&console, &light);
    fill_default_queue(&console, &light);
    CHECK(console.dropped_responses == UINT32_C(0));
    feed_text(&console, &light, "STATUS\nSTATUS\nSTATUS\n", UINT32_C(0));
    CHECK(console.dropped_responses == UINT32_C(3));
    CHECK(console.overflow_pending);
    repeated_default_output(expected, 11U, true);
    expect_output(&console, expected);
    CHECK(!console.overflow_pending);
    CHECK(console.dropped_responses == UINT32_C(3));
    expect_empty(&console);
}

static void tx_full_notice_waits_for_space_and_follows_queued_bytes(void)
{
    door_light_t light;
    serial_console_t console;
    char expected[1024];
    char output[1024];
    uint8_t byte = UINT8_C(0);
    unsigned int index;

    fixture(&console, &light);
    fill_default_queue(&console, &light);
    feed_text(&console, &light, "STATUS\n", UINT32_C(0));
    CHECK(console.dropped_responses == UINT32_C(1));
    /* Only five bytes are free; the thirteen-byte notice needs eight pops. */
    for (index = 0U; index < 8U; ++index) {
        CHECK(serial_console_tx_peek(&console, &byte));
        CHECK(console.overflow_pending);
        output[index] = (char)byte;
        serial_console_tx_pop(&console);
    }
    CHECK(serial_console_tx_peek(&console, &byte));
    CHECK(!console.overflow_pending);
    CHECK(byte == (uint8_t)DEFAULT_OK[8]);
    (void)read_output(&console, output + 8U, sizeof(output) - 8U);
    repeated_default_output(expected, 11U, true);
    CHECK(strcmp(output, expected) == 0);
    CHECK(console.dropped_responses == UINT32_C(1));
    expect_empty(&console);
}

static void dropped_command_and_event_still_advance_snapshot(void)
{
    door_light_t light;
    serial_console_t console;
    char expected[1024];

    fixture(&console, &light);
    fill_default_queue(&console, &light);
    feed_text(&console, &light, "DOOR OPEN\n", UINT32_C(1));
    check_state(&light, DOOR_LIGHT_MODE_AUTO, true, true, false);
    CHECK(console.dropped_responses == UINT32_C(1));
    serial_console_observe(&console, &light);
    CHECK(console.dropped_responses == UINT32_C(1));
    door_light_set_door(&light, false, UINT32_C(2));
    serial_console_observe(&console, &light);
    CHECK(console.dropped_responses == UINT32_C(2));
    serial_console_observe(&console, &light);
    CHECK(console.dropped_responses == UINT32_C(2));
    repeated_default_output(expected, 11U, true);
    expect_output(&console, expected);
    serial_console_observe(&console, &light);
    expect_empty(&console);
    feed_text(&console, &light, "STATUS\n", UINT32_C(5002));
    expect_output(&console, DEFAULT_OK);
    CHECK(console.dropped_responses == UINT32_C(2));
}

static void tx_ring_wraps_and_accepts_commands_after_overflow_recovery(void)
{
    door_light_t light;
    serial_console_t console;
    char expected[1024];
    unsigned int batch;
    unsigned int index;

    fixture(&console, &light);
    repeated_default_output(expected, 6U, false);
    /* Repeated batches move both ring indices across its end several times. */
    for (batch = 0U; batch < 6U; ++batch) {
        for (index = 0U; index < 6U; ++index) {
            feed_text(&console, &light, "STATUS\n", UINT32_C(0));
        }
        expect_output(&console, expected);
    }
    CHECK(console.dropped_responses == UINT32_C(0));
    fill_default_queue(&console, &light);
    feed_text(&console, &light, "STATUS\n", UINT32_C(0));
    repeated_default_output(expected, 11U, true);
    expect_output(&console, expected);
    CHECK(console.dropped_responses == UINT32_C(1));
    feed_text(&console, &light, "DOOR OPEN\nMODE OFF\n", UINT32_C(1));
    expect_output(&console, "OK " AUTO_OPEN_ON
                  "OK MODE=FORCE_OFF DOOR=OPEN LAMP=OFF TIMER=IDLE\r\n");
    CHECK(!console.overflow_pending);
    CHECK(console.dropped_responses == UINT32_C(1));
}

static void run_test(const char *name, void (*test)(void))
{
    unsigned int failures_before = failed_checks;

    ++total_tests;
    test();
    if (failed_checks == failures_before) {
        ++passed_tests;
        printf("[PASS] %s\n", name);
    } else {
        printf("[FAIL] %s\n", name);
    }
}

static void application_log_uses_queue_without_changing_command_state(void)
{
    serial_console_t console;
    door_light_t light;
    fixture(&console, &light);
    serial_console_log_line(&console, "CAN LOOPBACK START\r\n");
    feed_text(&console, &light, "STATUS\n", UINT32_C(0));
    expect_output(&console, "CAN LOOPBACK START\r\n" DEFAULT_OK);
    check_state(&light, DOOR_LIGHT_MODE_AUTO, false, false, false);
    serial_console_observe(&console, &light);
    expect_empty(&console);
}

int main(void)
{
    run_test("application_log_uses_queue_without_changing_command_state",
             application_log_uses_queue_without_changing_command_state);
    run_test("startup_queues_ready_then_default_state",
             startup_queues_ready_then_default_state);
    run_test("startup_captures_existing_waiting_state",
             startup_captures_existing_waiting_state);
    run_test("status_services_timer_and_saves_snapshot",
             status_services_timer_and_saves_snapshot);
    run_test("all_six_commands_report_resulting_state",
             all_six_commands_report_resulting_state);
    run_test("cr_lf_crlf_and_fragmented_input_finish_one_line",
             cr_lf_crlf_and_fragmented_input_finish_one_line);
    run_test("empty_and_space_only_lines_are_ignored",
             empty_and_space_only_lines_are_ignored);
    run_test("leading_and_trailing_ascii_spaces_are_trimmed",
             leading_and_trailing_ascii_spaces_are_trimmed);
    run_test("case_prefix_and_internal_space_errors_do_not_mutate",
             case_prefix_and_internal_space_errors_do_not_mutate);
    run_test("exactly_63_printable_bytes_are_accepted",
             exactly_63_printable_bytes_are_accepted);
    run_test("byte_64_discards_entire_line_and_next_line_recovers",
             byte_64_discards_entire_line_and_next_line_recovers);
    run_test("line_too_long_remains_first_error_after_bad_byte",
             line_too_long_remains_first_error_after_bad_byte);
    run_test("nonprintable_bytes_discard_whole_line_and_recover",
             nonprintable_bytes_discard_whole_line_and_recover);
    run_test("bad_input_remains_first_error_after_many_printable_bytes",
             bad_input_remains_first_error_after_many_printable_bytes);
    run_test("uart_error_discards_until_newline_and_rearms_after_cr",
             uart_error_discards_until_newline_and_rearms_after_cr);
    run_test("uart_error_overrides_previous_line_error",
             uart_error_overrides_previous_line_error);
    run_test("repeated_close_and_auto_preserve_original_deadline",
             repeated_close_and_auto_preserve_original_deadline);
    run_test("observe_reports_each_changed_state_once",
             observe_reports_each_changed_state_once);
    run_test("commands_do_not_generate_duplicate_events",
             commands_do_not_generate_duplicate_events);
    run_test("tick_expiry_generates_one_event_at_exact_boundary",
             tick_expiry_generates_one_event_at_exact_boundary);
    run_test("tx_peek_does_not_consume_and_pop_consumes_one_byte",
             tx_peek_does_not_consume_and_pop_consumes_one_byte);
    run_test("tx_full_drops_whole_lines_and_coalesces_notice",
             tx_full_drops_whole_lines_and_coalesces_notice);
    run_test("tx_full_notice_waits_for_space_and_follows_queued_bytes",
             tx_full_notice_waits_for_space_and_follows_queued_bytes);
    run_test("dropped_command_and_event_still_advance_snapshot",
             dropped_command_and_event_still_advance_snapshot);
    run_test("tx_ring_wraps_and_accepts_commands_after_overflow_recovery",
             tx_ring_wraps_and_accepts_commands_after_overflow_recovery);
    printf("RESULT: %u/%u tests passed, %u checks, %u failed\n",
           passed_tests, total_tests, total_checks, failed_checks);
    return failed_checks == 0U ? 0 : 1;
}
