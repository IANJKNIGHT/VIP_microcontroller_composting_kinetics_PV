#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/gpio.h"
#include "esp_rom_sys.h"

#define DS18B20_PIN GPIO_NUM_40

// --- Low-Level Bus Operations ---

static esp_err_t ds18b20_reset(void)
{
    // Drive bus LOW for 480 us
    gpio_set_direction(DS18B20_PIN, GPIO_MODE_OUTPUT);
    gpio_set_level(DS18B20_PIN, 0);
    esp_rom_delay_us(480);

    // Release bus and switch to INPUT with internal pull-up backup
    gpio_set_direction(DS18B20_PIN, GPIO_MODE_INPUT);
    gpio_set_pull_mode(DS18B20_PIN, GPIO_PULLUP_ONLY);
    esp_rom_delay_us(70); // Wait for sensor presence pulse window

    // Read pin state (Sensor pulls LOW to announce presence)
    int presence = gpio_get_level(DS18B20_PIN);
    esp_rom_delay_us(410); // Complete the remainder of the 480 us cycle

    return (presence == 0) ? ESP_OK : ESP_FAIL;
}

static void ds18b20_write_bit(uint8_t bit)
{
    gpio_set_direction(DS18B20_PIN, GPIO_MODE_OUTPUT);
    gpio_set_level(DS18B20_PIN, 0);

    if (bit) {
        // Write 1: Short low pulse (< 15 us), then release line high
        esp_rom_delay_us(6);
        gpio_set_direction(DS18B20_PIN, GPIO_MODE_INPUT);
        esp_rom_delay_us(64);
    } else {
        // Write 0: Hold low pulse for 60 us
        esp_rom_delay_us(60);
        gpio_set_direction(DS18B20_PIN, GPIO_MODE_INPUT);
        esp_rom_delay_us(10);
    }
}

static uint8_t ds18b20_read_bit(void)
{
    uint8_t bit = 0;
    
    // Pulse low briefly to initiate read slot
    gpio_set_direction(DS18B20_PIN, GPIO_MODE_OUTPUT);
    gpio_set_level(DS18B20_PIN, 0);
    esp_rom_delay_us(2);

    // Release bus and read sensor response
    gpio_set_direction(DS18B20_PIN, GPIO_MODE_INPUT);
    esp_rom_delay_us(10); // Sample near end of master pulse window

    bit = gpio_get_level(DS18B20_PIN);
    esp_rom_delay_us(50); // Complete the 60 us slot

    return bit;
}

static void ds18b20_write_byte(uint8_t data)
{
    for (int i = 0; i < 8; i++) {
        ds18b20_write_bit((data >> i) & 0x01); // LSB first
    }
}

static uint8_t ds18b20_read_byte(void)
{
    uint8_t value = 0;
    for (int i = 0; i < 8; i++) {
        if (ds18b20_read_bit()) {
            value |= (1 << i); // LSB first
        }
    }
    return value;
}

// --- High-Level Reading Function ---

esp_err_t ds18b20_read_temp(float *temp_c)
{
    // Pass 1: Initiate Temperature Conversion
    if (ds18b20_reset() != ESP_OK) return ESP_FAIL;
    ds18b20_write_byte(0xCC); // Skip ROM
    ds18b20_write_byte(0x44); // Convert T

    // Wait 750 ms for 12-bit conversion completion
    vTaskDelay(pdMS_TO_TICKS(750));

    // Pass 2: Read Temperature from Scratchpad
    if (ds18b20_reset() != ESP_OK) return ESP_FAIL;
    ds18b20_write_byte(0xCC); // Skip ROM
    ds18b20_write_byte(0xBE); // Read Scratchpad

    uint8_t temp_lsb = ds18b20_read_byte();
    uint8_t temp_msb = ds18b20_read_byte();

    // Combine 16-bit raw value (12-bit temperature resolution with sign bits)
    int16_t raw = (temp_msb << 8) | temp_lsb;
    *temp_c = (float)raw / 16.0f;

    return ESP_OK;
}