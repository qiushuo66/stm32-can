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

static void check_state(const door_light_t *light, bool door_open,
                        bool lamp_on, bool delay_active)
{
    CHECK(light->door_open == door_open);
    CHECK(light->lamp_on == lamp_on);
    CHECK(light->delay_active == delay_active);
}

/* Use two distinct presses, with a release between them, to close the door. */
static void close_at(door_light_t *light, uint32_t now_ms)
{
    door_light_init(light);
    door_light_update(light, true, false, now_ms - UINT32_C(2));
    door_light_update(light, false, false, now_ms - UINT32_C(1));
    door_light_update(light, true, false, now_ms);
}

static void raw_sample(door_light_t *light, button_debounce_t *button,
                       bool raw_pressed, uint32_t now_ms)
{
    bool pressed = button_debounce_update(button, raw_pressed, now_ms);
    door_light_update(light, pressed, false, now_ms);
}

static void default_closed_and_off(void)
{
    door_light_t light;

    door_light_init(&light);
    check_state(&light, false, false, false);
    CHECK(!light.last_pressed);
    door_light_update(&light, false, false, UINT32_C(10000));
    check_state(&light, false, false, false);
}

static void first_press_opens_immediately(void)
{
    door_light_t light;

    door_light_init(&light);
    door_light_update(&light, true, false, UINT32_C(42));
    check_state(&light, true, true, false);
    CHECK(light.last_pressed);
}

static void release_does_not_toggle(void)
{
    door_light_t light;

    door_light_init(&light);
    door_light_update(&light, true, false, UINT32_C(10));
    door_light_update(&light, false, false, UINT32_C(11));
    check_state(&light, true, true, false);
    CHECK(!light.last_pressed);
}

static void long_hold_does_not_repeat_press(void)
{
    door_light_t light;

    door_light_init(&light);
    door_light_update(&light, true, false, UINT32_C(10));
    door_light_update(&light, true, false, UINT32_C(100));
    check_state(&light, true, true, false);
    door_light_update(&light, true, false, UINT32_C(4000));
    check_state(&light, true, true, false);
    door_light_update(&light, true, false, UINT32_C(400000));
    check_state(&light, true, true, false);
}

static void second_press_closes_and_starts_delay(void)
{
    door_light_t light;

    close_at(&light, UINT32_C(100));
    check_state(&light, false, true, true);
    CHECK(light.closed_at_ms == UINT32_C(100));
}

static void close_delay_still_on_at_4999_ms(void)
{
    door_light_t light;

    close_at(&light, UINT32_C(100));
    door_light_update(&light, false, false, UINT32_C(5099));
    check_state(&light, false, true, true);
}

static void close_delay_turns_off_at_5000_ms(void)
{
    door_light_t light;

    close_at(&light, UINT32_C(100));
    door_light_update(&light, false, false, UINT32_C(5100));
    check_state(&light, false, false, false);
}

static void close_delay_turns_off_after_5001_ms(void)
{
    door_light_t light;

    close_at(&light, UINT32_C(100));
    door_light_update(&light, false, false, UINT32_C(5101));
    check_state(&light, false, false, false);
}

static void reopening_cancels_pending_off(void)
{
    door_light_t light;

    close_at(&light, UINT32_C(100));
    door_light_update(&light, false, false, UINT32_C(110));
    door_light_update(&light, true, false, UINT32_C(1000));
    check_state(&light, true, true, false);
    door_light_update(&light, false, false, UINT32_C(5100));
    check_state(&light, true, true, false);
    door_light_update(&light, false, false, UINT32_C(7000));
    check_state(&light, true, true, false);
}

static void closing_again_starts_a_fresh_delay(void)
{
    door_light_t light;

    close_at(&light, UINT32_C(100));
    door_light_update(&light, false, false, UINT32_C(110));
    door_light_update(&light, true, false, UINT32_C(1000));
    door_light_update(&light, false, false, UINT32_C(1010));
    door_light_update(&light, true, false, UINT32_C(1500));
    check_state(&light, false, true, true);
    CHECK(light.closed_at_ms == UINT32_C(1500));
    /* The canceled first deadline must not turn this new delay off. */
    door_light_update(&light, false, false, UINT32_C(5100));
    check_state(&light, false, true, true);
    door_light_update(&light, false, false, UINT32_C(6499));
    check_state(&light, false, true, true);
    door_light_update(&light, false, false, UINT32_C(6500));
    check_state(&light, false, false, false);
}

static void holding_close_press_does_not_extend_delay(void)
{
    door_light_t light;

    close_at(&light, UINT32_C(100));
    door_light_update(&light, true, false, UINT32_C(1000));
    check_state(&light, false, true, true);
    door_light_update(&light, true, false, UINT32_C(5099));
    check_state(&light, false, true, true);
    door_light_update(&light, true, false, UINT32_C(5100));
    check_state(&light, false, false, false);
    CHECK(light.closed_at_ms == UINT32_C(100));
}

static void close_delay_survives_clock_rollover(void)
{
    door_light_t light;
    uint32_t closed_at = UINT32_MAX - UINT32_C(1000);

    close_at(&light, closed_at);
    /* 3998 - closed_at wraps to 4999; 3999 wraps to 5000. */
    door_light_update(&light, false, false, UINT32_C(3998));
    check_state(&light, false, true, true);
    door_light_update(&light, false, false, UINT32_C(3999));
    check_state(&light, false, false, false);
    CHECK(light.closed_at_ms == closed_at);
}

static void deadline_and_reopen_same_sample_finishes_on(void)
{
    door_light_t light;

    close_at(&light, UINT32_C(100));
    door_light_update(&light, false, false, UINT32_C(101));
    door_light_update(&light, true, false, UINT32_C(5100));
    check_state(&light, true, true, false);
    door_light_update(&light, false, false, UINT32_C(5101));
    check_state(&light, true, true, false);
}

static void raw_bounce_and_long_hold_open_only_once(void)
{
    door_light_t light;
    button_debounce_t button;

    door_light_init(&light);
    button_debounce_init(&button, false, UINT32_C(0));
    raw_sample(&light, &button, true, UINT32_C(10));
    raw_sample(&light, &button, false, UINT32_C(15));
    check_state(&light, false, false, false);
    raw_sample(&light, &button, true, UINT32_C(20));
    raw_sample(&light, &button, false, UINT32_C(25));
    check_state(&light, false, false, false);
    raw_sample(&light, &button, true, UINT32_C(30));
    raw_sample(&light, &button, true, UINT32_C(49));
    check_state(&light, false, false, false);
    raw_sample(&light, &button, true, UINT32_C(50));
    check_state(&light, true, true, false);
    raw_sample(&light, &button, true, UINT32_C(51));
    raw_sample(&light, &button, true, UINT32_C(10000));
    check_state(&light, true, true, false);
    CHECK(light.last_pressed);
}

static void raw_next_press_requires_a_stable_release(void)
{
    door_light_t light;
    button_debounce_t button;

    door_light_init(&light);
    button_debounce_init(&button, false, UINT32_C(0));
    raw_sample(&light, &button, true, UINT32_C(10));
    raw_sample(&light, &button, true, UINT32_C(30));
    check_state(&light, true, true, false);

    /* A 19 ms release is rejected; pressing again is still the same hold. */
    raw_sample(&light, &button, false, UINT32_C(100));
    raw_sample(&light, &button, false, UINT32_C(119));
    raw_sample(&light, &button, true, UINT32_C(120));
    raw_sample(&light, &button, true, UINT32_C(200));
    check_state(&light, true, true, false);
    CHECK(light.last_pressed);

    raw_sample(&light, &button, false, UINT32_C(210));
    raw_sample(&light, &button, false, UINT32_C(229));
    check_state(&light, true, true, false);
    CHECK(light.last_pressed);
    raw_sample(&light, &button, false, UINT32_C(230));
    check_state(&light, true, true, false);
    CHECK(!light.last_pressed);

    raw_sample(&light, &button, true, UINT32_C(240));
    raw_sample(&light, &button, true, UINT32_C(259));
    check_state(&light, true, true, false);
    CHECK(!light.last_pressed);
    raw_sample(&light, &button, true, UINT32_C(260));
    check_state(&light, false, true, true);
    CHECK(light.closed_at_ms == UINT32_C(260));
}

static void raw_initially_held_opens_once_after_20_ms(void)
{
    door_light_t light;
    button_debounce_t button;

    door_light_init(&light);
    button_debounce_init(&button, true, UINT32_C(42));
    raw_sample(&light, &button, true, UINT32_C(42));
    check_state(&light, false, false, false);
    raw_sample(&light, &button, true, UINT32_C(61));
    check_state(&light, false, false, false);
    raw_sample(&light, &button, true, UINT32_C(62));
    check_state(&light, true, true, false);
    raw_sample(&light, &button, true, UINT32_C(63));
    raw_sample(&light, &button, true, UINT32_C(10000));
    check_state(&light, true, true, false);
    CHECK(light.last_pressed);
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
    run_test("default_closed_and_off", default_closed_and_off);
    run_test("first_press_opens_immediately", first_press_opens_immediately);
    run_test("release_does_not_toggle", release_does_not_toggle);
    run_test("long_hold_does_not_repeat_press", long_hold_does_not_repeat_press);
    run_test("second_press_closes_and_starts_delay",
             second_press_closes_and_starts_delay);
    run_test("close_delay_still_on_at_4999_ms", close_delay_still_on_at_4999_ms);
    run_test("close_delay_turns_off_at_5000_ms", close_delay_turns_off_at_5000_ms);
    run_test("close_delay_turns_off_after_5001_ms", close_delay_turns_off_after_5001_ms);
    run_test("reopening_cancels_pending_off", reopening_cancels_pending_off);
    run_test("closing_again_starts_a_fresh_delay", closing_again_starts_a_fresh_delay);
    run_test("holding_close_press_does_not_extend_delay",
             holding_close_press_does_not_extend_delay);
    run_test("close_delay_survives_clock_rollover", close_delay_survives_clock_rollover);
    run_test("deadline_and_reopen_same_sample_finishes_on",
             deadline_and_reopen_same_sample_finishes_on);
    run_test("raw_bounce_and_long_hold_open_only_once",
             raw_bounce_and_long_hold_open_only_once);
    run_test("raw_next_press_requires_a_stable_release",
             raw_next_press_requires_a_stable_release);
    run_test("raw_initially_held_opens_once_after_20_ms",
             raw_initially_held_opens_once_after_20_ms);
    printf("RESULT: %u/%u tests passed, %u checks, %u failed\n",
           passed_tests, total_tests, total_checks, failed_checks);
    return failed_checks == 0U ? 0 : 1;
}
