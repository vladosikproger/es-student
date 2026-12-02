#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct {
    uint8_t regs[256];
    bool fail_read;
    bool fail_write;
    bool fail_next_data_read;
    bool fail_next_calibration_read;
    bool use_reference_sample;
    uint16_t reference_humidity;
    bool freeze_measurement;
    bool freeze_reset;
    unsigned calls;
    unsigned writes;
    unsigned log_calls;
    unsigned sample_count;
    uint64_t now_us;
    uint64_t reset_finish_us;
    uint64_t measurement_finish_us;
    bool resetting;
    bool measuring;
    char last_log[128];
} bme280_model_t;

void model_seed_calibration(bme280_model_t *model);
bool model_read(void *ctx, uint8_t reg, uint8_t *buffer, size_t length);
bool model_write(void *ctx, uint8_t reg, const uint8_t *data, size_t size);
uint64_t model_time_us(void *ctx);
void model_log(void *ctx, const char *message);
