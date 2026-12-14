#pragma once
#include "pif/gpio-pif.h"
#include "pif/i2c-pif.h"
#include "pif/spi-pif.h"
#include "pif/time-pif.h"

typedef uint64_t (*station_now_us_t)(void *context);
typedef struct {
    i2c_pif_t i2c;
    spi_pif_t spi;
    gpio_pif_t cs, dc, reset, backlight;
    time_pif_t time;
    void *microsecond_context;
    station_now_us_t now_us;
} pif_t;
