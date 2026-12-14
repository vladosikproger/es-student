#include "platform/platform.h"
#include "hardware/i2c.h"
#include "hardware/spi.h"
#include "pico/stdlib.h"
#include <string.h>

enum {
    WEATHER_SDA_PIN = 8, WEATHER_SCL_PIN = 9, BME280_I2C_ADDRESS = 0x76,
    MISO_PIN = 16, CS_PIN = 17, SCK_PIN = 18, MOSI_PIN = 19,
    DC_PIN = 20, RESET_PIN = 21, BACKLIGHT_PIN = 22,
    SPI_HZ = 10000000, I2C_HZ = 100000, I2C_TIMEOUT_US = 30000,
};

typedef struct { uint pin; } station_gpio_t;
static pif_t pif;
static station_gpio_t cs_pin = {CS_PIN}, dc_pin = {DC_PIN};
static station_gpio_t reset_pin = {RESET_PIN}, led_pin = {BACKLIGHT_PIN};

static void gpio_set(void *context, bool high)
{
    const station_gpio_t *pin = context;
    gpio_put(pin->pin, high);
}
static bool station_gpio_get(void *context)
{
    const station_gpio_t *pin = context;
    return gpio_get(pin->pin);
}
static void configure_gpio(gpio_pif_t *out, station_gpio_t *pin, bool high)
{
    gpio_init(pin->pin);
    gpio_put(pin->pin, high);
    gpio_set_dir(pin->pin, GPIO_OUT);
    *out = (gpio_pif_t){ .context = pin, .set = gpio_set, .get = station_gpio_get };
}
static void delay_ms(void *context, uint32_t milliseconds)
{
    (void)context;
    sleep_ms(milliseconds);
}
static uint64_t now_ms(void *context)
{
    (void)context;
    return time_us_64() / 1000u;
}
static uint64_t now_us(void *context)
{
    (void)context;
    return time_us_64();
}
static size_t spi_read(void *context, uint8_t *buffer, size_t length)
{
    return (size_t)spi_read_blocking((spi_inst_t *)context, 0, buffer, length);
}
static size_t spi_write(void *context, const uint8_t *bytes, size_t length)
{
    return (size_t)spi_write_blocking((spi_inst_t *)context, bytes, length);
}
static bool i2c_read(void *context, uint8_t reg, uint8_t *buffer, size_t length)
{
    const uint8_t address = *(const uint8_t *)context;
    if (buffer == NULL || length == 0 || length > 256u)
        return false;
    const absolute_time_t deadline = make_timeout_time_us(I2C_TIMEOUT_US);
    if (i2c_write_blocking_until(i2c0, address, &reg, 1, true, deadline) != 1)
        return false;
    return i2c_read_blocking_until(i2c0, address, buffer, length, false, deadline) == (int)length;
}
static bool i2c_write(void *context, uint8_t reg, const uint8_t *data, size_t length)
{
    const uint8_t address = *(const uint8_t *)context;
    if (data == NULL || length == 0 || length > 256u)
        return false;
    uint8_t payload[257];
    payload[0] = reg;
    memcpy(payload + 1, data, length);
    return i2c_write_timeout_us(i2c0, address, payload, length + 1, false,
                                I2C_TIMEOUT_US) == (int)(length + 1);
}

pif_t *platform_init(void)
{
    static const uint8_t address = BME280_I2C_ADDRESS;
    i2c_init(i2c0, I2C_HZ);
    gpio_set_function(WEATHER_SDA_PIN, GPIO_FUNC_I2C);
    gpio_set_function(WEATHER_SCL_PIN, GPIO_FUNC_I2C);
    gpio_pull_up(WEATHER_SDA_PIN);
    gpio_pull_up(WEATHER_SCL_PIN);

    spi_init(spi0, SPI_HZ);
    gpio_set_function(MISO_PIN, GPIO_FUNC_SPI);
    gpio_set_function(SCK_PIN, GPIO_FUNC_SPI);
    gpio_set_function(MOSI_PIN, GPIO_FUNC_SPI);
    gpio_pull_down(MISO_PIN); /* Consistent with proven 4.3.4 configuration. */

    configure_gpio(&pif.cs, &cs_pin, true);
    configure_gpio(&pif.dc, &dc_pin, false);
    configure_gpio(&pif.reset, &reset_pin, true);
    configure_gpio(&pif.backlight, &led_pin, false);
    pif.i2c = (i2c_pif_t){ .context = (void *)&address, .read = i2c_read, .write = i2c_write };
    pif.spi = (spi_pif_t){ .context = spi0, .read = spi_read, .write = spi_write };
    pif.time = (time_pif_t){ .context = NULL, .delay_ms = delay_ms, .now_ms = now_ms };
    pif.microsecond_context = NULL;
    pif.now_us = now_us;
    stdio_init_all(); /* Does not wait for USB host: power bank works. */
    return &pif;
}
