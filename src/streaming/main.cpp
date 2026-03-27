#include <Arduino.h>
#include "driver/i2s.h"

static const i2s_port_t I2S_PORT = I2S_NUM_0;

static const int PIN_I2S_WS = 4;
static const int PIN_I2S_SCK = 5;
static const int PIN_I2S_SD = 7;

static const int SAMPLE_RATE = 16000;
static const size_t BLOCK_SAMPLES = 256;
static const uint32_t SYNC_WORD = 0xA55A1234;

int32_t rawBuffer[BLOCK_SAMPLES];
int32_t outBuffer[BLOCK_SAMPLES];

bool setupI2S() {
    i2s_config_t i2s_config = {
        .mode = (i2s_mode_t)(I2S_MODE_MASTER | I2S_MODE_RX),
        .sample_rate = SAMPLE_RATE,
        .bits_per_sample = I2S_BITS_PER_SAMPLE_32BIT,
        .channel_format = I2S_CHANNEL_FMT_ONLY_LEFT,
        .communication_format = I2S_COMM_FORMAT_STAND_I2S,
        .intr_alloc_flags = ESP_INTR_FLAG_LEVEL1,
        .dma_buf_count = 8,
        .dma_buf_len = 128,
        .use_apll = false,
        .tx_desc_auto_clear = false,
        .fixed_mclk = 0
    };

    i2s_pin_config_t pin_config = {
        .bck_io_num = PIN_I2S_SCK,
        .ws_io_num = PIN_I2S_WS,
        .data_out_num = I2S_PIN_NO_CHANGE,
        .data_in_num = PIN_I2S_SD
    };

    i2s_driver_uninstall(I2S_PORT);

    if (i2s_driver_install(I2S_PORT, &i2s_config, 0, nullptr) != ESP_OK) {
        return false;
    }

    if (i2s_set_pin(I2S_PORT, &pin_config) != ESP_OK) {
        return false;
    }

    i2s_zero_dma_buffer(I2S_PORT);
    delay(200);
    return true;
}

bool readSamples() {
    size_t bytesRead = 0;
    esp_err_t err = i2s_read(I2S_PORT, rawBuffer, sizeof(rawBuffer), &bytesRead, portMAX_DELAY);
    return err == ESP_OK && bytesRead == sizeof(rawBuffer);
}

int32_t mic24(int32_t raw) {
    return raw >> 8;
}

void setup() {
    Serial.begin(921600);
    delay(3000);

    setupI2S();

    for (int i = 0; i < 8; i++) {
        readSamples();
    }
}

void loop() {
    if (!readSamples()) {
        return;
    }

    for (size_t i = 0; i < BLOCK_SAMPLES; i++) {
        outBuffer[i] = mic24(rawBuffer[i]);
    }

    Serial.write((const uint8_t *)&SYNC_WORD, sizeof(SYNC_WORD));

    uint32_t count = BLOCK_SAMPLES;
    Serial.write((const uint8_t *)&count, sizeof(count));

    Serial.write((const uint8_t *)outBuffer, sizeof(outBuffer));
}
