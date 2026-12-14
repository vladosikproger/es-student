#include "weather/weather.h"
#include <stddef.h>

static weather_sample_t to_weather_sample(const bme280_sample_t *raw)
{
    const bool negative = raw->temperature_centi_c < 0;
    const uint32_t centi = (uint32_t)raw->temperature_centi_c;
    const uint32_t deci = ((negative ? 0u - centi : centi) + 5u) / 10u;
    return (weather_sample_t){
        .temperature_deci_c = negative ? -(int32_t)deci : (int32_t)deci,
        .pressure_mm_hg = (uint32_t)(((uint64_t)raw->pressure_pa * 1000u + 66661u) / 133322u),
        .humidity_deci_pct = raw->humidity_milli_pct / 100u +
                             (raw->humidity_milli_pct % 100u >= 50u),
    };
}

void weather_init(weather_t *weather, bme280_t *sensor)
{
    if (weather == NULL)
        return;
    *weather = (weather_t){ .sensor = sensor };
}

bool weather_poll(weather_t *weather)
{
    if (weather == NULL || weather->sensor == NULL)
        return false;

    /* Never serve stale measurements: after any fault both UI and USB see unavailable. */
    weather->available = false;
    if (!weather->initialized)
    {
        if (bme280_init(weather->sensor) != BME280_OK)
            return false;
        weather->initialized = true;
    }

    bme280_sample_t raw;
    if (bme280_measure(weather->sensor, &raw) != BME280_OK)
    {
        weather->initialized = false; /* Reinitialize on next 1-second poll. */
        return false;
    }
    weather_sample_t sample = to_weather_sample(&raw);
    weather->latest = sample; /* Publish all three values at once. */
    weather->available = true;
    return true;
}

const weather_sample_t *weather_get(const weather_t *weather)
{
    return weather != NULL && weather->available ? &weather->latest : NULL;
}
