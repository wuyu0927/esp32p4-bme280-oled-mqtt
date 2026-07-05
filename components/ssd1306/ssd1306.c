#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "ssd1306.h"
#include "font8x8_basic.h"
#include <string.h>
#include "driver/i2c_master.h"
#include "esp_log.h"

static i2c_master_dev_handle_t oled_dev;
static const char *TAG = "SSD1306";
static uint8_t buffer[SSD1306_WIDTH * SSD1306_HEIGHT / 8];

static esp_err_t write_cmd(uint8_t cmd)
{
    uint8_t buf[2] = {0x00, cmd};
    return i2c_master_transmit(oled_dev, buf, sizeof(buf), -1);
}

static esp_err_t write_data(uint8_t *data, size_t len)
{
    uint8_t tmp[len + 1];
    tmp[0] = 0x40;
    memcpy(&tmp[1], data, len);
    return i2c_master_transmit(oled_dev, tmp, len + 1, -1);
}

esp_err_t ssd1306_init(i2c_master_bus_handle_t bus, uint8_t addr)
{
    i2c_device_config_t dev_cfg = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7,
        .device_address = addr,
        .scl_speed_hz = 400000,
    };
    
    i2c_master_bus_add_device(bus, &dev_cfg, &oled_dev);
    vTaskDelay(pdMS_TO_TICKS(100));

    write_cmd(0xAE); // Display OFF
    write_cmd(0xD5); write_cmd(0x80); // Clock
    write_cmd(0xA8); write_cmd(0x3F); // 64 MUX
    write_cmd(0xD3); write_cmd(0x00); // Offset
    write_cmd(0x40); // Start Line
    write_cmd(0x8D); write_cmd(0x14); // Charge Pump ON
    write_cmd(0x20); write_cmd(0x00); // Horizontal Addressing
    
    // ===== 关键修改：同时翻转 Segment Remap 和 COM Scan =====
    write_cmd(0xA1); // Segment Remap (0xA0=翻转, 0xA1=正常)
    write_cmd(0xC0); // COM Scan (0xC0=翻转, 0xC8=正常)
    
    write_cmd(0xDA); write_cmd(0x12); // COM Pins
    write_cmd(0x81); write_cmd(0xCF); // Contrast
    write_cmd(0xD9); write_cmd(0xF1); // Pre-charge
    write_cmd(0xDB); write_cmd(0x40); // VCOMH
    write_cmd(0xA4); // Resume to RAM
    write_cmd(0xA6); // Normal display
    write_cmd(0xAF); // Display ON

    memset(buffer, 0, sizeof(buffer));
    ssd1306_refresh();
    ESP_LOGI(TAG, "SSD1306 init done");
    return ESP_OK;
}

void ssd1306_clear(void)
{
    memset(buffer, 0, sizeof(buffer));
}

static void set_pixel(int x, int y)
{
    if (x < 0 || x >= SSD1306_WIDTH || y < 0 || y >= SSD1306_HEIGHT)
        return;

    buffer[x + (y / 8) * SSD1306_WIDTH] |= (1 << (y % 8));
}

// ===== 关键修改：去掉镜像，恢复正常渲染 =====
void ssd1306_draw_char(int x, int y, char c)
{
    if (c < 32 || c > 127) c = '?';

    const uint8_t *bitmap = font8x8_basic[(uint8_t)(c - 32)];

    for (int row = 0; row < 8; row++) {
        uint8_t line = bitmap[row];
        for (int col = 0; col < 8; col++) {
            if (line & (1 << col)) {
                set_pixel(x + col, y + row);  // 恢复正常：col→右, row→下
            }
        }
    }
}

void ssd1306_draw_string(int x, int y, const char *str)
{
    while (*str) {
        ssd1306_draw_char(x, y, *str++);
        x += 8;
        if (x + 8 > SSD1306_WIDTH) break;
    }
}

void ssd1306_refresh(void)
{
    write_cmd(0x21);
    write_cmd(0);
    write_cmd(SSD1306_WIDTH - 1);
    write_cmd(0x22);
    write_cmd(0);
    write_cmd(7);

    for (int i = 0; i < sizeof(buffer); i += 128) {
        int len = (sizeof(buffer) - i < 128) ? (sizeof(buffer) - i) : 128;
        write_data(&buffer[i], len);
    }
}

void ssd1306_draw_hline(int x, int y, int len)
{
    for (int i = 0; i < len && (x + i) < SSD1306_WIDTH; i++)
        set_pixel(x + i, y);
}

void ssd1306_draw_vline(int x, int y, int len)
{
    for (int i = 0; i < len && (y + i) < SSD1306_HEIGHT; i++)
        set_pixel(x, y + i);
}

void ssd1306_draw_rect(int x, int y, int w, int h)
{
    for (int i = x; i <= x + w && i < SSD1306_WIDTH; i++) {
        set_pixel(i, y);
        set_pixel(i, y + h);
    }
    for (int j = y; j <= y + h && j < SSD1306_HEIGHT; j++) {
        set_pixel(x, j);
        set_pixel(x + w, j);
    }
}