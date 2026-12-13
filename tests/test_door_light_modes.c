#include "button_debounce.h"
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
    door_light_update(light, true, false, now_ms - UINT32_C(2));
    door_light_update(light, false, false, now_ms - UINT32_C(1));
    door_light_update(light, true, false, now_ms);
}

static void enter_force_off(door_light_t *light)
{
    door_light_init(light);
    door_light_update(light, false, true, UINT32_C(1));
    door_light_update(light, false, false, UINT32_C(2));
    door_light_update(light, false, true, UINT32_C(3));
    door_light_update(light, false, false, UINT32_C(4));
}

static void raw_pair(door_light_t *light, button_debounce_t *door_button,
                     button_debounce_t *mode_button, bool raw_door,
                     bool raw_mode, uint32_t now_ms)
{
    bool door_pressed = button_debounce_update(door_button, raw_door, now_ms);
    bool mode_pressed = button_debounce_update(mode_button, raw_mode, now_ms);

    door_light_update(light, door_pressed, mode_pressed, now_ms);
}

static void default_mode_is_auto_closed_and_off(void)
{
    door_light_t light;

    door_light_init(&light);
    check_state(&light, DOOR_LIGHT_MODE_AUTO, false, false, false);
    CHECK(!light.last_pressed);
    CHECK(!light.last_mode_pressed);
    door_light_update(&light, false, false, UINT32_C(10000));
    check_state(&light, DOOR_LIGHT_MODE_AUTO, false, false, false);
}

static void mode_key_cycles_three_modes(void)
{
    door_light_t light;

    door_light_init(&light);
    door_light_update(&light, false, true, UINT32_C(1));
    check_state(&light, DOOR_LIGHT_MODE_FORCE_ON, false, true, false);
    door_light_update(&light, false, false, UINT32_C(2));
    door_light_update(&light, false, true, UINT32_C(3));
    check_state(&light, DOOR_LIGHT_MODE_FORCE_OFF, false, false, false);
    door_light_update(&light, false, false, UINT32_C(4));
    door_light_update(&light, false, true, UINT32_C(5));
    check_state(&light, DOOR_LIGHT_MODE_AUTO, false, false, false);
}

static void mode_hold_changes_once_and_release_arms_next_press(void)
{
    door_light_t light;

    door_light_init(&light);
    door_light_update(&light, false, true, UINT32_C(1));
    check_state(&light, DOOR_LIGHT_MODE_FORCE_ON, false, true, false);
    door_light_update(&light, false, true, UINT32_C(2));
    door_light_update(&light, false, true, UINT32_C(10000));
    check_state(&light, DOOR_LIGHT_MODE_FORCE_ON, false, true, false);
    door_light_update(&light, false, false, UINT32_C(10001));
    check_state(&light, DOOR_LIGHT_MODE_FORCE_ON, false, true, false);
    CHECK(!light.last_mode_pressed);
    door_light_update(&light, false, true, UINT32_C(10002));
    check_state(&light, DOOR_LIGHT_MODE_FORCE_OFF, false, false, false);
}

static void force_on_tracks_door_without_an_off_timer(void)
{
    door_light_t light;

    door_light_init(&light);
    door_light_update(&light, false, true, UINT32_C(1));
    door_light_update(&light, true, true, UINT32_C(10));
    check_state(&light, DOOR_LIGHT_MODE_FORCE_ON, true, true, false);
    door_light_update(&light, false, false, UINT32_C(11));
    door_light_update(&light, true, false, UINT32_C(12));
    check_state(&light, DOOR_LIGHT_MODE_FORCE_ON, false, true, false);
    door_light_update(&light, false, false, UINT32_C(10000));
    check_state(&light, DOOR_LIGHT_MODE_FORCE_ON, false, true, false);
}

static void force_off_tracks_door_without_lighting_or_timing(void)
{
    door_light_t light;

    enter_force_off(&light);
    check_state(&light, DOOR_LIGHT_MODE_FORCE_OFF, false, false, false);
    door_light_update(&light, true, false, UINT32_C(10));
    check_state(&light, DOOR_LIGHT_MODE_FORCE_OFF, true, false, false);
    door_light_update(&light, false, false, UINT32_C(11));
    door_light_update(&light, true, false, UINT32_C(12));
    check_state(&light, DOOR_LIGHT_MODE_FORCE_OFF, false, false, false);
    door_light_update(&light, false, false, UINT32_C(10000));
    check_state(&light, DOOR_LIGHT_MODE_FORCE_OFF, false, false, false);
}

static void force_mode_cancels_pending_timer_without_revival(void)
{
    door_light_t light;

    close_at(&light, UINT32_C(100));
    door_light_update(&light, false, true, UINT32_C(200));
    check_state(&light, DOOR_LIGHT_MODE_FORCE_ON, false, true, false);
    /* The previous automatic deadline must not extinguish forced-on output. */
    door_light_update(&light, false, false, UINT32_C(5100));
    check_state(&light, DOOR_LIGHT_MODE_FORCE_ON, false, true, false);
    door_light_update(&light, false, true, UINT32_C(5200));
    door_light_update(&light, false, false, UINT32_C(5201));
    door_light_update(&light, false, true, UINT32_C(5202));
    check_state(&light, DOOR_LIGHT_MODE_AUTO, false, false, false);
    door_light_update(&light, false, false, UINT32_C(9000));
    check_state(&light, DOOR_LIGHT_MODE_AUTO, false, false, false);
}

static void returning_to_auto_with_open_door_lights_immediately(void)
{
    door_light_t light;

    enter_force_off(&light);
    door_light_update(&light, true, false, UINT32_C(10));
    door_light_update(&light, false, false, UINT32_C(11));
    door_light_update(&light, false, true, UINT32_C(12));
    check_state(&light, DOOR_LIGHT_MODE_AUTO, true, true, false);
    door_light_update(&light, false, false, UINT32_C(4000));
    check_state(&light, DOOR_LIGHT_MODE_AUTO, true, true, false);
}

static void returning_to_auto_with_closed_door_is_off_without_delay(void)
{
    door_light_t light;

    enter_force_off(&light);
    door_light_update(&light, false, true, UINT32_C(10));
    check_state(&light, DOOR_LIGHT_MODE_AUTO, false, false, false);
    door_light_update(&light, false, false, UINT32_C(3010));
    check_state(&light, DOOR_LIGHT_MODE_AUTO, false, false, false);
    CHECK(!light.last_mode_pressed);
}

static void auto_return_uses_latest_door_state_from_forced_modes(void)
{
    door_light_t light;

    door_light_init(&light);
    door_light_update(&light, false, true, UINT32_C(1));
    door_light_update(&light, true, false, UINT32_C(10));
    check_state(&light, DOOR_LIGHT_MODE_FORCE_ON, true, true, false);
    door_light_update(&light, false, false, UINT32_C(11));
    door_light_update(&light, true, false, UINT32_C(12));
    check_state(&light, DOOR_LIGHT_MODE_FORCE_ON, false, true, false);
    door_light_update(&light, false, false, UINT32_C(13));
    door_light_update(&light, true, false, UINT32_C(14));
    door_light_update(&light, false, true, UINT32_C(16));
    check_state(&light, DOOR_LIGHT_MODE_FORCE_OFF, true, false, false);
    door_light_update(&light, false, false, UINT32_C(17));
    door_light_update(&light, false, true, UINT32_C(18));
    check_state(&light, DOOR_LIGHT_MODE_AUTO, true, true, false);
}

static void simultaneous_close_and_auto_return_finishes_off_without_delay(void)
{
    door_light_t light;

    enter_force_off(&light);
    door_light_update(&light, true, false, UINT32_C(10));
    check_state(&light, DOOR_LIGHT_MODE_FORCE_OFF, true, false, false);
    door_light_update(&light, false, false, UINT32_C(11));
    /* Close in FORCE_OFF first, then return to AUTO using the new door state. */
    door_light_update(&light, true, true, UINT32_C(12));
    check_state(&light, DOOR_LIGHT_MODE_AUTO, false, false, false);
    CHECK(light.last_pressed);
    CHECK(light.last_mode_pressed);
}

static void simultaneous_open_and_force_on_changes_each_state_once(void)
{
    door_light_t light;

    door_light_init(&light);
    door_light_update(&light, true, true, UINT32_C(10));
    check_state(&light, DOOR_LIGHT_MODE_FORCE_ON, true, true, false);
    door_light_update(&light, true, true, UINT32_C(11));
    check_state(&light, DOOR_LIGHT_MODE_FORCE_ON, true, true, false);
}

static void door_and_mode_edges_do_not_substitute_for_each_other(void)
{
    door_light_t light;

    door_light_init(&light);
    door_light_update(&light, true, false, UINT32_C(10));
    check_state(&light, DOOR_LIGHT_MODE_AUTO, true, true, false);
    door_light_update(&light, false, false, UINT32_C(11));
    door_light_update(&light, false, true, UINT32_C(12));
    check_state(&light, DOOR_LIGHT_MODE_FORCE_ON, true, true, false);
    door_light_update(&light, false, false, UINT32_C(13));
    door_light_update(&light, true, false, UINT32_C(14));
    check_state(&light, DOOR_LIGHT_MODE_FORCE_ON, false, true, false);
    door_light_update(&light, false, false, UINT32_C(15));
    door_light_update(&light, false, true, UINT32_C(16));
    check_state(&light, DOOR_LIGHT_MODE_FORCE_OFF, false, false, false);
}

static void mode_event_wins_when_old_timer_expires_in_same_sample(void)
{
    door_light_t light;

    close_at(&light, UINT32_C(100));
    door_light_update(&light, false, true, UINT32_C(5100));
    check_state(&light, DOOR_LIGHT_MODE_FORCE_ON, false, true, false);
    door_light_update(&light, false, true, UINT32_C(5101));
    check_state(&light, DOOR_LIGHT_MODE_FORCE_ON, false, true, false);
}

static void held_door_key_does_not_toggle_during_mode_changes(void)
{
    door_light_t light;

    door_light_init(&light);
    door_light_update(&light, true, false, UINT32_C(1));
    door_light_update(&light, true, true, UINT32_C(2));
    door_light_update(&light, true, false, UINT32_C(3));
    door_light_update(&light, true, true, UINT32_C(4));
    check_state(&light, DOOR_LIGHT_MODE_FORCE_OFF, true, false, false);
    door_light_update(&light, true, false, UINT32_C(5));
    door_light_update(&light, true, true, UINT32_C(6));
    check_state(&light, DOOR_LIGHT_MODE_AUTO, true, true, false);
    CHECK(light.last_pressed);
}

static void two_debouncers_keep_pa2_and_pa4_bounce_independent(void)
{
    door_light_t light;
    button_debounce_t door_button;
    button_debounce_t mode_button;

    door_light_init(&light);
    button_debounce_init(&door_button, false, UINT32_C(0));
    button_debounce_init(&mode_button, false, UINT32_C(0));
    raw_pair(&light, &door_button, &mode_button, true, false, UINT32_C(10));
    raw_pair(&light, &door_button, &mode_button, false, true, UINT32_C(15));
    raw_pair(&light, &door_button, &mode_button, true, false, UINT32_C(18));
    raw_pair(&light, &door_button, &mode_button, true, true, UINT32_C(20));
    raw_pair(&light, &door_button, &mode_button, true, false, UINT32_C(25));
    raw_pair(&light, &door_button, &mode_button, true, true, UINT32_C(30));
    raw_pair(&light, &door_button, &mode_button, true, true, UINT32_C(37));
    check_state(&light, DOOR_LIGHT_MODE_AUTO, false, false, false);
    /* PA2 has now been high 20 ms; PA4 has only been high 8 ms. */
    raw_pair(&light, &door_button, &mode_button, true, true, UINT32_C(38));
    check_state(&light, DOOR_LIGHT_MODE_AUTO, true, true, false);
    CHECK(door_button.stable);
    CHECK(!mode_button.stable);
    raw_pair(&light, &door_button, &mode_button, true, false, UINT32_C(40));
    check_state(&light, DOOR_LIGHT_MODE_AUTO, true, true, false);
    raw_pair(&light, &door_button, &mode_button, true, true, UINT32_C(50));
    raw_pair(&light, &door_button, &mode_button, false, true, UINT32_C(60));
    raw_pair(&light, &door_button, &mode_button, true, true, UINT32_C(69));
    check_state(&light, DOOR_LIGHT_MODE_AUTO, true, true, false);
    /* PA2 release bounce must not restart PA4's independent 20 ms interval. */
    raw_pair(&light, &door_button, &mode_button, true, true, UINT32_C(70));
    check_state(&light, DOOR_LIGHT_MODE_FORCE_ON, true, true, false);
    raw_pair(&light, &door_button, &mode_button, false, true, UINT32_C(80));
    raw_pair(&light, &door_button, &mode_button, false, true, UINT32_C(100));
    check_state(&light, DOOR_LIGHT_MODE_FORCE_ON, true, true, false);
    CHECK(light.last_mode_pressed);
    raw_pair(&light, &door_button, &mode_button, true, true, UINT32_C(110));
    raw_pair(&light, &door_button, &mode_button, true, true, UINT32_C(130));
    check_state(&light, DOOR_LIGHT_MODE_FORCE_ON, false, true, false);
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
    run_test("default_mode_is_auto_closed_and_off", default_mode_is_auto_closed_and_off);
    run_test("mode_key_cycles_three_modes", mode_key_cycles_three_modes);
    run_test("mode_hold_changes_once_and_release_arms_next_press",
             mode_hold_changes_once_and_release_arms_next_press);
    run_test("force_on_tracks_door_without_an_off_timer",
             force_on_tracks_door_without_an_off_timer);
    run_test("force_off_tracks_door_without_lighting_or_timing",
             force_off_tracks_door_without_lighting_or_timing);
    run_test("force_mode_cancels_pending_timer_without_revival",
             force_mode_cancels_pending_timer_without_revival);
    run_test("returning_to_auto_with_open_door_lights_immediately",
             returning_to_auto_with_open_door_lights_immediately);
    run_test("returning_to_auto_with_closed_door_is_off_without_delay",
             returning_to_auto_with_closed_door_is_off_without_delay);
    run_test("auto_return_uses_latest_door_state_from_forced_modes",
             auto_return_uses_latest_door_state_from_forced_modes);
    run_test("simultaneous_close_and_auto_return_finishes_off_without_delay",
             simultaneous_close_and_auto_return_finishes_off_without_delay);
    run_test("simultaneous_open_and_force_on_changes_each_state_once",
             simultaneous_open_and_force_on_changes_each_state_once);
    run_test("door_and_mode_edges_do_not_substitute_for_each_other",
             door_and_mode_edges_do_not_substitute_for_each_other);
    run_test("mode_event_wins_when_old_timer_expires_in_same_sample",
             mode_event_wins_when_old_timer_expires_in_same_sample);
    run_test("held_door_key_does_not_toggle_during_mode_changes",
             held_door_key_does_not_toggle_during_mode_changes);
    run_test("two_debouncers_keep_pa2_and_pa4_bounce_independent",
             two_debouncers_keep_pa2_and_pa4_bounce_independent);
    printf("RESULT: %u/%u tests passed, %u checks, %u failed\n",
           passed_tests, total_tests, total_checks, failed_checks);
    return failed_checks == 0U ? 0 : 1;
}
