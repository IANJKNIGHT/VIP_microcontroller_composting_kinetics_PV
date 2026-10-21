#include "sd_card_spi.h"
#include <string.h>
#include "esp_log.h"
#include "esp_vfs_fat.h"
#include "driver/gpio.h"
#include "driver/spi_master.h"
#include "driver/sdspi_host.h"
#include "driver/spi_common.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char *TAG = "SD_SPI_DRIVER";
static spi_host_device_t g_host_slot = SPI2_HOST; // Using SPI2_HOST for SD card interface


// ============================================================================
// STEP 2: SPI Master Bus Driver Allocation
// Datasheet Reference: ESP32-S3 TRM Chapter 26 (SPI Controller)
// HAL Header: components/driver/spi/include/driver/spi_master.h
// ============================================================================
esp_err_t sd_test_spi_bus_init(void)
{
    ESP_LOGI(TAG, "--- STEP 2: Testing SPI Bus Initialization ---");
    spi_bus_config_t bus_cfg = {
        .mosi_io_num = SD_PIN_MOSI,
        .miso_io_num = SD_PIN_MISO,
        .sclk_io_num = SD_PIN_CLK,
        .quadwp_io_num = -1,
        .quadhd_io_num = -1,
        .max_transfer_sz = 4000
    };

    esp_err_t ret = spi_bus_initialize(g_host_slot, &bus_cfg, SPI_DMA_CH_AUTO);
    if (ret == ESP_OK) {
        ESP_LOGI(TAG, "SPI2_HOST peripheral successfully initialized.");
    } else {
        ESP_LOGE(TAG, "SPI bus initialization failed: %s", esp_err_to_name(ret));
    }
    return ret;
}

esp_err_t sd_card_spi_init(sdmmc_card_t **out_card)
{
    esp_vfs_fat_sdmmc_mount_config_t mount_config = {
        .format_if_mount_failed = false,
        .max_files = 5,
        .allocation_unit_size = 16 * 1024
    };

    sdmmc_host_t host = SDSPI_HOST_DEFAULT();
    host.slot = g_host_slot;

    spi_bus_config_t bus_cfg = {
        .mosi_io_num = SD_PIN_MOSI,
        .miso_io_num = SD_PIN_MISO,
        .sclk_io_num = SD_PIN_CLK,
        .quadwp_io_num = -1,
        .quadhd_io_num = -1,
        .max_transfer_sz = 4000,
    };

    esp_err_t ret = spi_bus_initialize(host.slot, &bus_cfg, SDSPI_DEFAULT_DMA);
    if (ret != ESP_OK) return ret;

    sdspi_device_config_t slot_config = SDSPI_DEVICE_CONFIG_DEFAULT();
    slot_config.gpio_cs = SD_PIN_CS;
    slot_config.host_id = host.slot;

    return esp_vfs_fat_sdspi_mount(SD_MOUNT_POINT, &host, &slot_config, &mount_config, out_card);
}

esp_err_t sd_card_write_file(const char *filename, const char *data)
{
    char filepath[128];
    snprintf(filepath, sizeof(filepath), "%s/%s", SD_MOUNT_POINT, filename);

    FILE *f = fopen(filepath, "a");
    if (f == NULL) return ESP_FAIL;

    fprintf(f, "%s\n", data);
    fclose(f);
    return ESP_OK;
}

esp_err_t sd_card_spi_deinit(sdmmc_card_t *card)
{
    if (!card) return ESP_ERR_INVALID_ARG;
    esp_vfs_fat_sdcard_unmount(SD_MOUNT_POINT, card);
    return spi_bus_free(g_host_slot);
}