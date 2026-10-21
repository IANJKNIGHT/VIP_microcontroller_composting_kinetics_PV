#include "ina219.h"
#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/i2c.h"
#include "esp_log.h"
#include "sensor_data.h"

#define I2C_MASTER_SCL_IO 8
#define I2C_MASTER_SDA_IO 9
#define I2C_MASTER_NUM I2C_NUM_0
#define I2C_MASTER_FREQ_HZ 100000

#define INA219_ADDR 0x41
#define INA219_REG_CURRENT 0x04
#define INA219_REG_CALIBRATION 0x05

static const char *TAG = "INA219";

static esp_err_t ina219_write_register(uint8_t reg, uint16_t value)
{
    uint8_t write_buf[3] = {reg, (uint8_t)(value >> 8), (uint8_t)(value & 0xFF)};
    return i2c_master_write_to_device(I2C_MASTER_NUM, INA219_ADDR, write_buf, sizeof(write_buf), pdMS_TO_TICKS(1000));
}

static esp_err_t ina219_read_register(uint8_t reg, uint16_t *value)
{
    uint8_t data[2];
    esp_err_t err = i2c_master_write_read_device(I2C_MASTER_NUM, INA219_ADDR, &reg, 1, data, 2, pdMS_TO_TICKS(1000));
    if (err == ESP_OK)
    {
        *value = (uint16_t)((data[0] << 8) | data[1]);
    }
    return err;
}

void ina219_task(void *pvParameters)
{
    uint16_t cal_val = 4096;
    ina219_write_register(INA219_REG_CALIBRATION, cal_val);

    while (1)
    {
        uint16_t raw_current;
        if (ina219_read_register(INA219_REG_CURRENT, &raw_current) == ESP_OK)
        {
            int16_t signed_current = (int16_t)raw_current;
            float current_mA = signed_current * 0.1f;
            g_sensor_data.power = current_mA * 12;
            printf("INA219: Current = %.2f mA, Power = %.2f mW\n", current_mA, g_sensor_data.power);
            if (!queue_push(&g_sensor_queue, &g_sensor_data))
            {
                ESP_LOGW(TAG, "Queue full: INA219 data dropped");
            }
        }
        vTaskDelay(pdMS_TO_TICKS(2000));
    }
}