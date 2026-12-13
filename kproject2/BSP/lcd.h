#ifndef LCD_H
#define LCD_H
#include <stdint.h>

/* KF56-12 ILI9341, FSMC NE4 + A6, 16-bit bus, 240 x 320 portrait. */
uint16_t lcd_init(void);
void lcd_draw_char(uint16_t x, uint16_t y, char c, uint16_t foreground,
                   uint16_t background);

#endif
