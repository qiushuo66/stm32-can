#include "display.h"
#include "board.h"
#include "lcd.h"

#include <stdio.h>
#include <string.h>

static char screen[12][31];
static uint16_t panel_id = 0x9341U;
static uint32_t errors;
static bool clock_ready = true;
static unsigned int draws, checks, failures, tests;
#define CHECK(x) do { ++checks; if (!(x)) { ++failures; printf("line %d: %s\n", __LINE__, #x); } } while (0)

uint16_t lcd_init(void)
{
    unsigned int i;
    for (i = 0U; i < 12U; ++i) {
        memset(screen[i], ' ', 30U); screen[i][30] = '\0';
    }
    return panel_id;
}
bool board_external_clock_ready(void) { return clock_ready; }
uint32_t can_bus_error_status(void) { return errors; }
void lcd_draw_char(uint16_t x, uint16_t y, char c, uint16_t fg, uint16_t bg)
{
    unsigned int row = (y - 8U) / 25U;
    unsigned int col = x / 8U;
    (void)fg; (void)bg;
    ++draws;
    if (x <= 232U && y >= 8U && y <= 304U && row < 12U && col < 30U) {
        screen[row][col] = c;
    } else {
        CHECK(false);
    }
}
static void paint(door_light_t *light, display_can_t *can, uint32_t time)
{
    unsigned int i;
    for (i = 0U; i < 400U; ++i) {
        unsigned int before = draws;
        display_poll(light, can, time);
        CHECK(draws - before <= 1U); /* RX service is never blocked by a full redraw. */
    }
}
static bool contains(const char *text)
{
    unsigned int i;
    for (i = 0U; i < 12U; ++i) if (strstr(screen[i], text) != NULL) return true;
    return false;
}

int main(void)
{
    door_light_t light;
    display_can_t can = {CAN_BUS_READY, 0U, 0U, 0U, 0U, 0U, 0U};
    ++tests; door_light_init(&light); CHECK(display_init() == 0x9341U);
    paint(&light, &can, 0U);
    CHECK(contains("ILI9341")); CHECK(contains("DOOR: CLOSED"));
    CHECK(contains("MODE: AUTO")); CHECK(contains("LAMP: OFF"));
    CHECK(contains("READY 125k")); CHECK(contains("KEY0: DOOR"));
    ++tests; door_light_set_door(&light, true, 100U); paint(&light, &can, 100U);
    CHECK(contains("DOOR: OPEN")); CHECK(contains("LAMP: ON"));
    door_light_set_door(&light, false, 1000U); paint(&light, &can, 1100U);
    CHECK(contains("OFF DELAY: 4.9 s")); CHECK(contains("LAMP: ON"));
    door_light_tick(&light, 6000U); paint(&light, &can, 6000U);
    CHECK(contains("LAMP: OFF")); CHECK(contains("OFF DELAY: 0.0 s"));
    ++tests; door_light_set_mode(&light, DOOR_LIGHT_MODE_FORCE_ON, 6100U);
    paint(&light, &can, 6100U); CHECK(contains("MODE: FORCE ON")); CHECK(contains("LAMP: ON"));
    ++tests; can.rx_count = 12U; can.tx_count = 34U; can.rx_id = 0x200U;
    can.rx_dlc = 1U; can.rx_first = 4U; can.tx_faults = 2U;
    paint(&light, &can, 6200U);
    CHECK(contains("RX:12 TX:34")); CHECK(contains("LAST:200 DLC:1 DATA:04"));
    /* Ten decimal digits plus all eight ESR digits must fit a 30-column row. */
    can.tx_faults = UINT32_MAX;
    errors = 4U; paint(&light, &can, 6300U); CHECK(contains("CAN: BUS OFF"));
    CHECK(contains("TXFAIL:4294967295 ESR:00000004"));
    ++tests; panel_id = 0xFFFFU; clock_ready = false;
    CHECK(display_init() == 0xFFFFU); paint(&light, &can, 6400U);
    CHECK(contains("CHECK PANEL")); CHECK(contains("CLOCK FAIL / DISABLED"));
    ++tests; panel_id = 0x9341U; clock_ready = true; errors = 0U;
    (void)display_init(); door_light_init(&light);
    door_light_set_door(&light, true, UINT32_C(0xFFFFFE00));
    door_light_set_door(&light, false, UINT32_C(0xFFFFFF00));
    paint(&light, &can, UINT32_C(0xF4));
    CHECK(contains("OFF DELAY: 4.5 s"));
    printf("F407 display: %u tests, %u checks, %u failures\n", tests, checks, failures);
    return failures == 0U ? 0 : 1;
}
