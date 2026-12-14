/* Derived from OSPTEK's EPD037A02 screen_driver.c (2026, CC BY 4.0).
 * See ATTRIBUTION.md. The command sequence and SPI transaction boundaries
 * follow that example; this port adds DMA staging and recoverable errors.
 */
#include "epd37.h"
#include "board_pins.h"
#include "driver/rtc_io.h"
#include <string.h>
#include "driver/spi_master.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#define EPD37_SPI_HOST SPI2_HOST
#define EPD37_CHUNK_BYTES 4096
#define READY_TIMEOUT_US (60LL * 1000000)
#define REFRESH_TIMEOUT_US (180LL * 1000000)

static const char *TAG = "epd37";
static spi_device_handle_t s_spi;
static uint8_t *s_dma;

static void delay_ms(uint32_t ms)
{
    TickType_t ticks = pdMS_TO_TICKS(ms);
    vTaskDelay(ticks ? ticks : 1);
}

static esp_err_t isolate_panel_pins(void)
{
    const gpio_config_t inputs = {
        .pin_bit_mask = (1ULL << FRAME_PIN_EPD_CS) | (1ULL << FRAME_PIN_EPD_CS_S) |
                        (1ULL << FRAME_PIN_EPD_SCLK) | (1ULL << FRAME_PIN_EPD_MOSI) |
                        (1ULL << FRAME_PIN_EPD_DC) | (1ULL << FRAME_PIN_EPD_RST) |
                        (1ULL << FRAME_PIN_EPD_BUSY),
        .mode = GPIO_MODE_INPUT,
    };
    return gpio_config(&inputs);
}

static esp_err_t panel_prepare(void)
{
    const gpio_config_t sw = {
        .pin_bit_mask = 1ULL << FRAME_PIN_EPD_PWR_N,
        .mode = GPIO_MODE_OUTPUT,
    };
    /* This sample owns GPIO18. Release any pin hold left by deep sleep. */
    esp_err_t err = ESP_OK;
    if (rtc_gpio_is_valid_gpio(FRAME_PIN_EPD_PWR_N)) {
        err = rtc_gpio_hold_dis(FRAME_PIN_EPD_PWR_N);
        if (err == ESP_OK) err = rtc_gpio_deinit(FRAME_PIN_EPD_PWR_N);
    }
    if (err == ESP_OK) err = gpio_hold_dis(FRAME_PIN_EPD_PWR_N);
    if (err == ESP_OK) err = isolate_panel_pins();
    if (err == ESP_OK) err = gpio_set_level(FRAME_PIN_EPD_PWR_N, 1);
    if (err == ESP_OK) err = gpio_config(&sw);
    return err;
}

static esp_err_t panel_power_on(void)
{
    esp_err_t err = isolate_panel_pins();
    if (err != ESP_OK) return err;
    err = gpio_set_level(FRAME_PIN_EPD_PWR_N, 0);
    if (err == ESP_OK) delay_ms(150);
    return err;
}

static esp_err_t panel_power_off(void)
{
    /* Release the powered screen's pins before removing its 3.3 V supply. */
    esp_err_t err = isolate_panel_pins();
    esp_err_t power_err = gpio_set_level(FRAME_PIN_EPD_PWR_N, 1);
    return err == ESP_OK ? power_err : err;
}

static esp_err_t wait_ready(const char *stage, int64_t timeout_us)
{
    int64_t start = esp_timer_get_time();
    const bool refresh_wait = strcmp(stage, "DRF") == 0;
    bool low_seen = false;
    esp_err_t result = ESP_OK;
    while (gpio_get_level(EPD37_PIN_BUSY) == 0) {
        low_seen = true;
        if (esp_timer_get_time() - start >= timeout_us) {
            result = ESP_ERR_TIMEOUT;
            break;
        }
        vTaskDelay(1);
    }
    const long long elapsed_ms = (long long)((esp_timer_get_time() - start) / 1000);
    if (result != ESP_OK) {
        ESP_LOGE(TAG, "%s timeout after %lld ms: BUSY remains LOW", stage, elapsed_ms);
        return result;
    }
    ESP_LOGI(TAG, "%s ready in %lld ms (BUSY low observed: %s)", stage, elapsed_ms, low_seen ? "yes" : "no");
    if (refresh_wait && !low_seen) {
        ESP_LOGW(TAG, "No BUSY low observed during refresh; verify the screen, power and wiring");
    }
    return ESP_OK;
}

static void spi_pre_transfer(spi_transaction_t *transaction)
{
    gpio_set_level(EPD37_PIN_DC, (int)(uintptr_t)transaction->user);
}

static esp_err_t write_byte(uint8_t byte, bool is_data)
{
    spi_transaction_t transaction = {
        .flags = SPI_TRANS_USE_TXDATA,
        .length = 8,
        .user = (void *)(uintptr_t)is_data,
    };
    transaction.tx_data[0] = byte;
    return spi_device_polling_transmit(s_spi, &transaction);
}

static esp_err_t command(uint8_t cmd)
{
    return write_byte(cmd, false);
}

static esp_err_t command_data(uint8_t cmd, uint8_t value)
{
    esp_err_t err = command(cmd);
    return err == ESP_OK ? write_byte(value, true) : err;
}

static esp_err_t write_frame(const uint8_t *frame)
{
    const int64_t start = esp_timer_get_time();
    for (size_t offset = 0; offset < EPD37_FRAME_BYTES;) {
        size_t count = EPD37_FRAME_BYTES - offset;
        if (count > EPD37_CHUNK_BYTES) count = EPD37_CHUNK_BYTES;
        /* PSRAM is not passed directly to this SPI DMA channel. */
        memcpy(s_dma, frame + offset, count);
        spi_transaction_t transaction = {
            .length = count * 8,
            .tx_buffer = s_dma,
            .user = (void *)(uintptr_t)1,
        };
        esp_err_t err = spi_device_polling_transmit(s_spi, &transaction);
        if (err != ESP_OK) return err;
        offset += count;
    }
    ESP_LOGI(TAG, "Frame sent: %u bytes at 2 MHz in %lld ms", (unsigned)EPD37_FRAME_BYTES,
             (long long)((esp_timer_get_time() - start) / 1000));
    return ESP_OK;
}

bool epd37_is_initialized(void)
{
    return s_dma != NULL;
}

esp_err_t epd37_init(void)
{
    if (epd37_is_initialized()) return ESP_OK;
    esp_err_t err = panel_prepare();
    if (err != ESP_OK) return err;
    s_dma = heap_caps_malloc(EPD37_CHUNK_BYTES, MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL);
    return s_dma ? ESP_OK : ESP_ERR_NO_MEM;
}

static esp_err_t open_spi(void)
{
    const gpio_config_t outputs = {
        .pin_bit_mask = (1ULL << EPD37_PIN_CS) | (1ULL << EPD37_PIN_DC) |
                        (1ULL << EPD37_PIN_RST) | (1ULL << FRAME_PIN_EPD_CS_S),
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    esp_err_t err = gpio_set_level(EPD37_PIN_CS, 1);
    if (err != ESP_OK) return err;
    err = gpio_set_level(EPD37_PIN_DC, 1);
    if (err != ESP_OK) return err;
    err = gpio_set_level(EPD37_PIN_RST, 1);
    if (err != ESP_OK) return err;
    err = gpio_set_level(FRAME_PIN_EPD_CS_S, 1);
    if (err != ESP_OK) return err;
    err = gpio_config(&outputs);
    if (err != ESP_OK) return err;
    const spi_bus_config_t bus = {
        .mosi_io_num = EPD37_PIN_MOSI,
        .miso_io_num = -1,
        .sclk_io_num = EPD37_PIN_SCLK,
        .quadwp_io_num = -1,
        .quadhd_io_num = -1,
        .max_transfer_sz = EPD37_CHUNK_BYTES,
    };
    err = spi_bus_initialize(EPD37_SPI_HOST, &bus, SPI_DMA_CH_AUTO);
    if (err != ESP_OK) return err;
    const spi_device_interface_config_t device = {
        .clock_speed_hz = 2000000,
        .mode = 0,
        .spics_io_num = EPD37_PIN_CS,
        .queue_size = 1,
        .flags = SPI_DEVICE_NO_DUMMY,
        .pre_cb = spi_pre_transfer,
    };
    err = spi_bus_add_device(EPD37_SPI_HOST, &device, &s_spi);
    if (err != ESP_OK) {
        s_spi = NULL;
        spi_bus_free(EPD37_SPI_HOST);
        return err;
    }
    ESP_LOGI(TAG, "SPI2 mode 0, MOSI=%d CLK=%d CS=%d DC=%d RST=%d BUSY=%d", EPD37_PIN_MOSI, EPD37_PIN_SCLK, EPD37_PIN_CS, EPD37_PIN_DC, EPD37_PIN_RST, EPD37_PIN_BUSY);
    return ESP_OK;
}

static esp_err_t close_spi(void)
{
    if (!s_spi) return ESP_OK;
    esp_err_t err = spi_bus_remove_device(s_spi);
    if (err != ESP_OK) return err;
    s_spi = NULL;
    return spi_bus_free(EPD37_SPI_HOST);
}

static esp_err_t refresh(const uint8_t *frame)
{
    esp_err_t err;
#define CHECK_STAGE(expression) do { err = (expression); if (err != ESP_OK) goto fail; } while (0)
    /* The supplier's double reset also wakes a panel after 07 A5. */
    CHECK_STAGE(gpio_set_level(EPD37_PIN_RST, 0)); delay_ms(20);
    CHECK_STAGE(gpio_set_level(EPD37_PIN_RST, 1)); delay_ms(10);
    CHECK_STAGE(gpio_set_level(EPD37_PIN_RST, 0)); delay_ms(20);
    CHECK_STAGE(gpio_set_level(EPD37_PIN_RST, 1)); delay_ms(10);
    CHECK_STAGE(wait_ready("RESET", READY_TIMEOUT_US));
    delay_ms(10);
    CHECK_STAGE(command_data(0xE9, 0x01));
    CHECK_STAGE(command(0x10));
    CHECK_STAGE(wait_ready("WRITE", READY_TIMEOUT_US));
    CHECK_STAGE(write_frame(frame));
    CHECK_STAGE(command(0x04));
    delay_ms(10); /* Let BUSY assert before polling after PON. */
    CHECK_STAGE(wait_ready("PON", READY_TIMEOUT_US));
    delay_ms(10);
    CHECK_STAGE(command_data(0x12, 0x00));
    delay_ms(10);
    CHECK_STAGE(wait_ready("DRF", REFRESH_TIMEOUT_US));
    CHECK_STAGE(command_data(0x02, 0x00));
    delay_ms(10); /* Let BUSY assert before polling after POF. */
    CHECK_STAGE(wait_ready("POF", READY_TIMEOUT_US));
    delay_ms(20);
    CHECK_STAGE(command_data(0x07, 0xA5));
    ESP_LOGI(TAG, "Sequence completed; panel controller is asleep");
#undef CHECK_STAGE
    return ESP_OK;
fail:
    /* No reset loop and no forced POF while BUSY is still low. */
    gpio_set_level(EPD37_PIN_CS, 1);
    gpio_set_level(EPD37_PIN_DC, 1);
    ESP_LOGE(TAG, "Display stopped: %s; a new command is required to retry", esp_err_to_name(err));
    return err;
}

esp_err_t epd37_show(const uint8_t *frame, size_t length)
{
    if (!frame || length != EPD37_FRAME_BYTES) return ESP_ERR_INVALID_ARG;
    if (!epd37_is_initialized()) return ESP_ERR_INVALID_STATE;

    esp_err_t err = panel_power_on();
    if (err == ESP_OK) err = open_spi();
    if (err == ESP_OK) err = refresh(frame);

    esp_err_t spi_err = close_spi();
    esp_err_t power_err = panel_power_off();
    if (spi_err != ESP_OK) ESP_LOGE(TAG, "SPI cleanup failed: %s", esp_err_to_name(spi_err));
    if (power_err != ESP_OK) ESP_LOGE(TAG, "Panel power-off failed: %s", esp_err_to_name(power_err));
    if (err == ESP_OK) err = spi_err == ESP_OK ? power_err : spi_err;
    return err;
}
