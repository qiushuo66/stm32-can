#include "door_light.h"

#include <stdio.h>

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

static void check_state(const door_light_t *light, door_light_mode_t mode,
                        bool door_open, bool lamp_on, bool delay_active)
{
    CHECK(light->mode == mode);
    CHECK(light->door_open == door_open);
    CHECK(light->lamp_on == lamp_on);
    CHECK(light->delay_active == delay_active);
}

static void close_at(door_light_t *light, uint32_t now_ms)
{
    door_light_init(light);
    door_light_set_door(light, true, now_ms - UINT32_C(1));
    door_light_set_door(light, false, now_ms);
}

static void tick_idle_leaves_state_and_key_history_unchanged(void)
{
    door_light_t light;

    door_light_init(&light);
    door_light_update(&light, true, true, UINT32_C(1));
    door_light_tick(&light, UINT32_C(10000));
    check_state(&light, DOOR_LIGHT_MODE_FORCE_ON, true, true, false);
    CHECK(light.last_pressed);
    CHECK(light.last_mode_pressed);
}

static void setters_open_close_and_tick_at_deadline(void)
{
    door_light_t light;

    door_light_init(&light);
    door_light_set_door(&light, true, UINT32_C(10));
    check_state(&light, DOOR_LIGHT_MODE_AUTO, true, true, false);
    door_light_set_door(&light, false, UINT32_C(20));
    check_state(&light, DOOR_LIGHT_MODE_AUTO, false, true, true);
    CHECK(light.closed_at_ms == UINT32_C(20));
    door_light_tick(&light, UINT32_C(5019));
    check_state(&light, DOOR_LIGHT_MODE_AUTO, false, true, true);
    door_light_tick(&light, UINT32_C(5020));
    check_state(&light, DOOR_LIGHT_MODE_AUTO, false, false, false);
}

static void repeated_close_does_not_extend_delay(void)
{
    door_light_t light;

    close_at(&light, UINT32_C(100));
    door_light_set_door(&light, false, UINT32_C(500));
    door_light_set_door(&light, false, UINT32_C(5099));
    CHECK(light.closed_at_ms == UINT32_C(100));
    check_state(&light, DOOR_LIGHT_MODE_AUTO, false, true, true);
    door_light_tick(&light, UINT32_C(5100));
    check_state(&light, DOOR_LIGHT_MODE_AUTO, false, false, false);
}

static void repeated_auto_does_not_cancel_delay(void)
{
    door_light_t light;

    close_at(&light, UINT32_C(100));
    door_light_set_mode(&light, DOOR_LIGHT_MODE_AUTO, UINT32_C(500));
    door_light_set_mode(&light, DOOR_LIGHT_MODE_AUTO, UINT32_C(5099));
    CHECK(light.closed_at_ms == UINT32_C(100));
    check_state(&light, DOOR_LIGHT_MODE_AUTO, false, true, true);
    door_light_tick(&light, UINT32_C(5100));
    check_state(&light, DOOR_LIGHT_MODE_AUTO, false, false, false);
}

static void repeated_door_setter_services_expired_delay(void)
{
    door_light_t light;

    close_at(&light, UINT32_C(100));
    door_light_set_door(&light, false, UINT32_C(5100));
    check_state(&light, DOOR_LIGHT_MODE_AUTO, false, false, false);
    CHECK(light.closed_at_ms == UINT32_C(100));
    door_light_set_door(&light, false, UINT32_C(7000));
    check_state(&light, DOOR_LIGHT_MODE_AUTO, false, false, false);
}

static void repeated_mode_setter_services_expired_delay(void)
{
    door_light_t light;

    close_at(&light, UINT32_C(100));
    door_light_set_mode(&light, DOOR_LIGHT_MODE_AUTO, UINT32_C(5100));
    check_state(&light, DOOR_LIGHT_MODE_AUTO, false, false, false);
    CHECK(light.closed_at_ms == UINT32_C(100));
}

static void reopen_at_expiry_finishes_with_lamp_on(void)
{
    door_light_t light;

    close_at(&light, UINT32_C(100));
    door_light_set_door(&light, true, UINT32_C(5100));
    check_state(&light, DOOR_LIGHT_MODE_AUTO, true, true, false);
    door_light_tick(&light, UINT32_C(10000));
    check_state(&light, DOOR_LIGHT_MODE_AUTO, true, true, false);
}

static void forced_modes_track_door_without_starting_timer(void)
{
    door_light_t light;

    door_light_init(&light);
    door_light_set_mode(&light, DOOR_LIGHT_MODE_FORCE_ON, UINT32_C(1));
    door_light_set_door(&light, true, UINT32_C(2));
    check_state(&light, DOOR_LIGHT_MODE_FORCE_ON, true, true, false);
    door_light_set_door(&light, false, UINT32_C(3));
    check_state(&light, DOOR_LIGHT_MODE_FORCE_ON, false, true, false);
    door_light_set_mode(&light, DOOR_LIGHT_MODE_FORCE_OFF, UINT32_C(4));
    door_light_set_door(&light, true, UINT32_C(5));
    check_state(&light, DOOR_LIGHT_MODE_FORCE_OFF, true, false, false);
    door_light_set_door(&light, false, UINT32_C(6));
    door_light_tick(&light, UINT32_C(10000));
    check_state(&light, DOOR_LIGHT_MODE_FORCE_OFF, false, false, false);
}

static void returning_auto_uses_current_door_and_no_old_timer(void)
{
    door_light_t light;

    close_at(&light, UINT32_C(10));
    door_light_set_mode(&light, DOOR_LIGHT_MODE_FORCE_ON, UINT32_C(20));
    door_light_set_mode(&light, DOOR_LIGHT_MODE_AUTO, UINT32_C(30));
    check_state(&light, DOOR_LIGHT_MODE_AUTO, false, false, false);
    door_light_set_mode(&light, DOOR_LIGHT_MODE_FORCE_OFF, UINT32_C(40));
    door_light_set_door(&light, true, UINT32_C(50));
    door_light_set_mode(&light, DOOR_LIGHT_MODE_AUTO, UINT32_C(60));
    check_state(&light, DOOR_LIGHT_MODE_AUTO, true, true, false);
    door_light_tick(&light, UINT32_C(10000));
    check_state(&light, DOOR_LIGHT_MODE_AUTO, true, true, false);
}

static void setters_preserve_both_held_key_histories(void)
{
    door_light_t light;

    door_light_init(&light);
    door_light_update(&light, true, true, UINT32_C(1));
    door_light_set_door(&light, false, UINT32_C(2));
    door_light_set_mode(&light, DOOR_LIGHT_MODE_FORCE_OFF, UINT32_C(3));
    door_light_tick(&light, UINT32_C(4));
    CHECK(light.last_pressed);
    CHECK(light.last_mode_pressed);
    door_light_update(&light, true, true, UINT32_C(5));
    check_state(&light, DOOR_LIGHT_MODE_FORCE_OFF, false, false, false);
    door_light_update(&light, false, false, UINT32_C(6));
    door_light_update(&light, true, true, UINT32_C(7));
    check_state(&light, DOOR_LIGHT_MODE_AUTO, true, true, false);
}

static void setters_and_button_edges_share_one_state_machine(void)
{
    door_light_t light;

    door_light_init(&light);
    door_light_set_door(&light, true, UINT32_C(1));
    CHECK(!light.last_pressed);
    CHECK(!light.last_mode_pressed);
    door_light_update(&light, true, false, UINT32_C(2));
    check_state(&light, DOOR_LIGHT_MODE_AUTO, false, true, true);
    CHECK(light.closed_at_ms == UINT32_C(2));
    door_light_set_mode(&light, DOOR_LIGHT_MODE_FORCE_OFF, UINT32_C(3));
    CHECK(!light.last_mode_pressed);
    door_light_update(&light, true, true, UINT32_C(4));
    check_state(&light, DOOR_LIGHT_MODE_AUTO, false, false, false);
    door_light_set_door(&light, true, UINT32_C(5));
    door_light_update(&light, true, true, UINT32_C(6));
    check_state(&light, DOOR_LIGHT_MODE_AUTO, true, true, false);
    door_light_update(&light, false, false, UINT32_C(7));
    door_light_update(&light, true, false, UINT32_C(8));
    check_state(&light, DOOR_LIGHT_MODE_AUTO, false, true, true);
    CHECK(light.closed_at_ms == UINT32_C(8));
}

static void setters_preserve_delay_across_clock_rollover(void)
{
    door_light_t light;
    const uint32_t closed_at = UINT32_MAX - UINT32_C(999);

    close_at(&light, closed_at);
    door_light_set_door(&light, false, UINT32_C(1000));
    door_light_set_mode(&light, DOOR_LIGHT_MODE_AUTO, UINT32_C(3999));
    check_state(&light, DOOR_LIGHT_MODE_AUTO, false, true, true);
    CHECK(light.closed_at_ms == closed_at);
    door_light_set_door(&light, false, UINT32_C(4000));
    check_state(&light, DOOR_LIGHT_MODE_AUTO, false, false, false);
    door_light_set_door(&light, true, UINT32_C(4001));
    check_state(&light, DOOR_LIGHT_MODE_AUTO, true, true, false);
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

int main(void)
{
    run_test("tick_idle_leaves_state_and_key_history_unchanged",
             tick_idle_leaves_state_and_key_history_unchanged);
    run_test("setters_open_close_and_tick_at_deadline",
             setters_open_close_and_tick_at_deadline);
    run_test("repeated_close_does_not_extend_delay",
             repeated_close_does_not_extend_delay);
    run_test("repeated_auto_does_not_cancel_delay",
             repeated_auto_does_not_cancel_delay);
    run_test("repeated_door_setter_services_expired_delay",
             repeated_door_setter_services_expired_delay);
    run_test("repeated_mode_setter_services_expired_delay",
             repeated_mode_setter_services_expired_delay);
    run_test("reopen_at_expiry_finishes_with_lamp_on",
             reopen_at_expiry_finishes_with_lamp_on);
    run_test("forced_modes_track_door_without_starting_timer",
             forced_modes_track_door_without_starting_timer);
    run_test("returning_auto_uses_current_door_and_no_old_timer",
             returning_auto_uses_current_door_and_no_old_timer);
    run_test("setters_preserve_both_held_key_histories",
             setters_preserve_both_held_key_histories);
    run_test("setters_and_button_edges_share_one_state_machine",
             setters_and_button_edges_share_one_state_machine);
    run_test("setters_preserve_delay_across_clock_rollover",
             setters_preserve_delay_across_clock_rollover);
    printf("RESULT: %u/%u tests passed, %u checks, %u failed\n",
           passed_tests, total_tests, total_checks, failed_checks);
    return failed_checks == 0U ? 0 : 1;
}
