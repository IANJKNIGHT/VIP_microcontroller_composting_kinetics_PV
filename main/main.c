#include <stdio.h>
#include <time.h>
#include <sys/time.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/ledc.h"
#include "driver/i2c.h"
#include "esp_log.h"
#include "sd_card_spi.h"
#include "sensor_data.h"

#define TAG "PWM Example"
#define PWM_GPIO 2

// Global Instances
sensor_queue_t g_sensor_queue;
sensor_data_t g_sensor_data = {
    .temperature = 26,
    .humidity = 0,
    .full_spectrum_ch0 = 0,
    .IR_only_ch1 = 0,
    .pwm_duty = 10,
    .power = 0.0f};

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

// Time function declarations
void get_current_datetime_str(char *buffer, size_t max_len)
{
    time_t now;
    struct tm timeinfo;

    time(&now);
    localtime_r(&now, &timeinfo);

    strftime(buffer, max_len, "%Y-%m-%d %H:%M:%S", &timeinfo);
}

// TSL2591 Function Declarations
extern void tsl2591_task(void *pvParameters);

#define TEST_INA219_W_FAN
#define TEST_TSL2591

void queue_init(sensor_queue_t *q)
{
    q->head = 0;
    q->tail = 0;
}

bool queue_push(sensor_queue_t *q, const sensor_data_t *data)
{
    uint16_t next_head = (q->head + 1) % QUEUE_CAPACITY;
    if (next_head == q->tail)
    {
        return false;
    }
    q->data[q->head] = *data;
    q->head = next_head;
    return true;
}

bool queue_pop(sensor_queue_t *q, sensor_data_t *out_data)
{
    if (q->head == q->tail)
    {
        return false;
    }
    *out_data = q->data[q->tail];
    q->tail = (q->tail + 1) % QUEUE_CAPACITY;
    return true;
}

void app_main(void)
{
    queue_init(&g_sensor_queue);

    configure_fan_pwm();
    init_i2c();
    sweep_i2c();
    sdmmc_card_t *sd_card = NULL;

    esp_err_t ret = sd_card_spi_init(&sd_card);
    if (ret != ESP_OK)
    {
        ESP_LOGE("MAIN", "SD card failed to initialize! Data logging disabled.");
    }
    else
    {
        sd_card_write_file("sensor_log.csv",
                           "timestamp_ms,temperature_c,humidity_pct,full_spectrum_ch0,IR_only_ch1,pwm_duty,power_mW");
    }

#if defined(TEST_INA219_W_FAN)
    xTaskCreate(ina219_task, "ina219_task", 4096, NULL, 5, NULL);
    xTaskCreate(dht11_task, "dht11_task", 4096, NULL, 5, NULL);
#endif

#if defined(TEST_TSL2591)
    xTaskCreate(tsl2591_task, "tsl2591_task", 4096, NULL, 5, NULL);
#endif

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

        vTaskDelay(pdMS_TO_TICKS(1000));

        if (sd_card != NULL)
        {
            char date_str[32];
            get_current_datetime_str(date_str, sizeof(date_str));
            char log_row[160];
            uint32_t timestamp_ms = pdTICKS_TO_MS(xTaskGetTickCount());
            sensor_data_t popped_data;

            while (queue_pop(&g_sensor_queue, &popped_data))
            {
                snprintf(log_row, sizeof(log_row),
                         "%lu,%u,%u,%u,%u,%d,%.2f",
                         timestamp_ms,
                         popped_data.temperature,
                         popped_data.humidity,
                         popped_data.full_spectrum_ch0,
                         popped_data.IR_only_ch1,
                         popped_data.pwm_duty,
                         popped_data.power);

                sd_card_write_file("sensor_log.csv", log_row);
            }
        }
    }
}