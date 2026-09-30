#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/ledc.h"
#include "driver/i2c.h"
#include "esp_log.h"
#include "sensor_data.h"

#define TAG "PWM Example"
#define PWM_GPIO 2

// PWM Function Declarations
extern int duty_cycle_to_bits(int duty_cycle);
extern void configure_fan_pwm(void);

// Fan Global Variables
int fan_duty[3] = {10, 10, 10};
ledc_timer_config_t ledc_fan_timer[3];
ledc_channel_config_t ledc_fan_channel[3];

// I2C Function Declarations
extern void init_i2c(void);
extern void sweep_i2c(void);
extern void ina219_task(void *pvParameters);

// DHT Function Declarations
extern void dht11_task(void *pvParameters);

// DHT Global Variables
uint8_t *humidity;
uint8_t *temperature;

// DS18B20 Function Declarations
extern esp_err_t ds18b20_read_temp(float *temp_c);

// DS18B20 Global Variables
float *ds18b20_temperature;

// ESP32 CAM Function Declarations

// ESP32 CAM Global Variables

// TSL2591 Function Declarations
extern void tsl2591_task(void *pvParameters);

// Sensor Data Variables
sensor_data_t g_sensor_data = {
    .temperature = (uint8_t)26,
    .humidity = (uint8_t)0,
    .full_spectrum_ch0 = (uint16_t)0,
    .IR_only_ch1 = (uint16_t)0,
    .pwm_duty = (int)10,
    .power = (float)0};

// #define TEST_INA219_W_FAN
// #define TEST_ESP32_CAM
// #define TEST_DS18B20
#define TEST_TSL2591

void app_main(void)
{
    configure_fan_pwm();
    init_i2c();
    sweep_i2c();

#if defined(TEST_INA219_W_FAN)
    xTaskCreate(ina219_task, "ina219_task", 4096, NULL, 5, NULL);
    xTaskCreate(dht11_task, "dht11_task", 4096, NULL, 5, NULL);
#endif

#if defined(TEST_ESP32_CAM)

#endif

#if defined(TEST_TSL2591)
    xTaskCreate(tsl2591_task, "tsl2591_task", 4096, NULL, 5, NULL);
#endif

    // Main loop runs regardless
    while (1)
    {
#if defined(TEST_INA219_W_FAN)
        vTaskDelay(pdMS_TO_TICKS(5000));
        if (fan_duty[0] < 80)
        {
            fan_duty[0] += 30;
        }
        else
        {
            fan_duty[0] = 0;
        }

        int bit_duty = duty_cycle_to_bits(fan_duty[0]);
        ledc_set_duty(ledc_fan_channel[0].speed_mode, ledc_fan_channel[0].channel, bit_duty);
        ledc_update_duty(ledc_fan_channel[0].speed_mode, ledc_fan_channel[0].channel);
#endif

#if defined(TEST_ESP32_CAM)
        // esp32_cam_loop();
#endif
        vTaskDelay(pdMS_TO_TICKS(1000));
#if defined(TEST_DS18B20)
        float temperature = 0.0f;
        esp_err_t err = ds18b20_read_temp(&temperature);
        if (err == ESP_OK)
        {
            printf("Temperature: %.2f C\n", temperature);
        }
#endif
    }
}
