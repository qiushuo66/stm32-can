#include "button_debounce.h"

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

static void default_released(void)
{
    button_debounce_t button;
    button_debounce_init(&button, false, UINT32_C(0));
    CHECK(!button.stable);
    CHECK(!button_debounce_update(&button, false, UINT32_C(0)));
    CHECK(!button_debounce_update(&button, false, UINT32_C(100)));
}

static void press_boundary_19_20_ms(void)
{
    button_debounce_t button;
    button_debounce_init(&button, false, UINT32_C(0));
    CHECK(!button_debounce_update(&button, true, UINT32_C(100)));
    CHECK(!button_debounce_update(&button, true, UINT32_C(119)));
    CHECK(button_debounce_update(&button, true, UINT32_C(120)));
}

static void pressing_bounce_restarts_interval(void)
{
    button_debounce_t button;
    button_debounce_init(&button, false, UINT32_C(0));
    CHECK(!button_debounce_update(&button, true, UINT32_C(1)));
    CHECK(!button_debounce_update(&button, false, UINT32_C(5)));
    CHECK(!button_debounce_update(&button, true, UINT32_C(9)));
    CHECK(!button_debounce_update(&button, false, UINT32_C(12)));
    CHECK(!button_debounce_update(&button, true, UINT32_C(15)));
    CHECK(!button_debounce_update(&button, true, UINT32_C(34)));
    CHECK(button_debounce_update(&button, true, UINT32_C(35)));
}

static void releasing_bounce_restarts_interval(void)
{
    button_debounce_t button;
    button_debounce_init(&button, true, UINT32_C(0));
    CHECK(button_debounce_update(&button, true, UINT32_C(20)));
    CHECK(button_debounce_update(&button, false, UINT32_C(100)));
    CHECK(button_debounce_update(&button, true, UINT32_C(107)));
    CHECK(button_debounce_update(&button, false, UINT32_C(110)));
    CHECK(button_debounce_update(&button, false, UINT32_C(129)));
    CHECK(!button_debounce_update(&button, false, UINT32_C(130)));
}

static void long_hold_keeps_pressed(void)
{
    button_debounce_t button;
    button_debounce_init(&button, false, UINT32_C(0));
    CHECK(!button_debounce_update(&button, true, UINT32_C(10)));
    CHECK(button_debounce_update(&button, true, UINT32_C(30)));
    CHECK(button_debounce_update(&button, true, UINT32_C(31)));
    CHECK(button_debounce_update(&button, true, UINT32_C(10000)));
}

static void initially_held_requires_debounce(void)
{
    button_debounce_t button;
    button_debounce_init(&button, true, UINT32_C(42));
    CHECK(!button.stable);
    CHECK(!button_debounce_update(&button, true, UINT32_C(42)));
    CHECK(!button_debounce_update(&button, true, UINT32_C(61)));
    CHECK(button_debounce_update(&button, true, UINT32_C(62)));
}

static void press_across_clock_rollover(void)
{
    button_debounce_t button;
    button_debounce_init(&button, false, UINT32_MAX - UINT32_C(30));
    CHECK(!button_debounce_update(&button, true,
                                   UINT32_MAX - UINT32_C(9)));
    CHECK(!button_debounce_update(&button, true, UINT32_C(9)));
    CHECK(button_debounce_update(&button, true, UINT32_C(10)));
}

static void release_across_clock_rollover(void)
{
    button_debounce_t button;
    button_debounce_init(&button, true, UINT32_MAX - UINT32_C(40));
    CHECK(button_debounce_update(&button, true,
                                  UINT32_MAX - UINT32_C(20)));
    CHECK(button_debounce_update(&button, false,
                                  UINT32_MAX - UINT32_C(9)));
    CHECK(button_debounce_update(&button, false, UINT32_C(9)));
    CHECK(!button_debounce_update(&button, false, UINT32_C(10)));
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
    run_test("default_released", default_released);
    run_test("press_boundary_19_20_ms", press_boundary_19_20_ms);
    run_test("pressing_bounce_restarts_interval",
             pressing_bounce_restarts_interval);
    run_test("releasing_bounce_restarts_interval",
             releasing_bounce_restarts_interval);
    run_test("long_hold_keeps_pressed", long_hold_keeps_pressed);
    run_test("initially_held_requires_debounce", initially_held_requires_debounce);
    run_test("press_across_clock_rollover", press_across_clock_rollover);
    run_test("release_across_clock_rollover", release_across_clock_rollover);
    printf("RESULT: %u/%u tests passed, %u checks, %u failed\n",
           passed_tests, total_tests, total_checks, failed_checks);
    return failed_checks == 0U ? 0 : 1;
}
