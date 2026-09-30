#include "i2c.h"
#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/i2c.h"
#include "esp_log.h"
#include "sensor_data.h"

#define I2C_MASTER_SCL_IO   8
#define I2C_MASTER_SDA_IO   9
#define I2C_MASTER_NUM      I2C_NUM_0

#define TSL2591_ADDR            0x29
#define TSL2591_CMD_BIT         0x80  // Command select bit (Bit 7)
#define TSL2591_CMD_AUTO_INC    0xA0  // Command select bit + Auto-increment (Bit 7 | Bit 5)

// Registers
#define TSL2591_REG_ENABLE      0x00
#define TSL2591_REG_CONTROL     0x01
#define TSL2591_REG_ID          0x12
#define TSL2591_REG_C0DATAL     0x14
#define TSL2591_REG_C1DATAL     0x16

// Enable Bits
#define TSL2591_ENABLE_POWEROFF 0x00
#define TSL2591_ENABLE_POWERON  0x01
#define TSL2591_ENABLE_AEN      0x02

// Default Control (Medium Gain 25x, 100ms integration)
#define TSL2591_GAIN_MED        0x10  // 25x gain
#define TSL2591_INTEG_100MS     0x00  // 100ms

static const char *TAG = "TSL2591";

void init_i2c(void)
{
    i2c_config_t i2c_cfg = {
        .mode = I2C_MODE_MASTER,
        .scl_io_num = I2C_MASTER_SCL_IO,
        .sda_io_num = I2C_MASTER_SDA_IO,
        .scl_pullup_en = GPIO_PULLUP_ENABLE,
        .sda_pullup_en = GPIO_PULLUP_ENABLE,
        .master.clk_speed = 100000,
    };
    ESP_ERROR_CHECK(i2c_param_config(I2C_MASTER_NUM, &i2c_cfg));
    ESP_ERROR_CHECK(i2c_driver_install(I2C_MASTER_NUM, I2C_MODE_MASTER, 0, 0, 0));
}

static esp_err_t tsl2591_write_reg(uint8_t reg, uint8_t value)
{
    uint8_t write_buf[2] = { TSL2591_CMD_BIT | reg, value };
    return i2c_master_write_to_device(I2C_MASTER_NUM, TSL2591_ADDR, write_buf, sizeof(write_buf), pdMS_TO_TICKS(100));
}

static esp_err_t tsl2591_read_reg(uint8_t reg, uint8_t *val)
{
    uint8_t cmd_reg = TSL2591_CMD_BIT | reg;
    return i2c_master_write_read_device(I2C_MASTER_NUM, TSL2591_ADDR, &cmd_reg, 1, val, 1, pdMS_TO_TICKS(100));
}

static esp_err_t tsl2591_read_uint16(uint8_t reg, uint16_t *val)
{
    uint8_t cmd_reg = TSL2591_CMD_AUTO_INC | reg;
    uint8_t data[2] = {0, 0};

    esp_err_t err = i2c_master_write_to_device(I2C_MASTER_NUM, TSL2591_ADDR, &cmd_reg, 1, pdMS_TO_TICKS(100));
    if (err != ESP_OK) return err;

    err = i2c_master_read_from_device(I2C_MASTER_NUM, TSL2591_ADDR, data, 2, pdMS_TO_TICKS(100));
    if (err == ESP_OK) {
        *val = (uint16_t)((data[1] << 8) | data[0]);
    }
    return err;
}

void tsl2591_task(void *pvParameters)
{
    uint8_t device_id = 0;
    
    // 1. Check ID Register to verify I2C communication
    tsl2591_read_reg(TSL2591_REG_ID, &device_id);
    ESP_LOGI(TAG, "TSL2591 ID Register: 0x%02X (Expected: 0x50)", device_id);

    // 2. Step-by-Step Initialization Sequence
    // Step A: Power ON
    tsl2591_write_reg(TSL2591_REG_ENABLE, TSL2591_ENABLE_POWERON);
    vTaskDelay(pdMS_TO_TICKS(20));

    // Step B: Set Gain and Integration Time (25x Gain, 100ms)
    tsl2591_write_reg(TSL2591_REG_CONTROL, TSL2591_GAIN_MED | TSL2591_INTEG_100MS);
    vTaskDelay(pdMS_TO_TICKS(20));

    // Step C: Enable ADC
    tsl2591_write_reg(TSL2591_REG_ENABLE, TSL2591_ENABLE_POWERON | TSL2591_ENABLE_AEN);

    // Step D: Wait for initial 100ms integration cycle to finish
    vTaskDelay(pdMS_TO_TICKS(200));

    while (1)
    {
        uint16_t ch0 = 0;
        uint16_t ch1 = 0;

        esp_err_t err_c0 = tsl2591_read_uint16(TSL2591_REG_C0DATAL, &ch0);
        esp_err_t err_c1 = tsl2591_read_uint16(TSL2591_REG_C1DATAL, &ch1);

        if (err_c0 == ESP_OK && err_c1 == ESP_OK)
        {
            g_sensor_data.full_spectrum_ch0 = ch0;
            g_sensor_data.IR_only_ch1 = ch1;

            printf("TSL2591 -> Full Spectrum (Ch0): %u | IR Only (Ch1): %u\n", ch0, ch1);
        }
        else
        {
            ESP_LOGE(TAG, "Read failed - Ch0: %s | Ch1: %s", 
                     esp_err_to_name(err_c0), esp_err_to_name(err_c1));
        }

        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}

void sweep_i2c(void)
{
    printf("Scanning I2C bus...\n");
    for (uint8_t address = 1; address < 127; address++)
    {
        i2c_cmd_handle_t cmd = i2c_cmd_link_create();
        i2c_master_start(cmd);
        i2c_master_write_byte(cmd, (address << 1) | I2C_MASTER_WRITE, true);
        i2c_master_stop(cmd);

        esp_err_t ret = i2c_master_cmd_begin(I2C_MASTER_NUM, cmd, pdMS_TO_TICKS(50));
        i2c_cmd_link_delete(cmd);

        if (ret == ESP_OK)
        {
            printf("Found device at 0x%02X\n", address);
        }
    }
    printf("I2C scan complete.\n");
}