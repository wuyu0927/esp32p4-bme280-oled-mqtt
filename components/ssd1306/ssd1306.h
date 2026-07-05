#ifndef SSD1306_H
#define SSD1306_H

#include <stdint.h>
#include "driver/i2c_master.h"
#include "esp_err.h"

#define SSD1306_WIDTH   128
#define SSD1306_HEIGHT  64

esp_err_t ssd1306_init(i2c_master_bus_handle_t bus, uint8_t addr);
void ssd1306_clear(void);
void ssd1306_draw_char(int x, int y, char c);
void ssd1306_draw_string(int x, int y, const char *str);
void ssd1306_refresh(void);
void ssd1306_draw_hline(int x, int y, int len);
void ssd1306_draw_vline(int x, int y, int len);
void ssd1306_draw_rect(int x, int y, int w, int h);

#endif