#include "middleware/middleware.h"
#include <stddef.h>

static middleware_t middleware;
static bool sensor_read(void *interface, uint8_t reg, uint8_t *buffer, size_t size)
{
    const pif_t *pif = interface;
    return pif->i2c.read(pif->i2c.context, reg, buffer, size);
}
static bool sensor_write(void *interface, uint8_t reg, const uint8_t *data, size_t size)
{
    const pif_t *pif = interface;
    return pif->i2c.write(pif->i2c.context, reg, data, size);
}
static uint64_t sensor_time_us(void *interface)
{
    const pif_t *pif = interface;
    return pif->now_us(pif->microsecond_context);
}
middleware_t *middleware_init(pif_t *pif)
{
    if (pif == NULL || pif->now_us == NULL || pif->i2c.read == NULL ||
        pif->i2c.write == NULL)
        return NULL;
    middleware = (middleware_t){0};
    middleware.sensor.interface = pif;
    middleware.sensor.read = sensor_read;
    middleware.sensor.write = sensor_write;
    middleware.sensor.time_us = sensor_time_us;
    middleware.sensor.log = NULL; /* Keep USB replies strictly protocol-shaped. */
    ili9341_init(&middleware.ili9341, &middleware.display, &pif->spi, &pif->cs,
                 &pif->dc, &pif->reset, &pif->backlight, &pif->time);
    middleware.screen_ready = ili9341_start(&middleware.ili9341);
    return &middleware;
}
