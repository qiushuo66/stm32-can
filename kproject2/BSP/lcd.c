#include "lcd.h"
#include "board.h"
#include "font_ascii.h"
#include "lcd_init_data.h"

#include <stddef.h>

#define REG32(a) (*(volatile uint32_t *)(a))
#define LCD_CMD (*(volatile uint16_t *)UINT32_C(0x6C00007E))
#define LCD_DATA (*(volatile uint16_t *)UINT32_C(0x6C000080))

static void gpio_af(uint32_t base, uint32_t pins)
{
    unsigned int pin;
    for (pin = 0U; pin < 16U; ++pin) {
        uint32_t shift = pin * 2U;
        uint32_t afr = base + (pin < 8U ? UINT32_C(0x20) : UINT32_C(0x24));
        uint32_t afshift = (pin % 8U) * 4U;
        if ((pins & (UINT32_C(1) << pin)) == 0U) {
            continue;
        }
        REG32(base + 4U) &= ~(UINT32_C(1) << pin);
        REG32(base + 8U) = (REG32(base + 8U) & ~(UINT32_C(3) << shift)) |
                          (UINT32_C(3) << shift);
        REG32(base + 12U) = (REG32(base + 12U) & ~(UINT32_C(3) << shift)) |
                           (UINT32_C(1) << shift);
        REG32(afr) = (REG32(afr) & ~(UINT32_C(0xF) << afshift)) |
                     (UINT32_C(12) << afshift);
        REG32(base) = (REG32(base) & ~(UINT32_C(3) << shift)) |
                      (UINT32_C(2) << shift);
    }
}

static void bus_init(void)
{
    REG32(UINT32_C(0x40023830)) |= UINT32_C(0x7A); /* GPIO B,D,E,F,G. */
    (void)REG32(UINT32_C(0x40023830));
    /* Keep PE3/4 keys and PF9/10 LEDs intact. */
    gpio_af(UINT32_C(0x40020C00), UINT32_C(0xC733));
    gpio_af(UINT32_C(0x40021000), UINT32_C(0xFF80));
    gpio_af(UINT32_C(0x40021400), UINT32_C(1) << 12);
    gpio_af(UINT32_C(0x40021800), UINT32_C(1) << 12);
    /* PB15 backlight off until the panel is initialized. */
    REG32(UINT32_C(0x40020418)) = UINT32_C(1) << 31;
    REG32(UINT32_C(0x40020404)) &= ~(UINT32_C(1) << 15);
    REG32(UINT32_C(0x4002040C)) &= ~(UINT32_C(3) << 30);
    REG32(UINT32_C(0x40020400)) =
        (REG32(UINT32_C(0x40020400)) & ~(UINT32_C(3) << 30)) |
        (UINT32_C(1) << 30);
    REG32(UINT32_C(0x40023838)) |= UINT32_C(1); /* FSMC on AHB3. */
    (void)REG32(UINT32_C(0x40023838));
    REG32(UINT32_C(0xA0000018)) = UINT32_C(0x5010); /* NE4 disabled. */
    REG32(UINT32_C(0xA000001C)) = UINT32_C(0x600F); /* Conservative read. */
    REG32(UINT32_C(0xA000011C)) = UINT32_C(0x100F); /* Conservative write. */
    REG32(UINT32_C(0xA0000018)) |= UINT32_C(1);
}

static void window(uint16_t x, uint16_t y, uint16_t width, uint16_t height)
{
    uint16_t end_x = (uint16_t)(x + width - 1U);
    uint16_t end_y = (uint16_t)(y + height - 1U);
    LCD_CMD = 0x2AU;
    LCD_DATA = (uint16_t)(x >> 8); LCD_DATA = x & 0xFFU;
    LCD_DATA = (uint16_t)(end_x >> 8); LCD_DATA = end_x & 0xFFU;
    LCD_CMD = 0x2BU;
    LCD_DATA = (uint16_t)(y >> 8); LCD_DATA = y & 0xFFU;
    LCD_DATA = (uint16_t)(end_y >> 8); LCD_DATA = end_y & 0xFFU;
    LCD_CMD = 0x2CU;
}

uint16_t lcd_init(void)
{
    uint16_t id, high, low;
    uint32_t pixel;
    size_t i;
    bus_init();
    board_startup_delay_ms(50U);
    LCD_CMD = 0x01U;
    board_startup_delay_ms(10U);
    LCD_CMD = 0xD3U;
    high = LCD_DATA; low = LCD_DATA; /* Dummy and manufacturer prefix. */
    (void)high; (void)low;
    high = LCD_DATA; low = LCD_DATA;
    id = (uint16_t)(((high & 0xFFU) << 8) | (low & 0xFFU));
    /* The user identified ILI9341. Report the read ID without faking success. */
    for (i = 0U; i < sizeof(lcd_init_commands) / sizeof(lcd_init_commands[0]); ++i) {
        unsigned int j;
        LCD_CMD = lcd_init_commands[i].command;
        for (j = 0U; j < lcd_init_commands[i].length; ++j) {
            LCD_DATA = lcd_init_commands[i].data[j];
        }
    }
    LCD_CMD = 0x11U;
    board_startup_delay_ms(120U);
    LCD_CMD = 0x29U;
    window(0U, 0U, 240U, 320U);
    for (pixel = 0U; pixel < UINT32_C(76800); ++pixel) {
        LCD_DATA = 0U;
    }
    REG32(UINT32_C(0x40020418)) = UINT32_C(1) << 15;
    return id;
}

void lcd_draw_char(uint16_t x, uint16_t y, char c, uint16_t foreground,
                   uint16_t background)
{
    unsigned int row, col;
    const unsigned char *glyph;
    if (x > 232U || y > 304U) {
        return;
    }
    if (c < ' ' || c > '~') {
        c = '?';
    }
    glyph = ascii_1608[(unsigned int)(c - ' ')];
    window(x, y, 8U, 16U);
    for (row = 0U; row < 16U; ++row) {
        for (col = 0U; col < 8U; ++col) {
            uint8_t bits = glyph[col * 2U + row / 8U];
            LCD_DATA = (bits & (UINT32_C(0x80) >> (row % 8U))) != 0U ?
                       foreground : background;
        }
    }
}
