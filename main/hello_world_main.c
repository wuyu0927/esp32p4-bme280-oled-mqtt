#include <stdio.h>
#include <string.h>
#include "ssd1306.h"

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "driver/i2c_master.h"
#include "esp_log.h"
#include "esp_rom_sys.h"

#include "bme280.h"


#define TAG "BME280"

#define I2C_PORT   0
#define SDA_PIN    8
#define SCL_PIN    7
#define BME280_ADDR 0x76
#define SSD1306_I2C_ADDR    0x3C    // 如果你的OLED地址是0x3D，就改成0x3D

static i2c_master_dev_handle_t bme_dev;

/*************************************************
 * Bosch Driver需要的三个函数
 *************************************************/

BME280_INTF_RET_TYPE user_i2c_read(
    uint8_t reg_addr,
    uint8_t *reg_data,
    uint32_t len,
    void *intf_ptr)
{
    return i2c_master_transmit_receive(
        bme_dev,
        &reg_addr,
        1,
        reg_data,
        len,
        -1
    );
}

BME280_INTF_RET_TYPE user_i2c_write(
    uint8_t reg_addr,
    const uint8_t *reg_data,
    uint32_t len,
    void *intf_ptr)
{
    if (len > 31)
    {
        return -1;
    }

    uint8_t buffer[32];

    buffer[0] = reg_addr;

    memcpy(&buffer[1], reg_data, len);

    return i2c_master_transmit(
        bme_dev,
        buffer,
        len + 1,
        -1
    );
}

void user_delay_us(uint32_t period, void *intf_ptr)
{
    esp_rom_delay_us(period);
}

/*************************************************
 * app_main
 *************************************************/

void app_main(void)
{
    /*
     * 1. 初始化I2C总线
     */
    i2c_master_bus_handle_t bus;

    i2c_master_bus_config_t bus_cfg = {
        .i2c_port = I2C_PORT,
        .sda_io_num = SDA_PIN,
        .scl_io_num = SCL_PIN,
        .clk_source = I2C_CLK_SRC_DEFAULT,
        .glitch_ignore_cnt = 7,
    };

    ESP_ERROR_CHECK(
        i2c_new_master_bus(&bus_cfg, &bus)
    );
    /*
 * 1.5 初始化OLED（SSD1306）
 */
ESP_ERROR_CHECK(
   ssd1306_init(bus, SSD1306_I2C_ADDR)
);

ssd1306_clear();
ssd1306_refresh();

    /*
     * 2. 添加BME280设备
     */
    i2c_device_config_t dev_cfg = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7,
        .device_address = BME280_ADDR,
        .scl_speed_hz = 100000,
    };

    ESP_ERROR_CHECK(
        i2c_master_bus_add_device(
            bus,
            &dev_cfg,
            &bme_dev
        )
    );

    /*
     * 3. 初始化Bosch驱动
     */
    struct bme280_dev dev={0};

    dev.intf = BME280_I2C_INTF;
    dev.read = user_i2c_read;
    dev.write = user_i2c_write;
    dev.delay_us = user_delay_us;
    dev.intf_ptr = NULL;

    int8_t rslt;

rslt = bme280_init(&dev);

ESP_LOGI(TAG, "bme280_init return = %d", rslt);

if (rslt != BME280_OK)
{
    ESP_LOGE(TAG, "BME280 init failed! error = %d", rslt);
    return;
}

    ESP_LOGI(TAG, "Chip ID = 0x%02X", dev.chip_id);

    /*
     * 4. 配置采样参数
     */
    struct bme280_settings settings;

settings.osr_h = BME280_OVERSAMPLING_1X;
settings.osr_p = BME280_OVERSAMPLING_16X;
settings.osr_t = BME280_OVERSAMPLING_2X;
settings.filter = BME280_FILTER_COEFF_16;
settings.standby_time = BME280_STANDBY_TIME_500_MS;

bme280_set_sensor_settings(
    BME280_SEL_OSR_PRESS |
    BME280_SEL_OSR_TEMP |
    BME280_SEL_OSR_HUM |
    BME280_SEL_FILTER |
    BME280_SEL_STANDBY,
    &settings,
    &dev
);

    bme280_set_sensor_mode(
        BME280_POWERMODE_NORMAL,
        &dev
    );

    /*
     * 5. 循环读取
     */
    struct bme280_data data;

   while (1)
{
    if (bme280_get_sensor_data(
            BME280_ALL,
            &data,
            &dev) == BME280_OK)
    {
        /*
         * 串口日志
         */
        ESP_LOGI(
            TAG,
            "Temp: %.2f C  Hum: %.2f %%  Press: %.2f hPa",
            data.temperature,
            data.humidity,
            data.pressure / 100.0
        );

        /*
         * 输出JSON给Python读取
         */
        printf(
            "{\"temp\":%.2f,\"hum\":%.2f,\"press\":%.2f}\n",
            data.temperature,
            data.humidity,
            data.pressure / 100.0
        );

        fflush(stdout);

        /*
         * OLED显示
         */
        char buf[32];
        ssd1306_clear();

        /* 上半部分左：TEMP */
        snprintf(buf, sizeof(buf), "TEMP");
        ssd1306_draw_string(4, 2, buf);
        snprintf(buf, sizeof(buf), "%.1fC", data.temperature);
        ssd1306_draw_string(4, 12, buf);

        /* 上半部分右：HUM */
        snprintf(buf, sizeof(buf), "HUM");
        ssd1306_draw_string(72, 2, buf);
        snprintf(buf, sizeof(buf), "%.1f%%", data.humidity);
        ssd1306_draw_string(72, 12, buf);

        /* 分隔线 */
        ssd1306_draw_hline(0, 22, 128);   // 横线
        ssd1306_draw_vline(64, 0, 22);    // 竖线

        /* 下半部分：PRESS */
        snprintf(buf, sizeof(buf), "PRESS");
        ssd1306_draw_string(4, 28, buf);
        snprintf(buf, sizeof(buf), "%.0f hPa", data.pressure / 100.0);
        ssd1306_draw_string(4, 40, buf);

        /* 外框 */
        ssd1306_draw_rect(0, 0, 127, 63);

        ssd1306_refresh();
    }

    vTaskDelay(pdMS_TO_TICKS(1000));
}
}