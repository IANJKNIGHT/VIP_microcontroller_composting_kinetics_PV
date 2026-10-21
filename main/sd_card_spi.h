#ifndef SD_CARD_SPI_H
#define SD_CARD_SPI_H

#include <stdio.h>
#include "esp_err.h"
#include "sdmmc_cmd.h"

// Hardware Pin Definitions
#define SD_PIN_MOSI 35  // SPID
#define SD_PIN_CLK  36  // SPICLK
#define SD_PIN_MISO 38  // SPIWP
#define SD_PIN_CS   39  // CS

#define SD_MOUNT_POINT "/sdcard"

// --- Diagnostic Bring-Up Functions ---
esp_err_t sd_test_gpio_continuity(void);
esp_err_t sd_test_spi_bus_init(void);
esp_err_t sd_test_raw_cmd0(void);
esp_err_t sd_test_raw_sector_rw(sdmmc_card_t *card);

// --- High-Level Application Helper Functions ---
esp_err_t sd_card_spi_init(sdmmc_card_t **out_card);
esp_err_t sd_card_write_file(const char *filename, const char *data);
esp_err_t sd_card_spi_deinit(sdmmc_card_t *card);

#endif // SD_CARD_SPI_H