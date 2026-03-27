#include <Arduino.h>
#include "driver/i2s.h"

static const i2s_port_t I2S_PORT = I2S_NUM_0;

static const int PIN_I2S_WS = 4;
static const int PIN_I2S_SCK = 5;
static const int PIN_I2S_SD = 7;

static const int SAMPLE_RATE = 16000;
static const size_t BLOCK_SAMPLES = 256;

int32_t rawBuffer[BLOCK_SAMPLES];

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

    esp_err_t err = i2s_driver_install(I2S_PORT, &i2s_config, 0, nullptr);
    if (err != ESP_OK) {
        Serial.printf("FAIL install %d\n", err);
        return false;
    }

    err = i2s_set_pin(I2S_PORT, &pin_config);
    if (err != ESP_OK) {
        Serial.printf("FAIL pin %d\n", err);
        return false;
    }

    err = i2s_zero_dma_buffer(I2S_PORT);
    if (err != ESP_OK) {
        Serial.printf("WARN zero_dma %d\n", err);
    }

    delay(200);
    return true;
}

bool readSamples() {
    size_t bytesRead = 0;
    esp_err_t err = i2s_read(I2S_PORT, rawBuffer, sizeof(rawBuffer), &bytesRead, 1000 / portTICK_PERIOD_MS);
    if (err != ESP_OK) {
        Serial.printf("FAIL read %d\n", err);
        return false;
    }
    if (bytesRead != sizeof(rawBuffer)) {
        Serial.printf("SHORT %u/%u\n", (unsigned)bytesRead, (unsigned)sizeof(rawBuffer));
        return false;
    }
    return true;
}

int32_t mic24(int32_t raw) {
    return raw >> 8;
}

void printSnapshot() {
    int32_t minVal = INT32_MAX;
    int32_t maxVal = INT32_MIN;
    int64_t sumAbs = 0;
    size_t rails = 0;
    size_t zeros = 0;

    for (size_t i = 0; i < BLOCK_SAMPLES; i++) {
        int32_t s = mic24(rawBuffer[i]);

        if (s < minVal) minVal = s;
        if (s > maxVal) maxVal = s;
        sumAbs += llabs((int64_t)s);

        if (s == 0) zeros++;
        if (llabs((int64_t)s) >= 8388600) rails++;
    }

    long avgAbs = (long)(sumAbs / BLOCK_SAMPLES);

    Serial.printf("min=%ld max=%ld avgAbs=%ld zeros=%u rails=%u\n",
        (long)minVal,
        (long)maxVal,
        avgAbs,
        (unsigned)zeros,
        (unsigned)rails
    );

    Serial.println("first 16 shifted samples:");
    for (int i = 0; i < 16; i++) {
        Serial.println((long)mic24(rawBuffer[i]));
    }
    Serial.println("---");
}

void setup() {
    Serial.begin(115200);
    delay(3000);

    Serial.println();
    Serial.println("INMP441 quick diagnostic");
    Serial.printf("WS=%d SCK=%d SD=%d\n", PIN_I2S_WS, PIN_I2S_SCK, PIN_I2S_SD);

    bool ok = setupI2S();
    Serial.printf("setupI2S=%s\n", ok ? "OK" : "FAIL");
}

void loop() {
    if (!readSamples()) {
        Serial.println("alive");
        delay(1000);
        return;
    }

    printSnapshot();
    delay(1000);
}
