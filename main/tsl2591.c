#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/i2c.h"
#include "esp_log.h"
#include "sensor_data.h"

#define I2C_MASTER_SCL_IO 8
#define I2C_MASTER_SDA_IO 9
#define I2C_MASTER_NUM I2C_NUM_0

#define TSL2591_ADDR 0x29
#define TSL2591_CMD_BIT 0x80      // Command select bit (Bit 7)
#define TSL2591_CMD_AUTO_INC 0xA0 // Command select bit + Auto-increment (Bit 7 | Bit 5)

// Registers
#define TSL2591_REG_ENABLE 0x00
#define TSL2591_REG_CONTROL 0x01
#define TSL2591_REG_ID 0x12
#define TSL2591_REG_C0DATAL 0x14
#define TSL2591_REG_C1DATAL 0x16

// Enable Bits
#define TSL2591_ENABLE_POWEROFF 0x00
#define TSL2591_ENABLE_POWERON 0x01
#define TSL2591_ENABLE_AEN 0x02

// Default Control (Medium Gain 25x, 100ms integration)
#define TSL2591_GAIN_MED 0x10    // 25x gain
#define TSL2591_INTEG_100MS 0x00 // 100ms

static const char *TAG = "TSL2591";

static esp_err_t tsl2591_write_reg(uint8_t reg, uint8_t value)
{
    uint8_t write_buf[2] = {TSL2591_CMD_BIT | reg, value};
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

    // Use combined write_read to avoid sending I2C STOP between register select and read
    esp_err_t err = i2c_master_write_read_device(I2C_MASTER_NUM, TSL2591_ADDR, &cmd_reg, 1, data, 2, pdMS_TO_TICKS(100));
    if (err == ESP_OK)
    {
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
    tsl2591_write_reg(TSL2591_REG_ENABLE, TSL2591_ENABLE_POWERON);
    vTaskDelay(pdMS_TO_TICKS(20));

    tsl2591_write_reg(TSL2591_REG_CONTROL, TSL2591_GAIN_MED | TSL2591_INTEG_100MS);
    vTaskDelay(pdMS_TO_TICKS(20));

    tsl2591_write_reg(TSL2591_REG_ENABLE, TSL2591_ENABLE_POWERON | TSL2591_ENABLE_AEN);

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
            if (!queue_push(&g_sensor_queue, &g_sensor_data))
            {
                ESP_LOGW(TAG, "Queue full: TSL2591 data dropped");
            }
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