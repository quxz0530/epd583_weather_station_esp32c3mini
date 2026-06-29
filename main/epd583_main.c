#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "driver/gpio.h"
#include "driver/spi_master.h"
#include "esp_check.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#define EPD_HOST SPI2_HOST

#define PIN_NUM_MOSI 6
#define PIN_NUM_CLK  7
#define PIN_NUM_CS   8
#define PIN_NUM_DC   5
#define PIN_NUM_RST  4
#define PIN_NUM_BUSY 3

#define EPD_WIDTH        648
#define EPD_HEIGHT       480
#define EPD_BUFFER_SIZE  (EPD_WIDTH * EPD_HEIGHT / 8)
#define EPD_SPI_CLOCK_HZ (10 * 1000 * 1000)
#define EPD_BUSY_LEVEL   0
#define EPD_CHUNK_SIZE   4096

static const char *TAG = "epd583";

static spi_device_handle_t s_epd_spi;

static esp_err_t epd_wait_idle(TickType_t timeout_ticks)
{
    TickType_t start = xTaskGetTickCount();

    while (gpio_get_level(PIN_NUM_BUSY) == EPD_BUSY_LEVEL) {
        if ((xTaskGetTickCount() - start) > timeout_ticks) {
            ESP_LOGE(TAG, "busy timeout, BUSY level=%d", gpio_get_level(PIN_NUM_BUSY));
            return ESP_ERR_TIMEOUT;
        }
        vTaskDelay(pdMS_TO_TICKS(10));
    }
    return ESP_OK;
}

static esp_err_t epd_send_command(uint8_t command)
{
    gpio_set_level(PIN_NUM_DC, 0);
    spi_transaction_t t = {
        .length = 8,
        .tx_buffer = &command,
    };
    return spi_device_polling_transmit(s_epd_spi, &t);
}

static esp_err_t epd_send_data(const uint8_t *data, size_t len)
{
    if (len == 0) {
        return ESP_OK;
    }

    gpio_set_level(PIN_NUM_DC, 1);
    spi_transaction_t t = {
        .length = len * 8,
        .tx_buffer = data,
    };
    return spi_device_polling_transmit(s_epd_spi, &t);
}

static esp_err_t epd_send_data_chunked(const uint8_t *data, size_t len)
{
    while (len > 0) {
        size_t chunk = len > EPD_CHUNK_SIZE ? EPD_CHUNK_SIZE : len;
        ESP_RETURN_ON_ERROR(epd_send_data(data, chunk), TAG, "spi data chunk failed");
        data += chunk;
        len -= chunk;
    }
    return ESP_OK;
}

static esp_err_t epd_send_byte(uint8_t data)
{
    return epd_send_data(&data, 1);
}

static esp_err_t epd_reset(void)
{
    gpio_set_level(PIN_NUM_RST, 1);
    vTaskDelay(pdMS_TO_TICKS(20));
    gpio_set_level(PIN_NUM_RST, 0);
    vTaskDelay(pdMS_TO_TICKS(2));
    gpio_set_level(PIN_NUM_RST, 1);
    vTaskDelay(pdMS_TO_TICKS(20));
    ESP_LOGI(TAG, "reset done, BUSY level=%d", gpio_get_level(PIN_NUM_BUSY));
    return epd_wait_idle(pdMS_TO_TICKS(2000));
}

static esp_err_t epd_power_on(void)
{
    ESP_RETURN_ON_ERROR(epd_send_command(0x04), TAG, "power on command failed");
    return epd_wait_idle(pdMS_TO_TICKS(5000));
}

static esp_err_t epd_power_off(void)
{
    ESP_RETURN_ON_ERROR(epd_send_command(0x02), TAG, "power off command failed");
    return epd_wait_idle(pdMS_TO_TICKS(5000));
}

static esp_err_t epd_init_full(void)
{
    ESP_RETURN_ON_ERROR(epd_reset(), TAG, "reset failed");

    ESP_RETURN_ON_ERROR(epd_send_command(0x01), TAG, "power setting failed");
    ESP_RETURN_ON_ERROR(epd_send_byte(0x07), TAG, "power setting failed");
    ESP_RETURN_ON_ERROR(epd_send_byte(0x07), TAG, "power setting failed");
    ESP_RETURN_ON_ERROR(epd_send_byte(0x3F), TAG, "power setting failed");
    ESP_RETURN_ON_ERROR(epd_send_byte(0x3F), TAG, "power setting failed");

    ESP_RETURN_ON_ERROR(epd_send_command(0x00), TAG, "panel setting failed");
    ESP_RETURN_ON_ERROR(epd_send_byte(0x1F), TAG, "panel setting failed");

    ESP_RETURN_ON_ERROR(epd_send_command(0x61), TAG, "resolution setting failed");
    ESP_RETURN_ON_ERROR(epd_send_byte(EPD_WIDTH >> 8), TAG, "resolution setting failed");
    ESP_RETURN_ON_ERROR(epd_send_byte(EPD_WIDTH & 0xFF), TAG, "resolution setting failed");
    ESP_RETURN_ON_ERROR(epd_send_byte(EPD_HEIGHT >> 8), TAG, "resolution setting failed");
    ESP_RETURN_ON_ERROR(epd_send_byte(EPD_HEIGHT & 0xFF), TAG, "resolution setting failed");

    ESP_RETURN_ON_ERROR(epd_send_command(0x15), TAG, "DUSPI failed");
    ESP_RETURN_ON_ERROR(epd_send_byte(0x00), TAG, "DUSPI failed");

    ESP_RETURN_ON_ERROR(epd_send_command(0x50), TAG, "VCOM interval failed");
    ESP_RETURN_ON_ERROR(epd_send_byte(0x29), TAG, "VCOM interval failed");
    ESP_RETURN_ON_ERROR(epd_send_byte(0x07), TAG, "VCOM interval failed");

    ESP_RETURN_ON_ERROR(epd_send_command(0x60), TAG, "TCON failed");
    ESP_RETURN_ON_ERROR(epd_send_byte(0x22), TAG, "TCON failed");

    return epd_power_on();
}

static esp_err_t epd_write_frame(const uint8_t *previous, const uint8_t *current)
{
    ESP_RETURN_ON_ERROR(epd_send_command(0x10), TAG, "write previous failed");
    ESP_RETURN_ON_ERROR(epd_send_data_chunked(previous, EPD_BUFFER_SIZE), TAG, "write previous failed");

    ESP_RETURN_ON_ERROR(epd_send_command(0x13), TAG, "write current failed");
    return epd_send_data_chunked(current, EPD_BUFFER_SIZE);
}

static esp_err_t epd_refresh(void)
{
    ESP_RETURN_ON_ERROR(epd_send_command(0x12), TAG, "refresh failed");
    return epd_wait_idle(pdMS_TO_TICKS(20000));
}

static void epd_fill_test_pattern(uint8_t *buffer)
{
    memset(buffer, 0xFF, EPD_BUFFER_SIZE);

    for (int y = 0; y < EPD_HEIGHT; ++y) {
        for (int x = 0; x < EPD_WIDTH; ++x) {
            bool black = false;

            if (y < 80 || y >= (EPD_HEIGHT - 80)) {
                black = true;
            } else if (((x / 24) + (y / 24)) % 2 == 0) {
                black = true;
            }

            if (black) {
                size_t index = (size_t)y * EPD_WIDTH + (size_t)x;
                buffer[index / 8] &= (uint8_t)~(0x80 >> (index % 8));
            }
        }
    }
}

static esp_err_t epd_spi_init(void)
{
    gpio_config_t io_conf = {
        .pin_bit_mask = (1ULL << PIN_NUM_DC) | (1ULL << PIN_NUM_RST),
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    ESP_RETURN_ON_ERROR(gpio_config(&io_conf), TAG, "output gpio config failed");

    io_conf.pin_bit_mask = (1ULL << PIN_NUM_BUSY);
    io_conf.mode = GPIO_MODE_INPUT;
    io_conf.pull_up_en = GPIO_PULLUP_DISABLE;
    io_conf.pull_down_en = GPIO_PULLDOWN_DISABLE;
    ESP_RETURN_ON_ERROR(gpio_config(&io_conf), TAG, "busy gpio config failed");

    spi_bus_config_t buscfg = {
        .mosi_io_num = PIN_NUM_MOSI,
        .miso_io_num = -1,
        .sclk_io_num = PIN_NUM_CLK,
        .quadwp_io_num = -1,
        .quadhd_io_num = -1,
        .max_transfer_sz = EPD_BUFFER_SIZE + 16,
    };
    ESP_RETURN_ON_ERROR(spi_bus_initialize(EPD_HOST, &buscfg, SPI_DMA_CH_AUTO), TAG, "spi bus init failed");

    spi_device_interface_config_t devcfg = {
        .clock_speed_hz = EPD_SPI_CLOCK_HZ,
        .mode = 0,
        .spics_io_num = PIN_NUM_CS,
        .queue_size = 1,
    };
    return spi_bus_add_device(EPD_HOST, &devcfg, &s_epd_spi);
}

void app_main(void)
{
    ESP_LOGI(TAG, "init 5.83\" BW panel on ESP32-C3");
    ESP_ERROR_CHECK(epd_spi_init());

    uint8_t *previous = heap_caps_malloc(EPD_BUFFER_SIZE, MALLOC_CAP_8BIT);
    uint8_t *current = heap_caps_malloc(EPD_BUFFER_SIZE, MALLOC_CAP_8BIT);
    ESP_ERROR_CHECK(previous ? ESP_OK : ESP_ERR_NO_MEM);
    ESP_ERROR_CHECK(current ? ESP_OK : ESP_ERR_NO_MEM);

    memset(previous, 0xFF, EPD_BUFFER_SIZE);
    epd_fill_test_pattern(current);

    ESP_ERROR_CHECK(epd_init_full());
    ESP_ERROR_CHECK(epd_write_frame(previous, current));
    ESP_ERROR_CHECK(epd_refresh());
    ESP_ERROR_CHECK(epd_power_off());

    ESP_LOGI(TAG, "refresh done");

    while (1) {
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}
