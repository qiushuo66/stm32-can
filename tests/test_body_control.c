#include "body_control.h"

#include <stdio.h>

static unsigned int checks;

/* Unlike assert(), these checks remain enabled even if NDEBUG is defined. */
#define CHECK(expression) do { \
    ++checks; \
    if (!(expression)) { \
        printf("  FAIL line %d: %s\n", __LINE__, #expression); \
        return false; \
    } \
} while (0)

static void start_delay(body_control_t *c)
{
    body_control_init(c);
    body_control_set_door(c, true, 100);
    body_control_set_door(c, false, 1000);
}

static bool default_state(void)
{
    body_control_t c;
    body_control_init(&c);
    CHECK(c.mode == BODY_MODE_AUTO);
    CHECK(!c.door_open);
    CHECK(!c.lamp_on);
    CHECK(!c.delay_active);
    return true;
}

static bool k1_toggles_door(void)
{
    body_control_t c;
    body_control_init(&c);
    body_control_toggle_door(&c, 100);
    CHECK(c.door_open && c.lamp_on);
    body_control_toggle_door(&c, 200);
    CHECK(!c.door_open && c.lamp_on && c.delay_active);
    body_control_tick(&c, 3200);
    CHECK(!c.lamp_on);
    return true;
}

static bool k2_cycles_modes(void)
{
    body_control_t c;
    body_control_init(&c);
    body_control_next_mode(&c, 100);
    CHECK(c.mode == BODY_MODE_FORCE_ON && c.lamp_on);
    body_control_next_mode(&c, 200);
    CHECK(c.mode == BODY_MODE_FORCE_OFF && !c.lamp_on);
    body_control_next_mode(&c, 300);
    CHECK(c.mode == BODY_MODE_AUTO && !c.lamp_on);
    return true;
}

static bool opening_lights_immediately(void)
{
    body_control_t c;
    body_control_init(&c);
    body_control_set_door(&c, true, 500);
    CHECK(c.door_open && c.lamp_on && !c.delay_active);
    body_control_tick(&c, 100000);
    CHECK(c.lamp_on);
    return true;
}

static bool closing_starts_delay(void)
{
    body_control_t c;
    start_delay(&c);
    CHECK(!c.door_open && c.lamp_on && c.delay_active);
    body_control_tick(&c, 1001);
    CHECK(c.lamp_on);
    return true;
}

static bool before_deadline_2999(void)
{
    body_control_t c;
    start_delay(&c);
    body_control_tick(&c, 3999);
    CHECK(c.lamp_on && c.delay_active);
    return true;
}

static bool at_deadline_3000(void)
{
    body_control_t c;
    start_delay(&c);
    body_control_tick(&c, 4000);
    CHECK(!c.lamp_on && !c.delay_active);
    return true;
}

static bool after_deadline_3001(void)
{
    body_control_t c;
    start_delay(&c);
    body_control_tick(&c, 4001);
    CHECK(!c.lamp_on && !c.delay_active);
    return true;
}

static bool reopening_cancels_delay(void)
{
    body_control_t c;
    start_delay(&c);
    body_control_set_door(&c, true, 2500);
    CHECK(c.lamp_on && !c.delay_active);
    body_control_tick(&c, 5000);
    CHECK(c.door_open && c.lamp_on);
    return true;
}

static bool pending_to_force_on(void)
{
    body_control_t c;
    start_delay(&c);
    body_control_next_mode(&c, 2000);
    CHECK(c.mode == BODY_MODE_FORCE_ON && c.lamp_on && !c.delay_active);
    body_control_tick(&c, 5000);
    CHECK(c.lamp_on);
    return true;
}

static bool pending_to_force_off(void)
{
    body_control_t c;
    start_delay(&c);
    body_control_next_mode(&c, 2000);
    body_control_next_mode(&c, 2500);
    CHECK(c.mode == BODY_MODE_FORCE_OFF && !c.lamp_on && !c.delay_active);
    body_control_tick(&c, 9000);
    CHECK(!c.lamp_on);
    return true;
}

static bool forced_modes_track_door(void)
{
    body_control_t c;
    body_control_init(&c);
    body_control_next_mode(&c, 10);
    body_control_set_door(&c, true, 20);
    CHECK(c.door_open && c.lamp_on && !c.delay_active);
    body_control_set_door(&c, false, 30);
    CHECK(!c.door_open && c.lamp_on && !c.delay_active);
    body_control_tick(&c, 5000);
    CHECK(c.lamp_on);
    body_control_next_mode(&c, 6000);
    body_control_set_door(&c, true, 6010);
    CHECK(c.door_open && !c.lamp_on && !c.delay_active);
    body_control_set_door(&c, false, 6020);
    CHECK(!c.door_open && !c.lamp_on && !c.delay_active);
    return true;
}

static bool return_auto_open(void)
{
    body_control_t c;
    body_control_init(&c);
    body_control_next_mode(&c, 10);
    body_control_next_mode(&c, 20);
    body_control_set_door(&c, true, 30);
    body_control_next_mode(&c, 40);
    CHECK(c.mode == BODY_MODE_AUTO && c.door_open && c.lamp_on);
    CHECK(!c.delay_active);
    return true;
}

static bool return_auto_closed(void)
{
    body_control_t c;
    start_delay(&c);
    body_control_next_mode(&c, 2000);
    body_control_set_door(&c, true, 2100);
    body_control_set_door(&c, false, 2200);
    body_control_next_mode(&c, 2300);
    body_control_next_mode(&c, 2400);
    CHECK(c.mode == BODY_MODE_AUTO && !c.door_open && !c.lamp_on);
    CHECK(!c.delay_active);
    body_control_tick(&c, 5000);
    CHECK(!c.lamp_on);
    return true;
}

static bool repeated_close_keeps_deadline(void)
{
    body_control_t c;
    start_delay(&c);
    body_control_set_door(&c, false, 2000);
    body_control_set_door(&c, false, 3999);
    CHECK(c.lamp_on);
    /* A repeated close at the deadline must also service elapsed time. */
    body_control_set_door(&c, false, 4000);
    CHECK(!c.lamp_on && !c.delay_active);
    body_control_set_door(&c, false, 5000);
    CHECK(!c.lamp_on && !c.delay_active);
    return true;
}

static bool initially_closed_does_not_delay(void)
{
    body_control_t c;
    body_control_init(&c);
    body_control_set_door(&c, false, 1000);
    CHECK(!c.lamp_on && !c.delay_active);
    body_control_set_door(&c, false, 4000);
    CHECK(!c.lamp_on && !c.delay_active);
    return true;
}

static bool clock_wraparound(void)
{
    body_control_t c;
    body_control_init(&c);
    body_control_set_door(&c, true, UINT32_MAX - UINT32_C(2000));
    body_control_set_door(&c, false, UINT32_MAX - UINT32_C(1000));
    body_control_tick(&c, UINT32_C(1998));
    CHECK(c.lamp_on && c.delay_active);
    body_control_tick(&c, UINT32_C(1999));
    CHECK(!c.lamp_on && !c.delay_active);
    return true;
}

static bool late_poll_expires_delay(void)
{
    body_control_t c;
    start_delay(&c);
    body_control_tick(&c, 100000);
    CHECK(!c.lamp_on && !c.delay_active);
    return true;
}

static bool reclose_starts_new_delay(void)
{
    body_control_t c;
    start_delay(&c);
    body_control_set_door(&c, true, 2000);
    body_control_set_door(&c, false, 3000);
    body_control_tick(&c, 4000);
    CHECK(c.lamp_on);
    body_control_tick(&c, 5999);
    CHECK(c.lamp_on);
    body_control_tick(&c, 6000);
    CHECK(!c.lamp_on);
    return true;
}

static bool instances_are_independent(void)
{
    body_control_t a;
    body_control_t b;
    start_delay(&a);
    body_control_init(&b);
    body_control_next_mode(&b, 2000);
    body_control_tick(&a, 4000);
    CHECK(!a.lamp_on && a.mode == BODY_MODE_AUTO);
    CHECK(b.lamp_on && b.mode == BODY_MODE_FORCE_ON);
    body_control_init(&a);
    CHECK(!a.lamp_on && !a.door_open && !a.delay_active);
    CHECK(b.lamp_on);
    return true;
}

typedef struct {
    const char *id;
    const char *name;
    bool (*run)(void);
} test_case_t;

int main(void)
{
    static const test_case_t tests[] = {
        {"TC-001", "default_state", default_state},
        {"TC-002", "k1_toggles_door", k1_toggles_door},
        {"TC-003", "k2_cycles_modes", k2_cycles_modes},
        {"TC-004", "opening_lights_immediately", opening_lights_immediately},
        {"TC-005", "closing_starts_delay", closing_starts_delay},
        {"TC-006", "before_deadline_2999", before_deadline_2999},
        {"TC-007", "at_deadline_3000", at_deadline_3000},
        {"TC-008", "after_deadline_3001", after_deadline_3001},
        {"TC-009", "reopening_cancels_delay", reopening_cancels_delay},
        {"TC-010", "pending_to_force_on", pending_to_force_on},
        {"TC-011", "pending_to_force_off", pending_to_force_off},
        {"TC-012", "forced_modes_track_door", forced_modes_track_door},
        {"TC-013", "return_auto_open", return_auto_open},
        {"TC-014", "return_auto_closed", return_auto_closed},
        {"TC-015", "repeated_close_keeps_deadline", repeated_close_keeps_deadline},
        {"TC-016", "initially_closed_does_not_delay", initially_closed_does_not_delay},
        {"TC-017", "clock_wraparound", clock_wraparound},
        {"TC-018", "late_poll_expires_delay", late_poll_expires_delay},
        {"TC-019", "reclose_starts_new_delay", reclose_starts_new_delay},
        {"TC-020", "instances_are_independent", instances_are_independent}
    };
    unsigned int failed = 0;
    size_t i;
    const size_t total = sizeof(tests) / sizeof(tests[0]);

    for (i = 0; i < total; ++i) {
        bool passed = tests[i].run();
        printf("[%s] %s %s\n", passed ? "PASS" : "FAIL",
               tests[i].id, tests[i].name);
        if (!passed) {
            ++failed;
        }
    }
    printf("RESULT: %lu/%lu tests passed, %u checks, %u failed\n",
           (unsigned long)(total - failed), (unsigned long)total, checks, failed);
    return failed == 0 ? 0 : 1;
}
