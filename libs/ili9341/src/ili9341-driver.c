#include "ili9341/ili9341-driver.h"

#include <stddef.h>

enum
{
    ILI9341_MADCTL_WRITE = 0x36,
    ILI9341_MADCTL_READ = 0x0B,
    ILI9341_READ_ID4 = 0xD3,
    ILI9341_RESET_LOW_MS = 20,
    ILI9341_RESET_RECOVERY_MS = 120,
};

void ili9341_init(ili9341_driver_t *driver, display_mif_t *display,
                  spi_pif_t *spi, gpio_pif_t *cs, gpio_pif_t *dc,
                  gpio_pif_t *reset, gpio_pif_t *backlight, time_pif_t *time)
{
    if (driver == NULL)
        return;

    *driver = (ili9341_driver_t){
        .bus = {.spi = spi, .cs = cs, .dc = dc},
        .reset = reset,
        .backlight = backlight,
        .time = time,
    };
    /* The pixel interface is configured by stage 4.3.2. */
    if (display != NULL)
        *display = (display_mif_t){0};
}

bool ili9341_start(const ili9341_driver_t *driver)
{
    if (driver == NULL || driver->reset == NULL || driver->reset->set == NULL ||
        driver->time == NULL || driver->time->delay_ms == NULL)
        return false;
    driver->reset->set(driver->reset->context, false);
    driver->time->delay_ms(driver->time->context, ILI9341_RESET_LOW_MS);
    driver->reset->set(driver->reset->context, true);
    driver->time->delay_ms(driver->time->context, ILI9341_RESET_RECOVERY_MS);
    return true;
}

void ili9341_set_backlight(const ili9341_driver_t *driver, bool enabled)
{
    if (driver != NULL && driver->backlight != NULL && driver->backlight->set != NULL)
        driver->backlight->set(driver->backlight->context, enabled);
}

bool ili9341_write_command(const ili9341_driver_t *driver, uint8_t command,
                           const uint8_t *data, size_t size)
{
    return driver != NULL &&
           ili9341_bus_write_command(&driver->bus, command, data, size);
}

bool ili9341_read_command(const ili9341_driver_t *driver, uint8_t command,
                          uint8_t *buffer, size_t length)
{
    return driver != NULL &&
           ili9341_bus_read_command(&driver->bus, command, buffer, length);
}

/* ILI9341 4-wire 8-bit register reads (0x0A..0x0F) have NO dummy byte.
 * Only multi-byte reads such as RDID4 (0xD3) require dummy clocks. */
static bool read_madctl(const ili9341_driver_t *driver, uint8_t *value)
{
    if (value == NULL)
        return false;
    return ili9341_read_command(driver, ILI9341_MADCTL_READ, value, 1);
}

bool ili9341_bus_test(const ili9341_driver_t *driver)
{
    uint8_t original = 0;
    if (!read_madctl(driver, &original))
        return false;

    const uint8_t patterns[] = {0x48, 0xA8};
    bool success = true;

    for (size_t i = 0; i < sizeof patterns; ++i)
    {
        uint8_t actual = 0;
        if (!ili9341_write_command(driver, ILI9341_MADCTL_WRITE, &patterns[i], 1) ||
            !read_madctl(driver, &actual) || actual != patterns[i])
        {
            success = false;
            break;
        }
    }

    /* Restore the user's initial orientation even if a pattern failed. */
    uint8_t restored = 0;
    if (!ili9341_write_command(driver, ILI9341_MADCTL_WRITE, &original, 1) ||
        !read_madctl(driver, &restored) || restored != original)
        success = false;

    return success;
}

bool ili9341_read_id(const ili9341_driver_t *driver, uint16_t *id)
{
    if (id == NULL)
        return false;
    uint8_t response[4] = {0};
    if (!ili9341_read_command(driver, ILI9341_READ_ID4, response, sizeof response))
        return false;
    uint16_t result = (uint16_t)(((uint16_t)response[2] << 8) | response[3]);
    if (result == 0x0000 || result == 0xFFFF)
        return false;
    *id = result;
    return true;
}
