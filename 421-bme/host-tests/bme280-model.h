#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
typedef struct {
    uint8_t regs[256];
    bool fail_read;
    unsigned calls;
    unsigned log_calls;
    char last_log[128];
} bme280_model_t;
bool model_read(void *ctx, uint8_t reg, uint8_t *buffer, size_t length);
void model_log(void *ctx, const char *message);
