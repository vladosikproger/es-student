#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "bme280-driver.h"

typedef struct {
    int32_t temperature_deci_c;
    uint32_t pressure_mm_hg;
    uint32_t humidity_deci_pct;
} weather_sample_t;

typedef struct {
    bme280_t *sensor;
    weather_sample_t latest;
    bool available;
    bool initialized;
} weather_t;

void weather_init(weather_t *weather, bme280_t *sensor);
bool weather_poll(weather_t *weather);
const weather_sample_t *weather_get(const weather_t *weather);
