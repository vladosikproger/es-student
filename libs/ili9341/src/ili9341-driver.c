#include "ili9341/ili9341-driver.h"

#include <stddef.h>

/* Commands from ILI9341 datasheet, 4-wire 8-bit SPI. */
enum
{
    ILI9341_SWRESET = 0x01,
    ILI9341_SLPOUT = 0x11,
    ILI9341_DISPON = 0x29,
    ILI9341_CASET = 0x2A,
    ILI9341_PASET = 0x2B,
    ILI9341_RAMWR = 0x2C,
    ILI9341_MADCTL_WRITE = 0x36,
    ILI9341_MADCTL_READ = 0x0B,
    ILI9341_COLMOD = 0x3A,
    ILI9341_READ_ID4 = 0xD3,
    ILI9341_RESET_LOW_MS = 20,
    ILI9341_RESET_RECOVERY_MS = 120,
    ILI9341_SLPOUT_MS = 120,
    ILI9341_CHUNK_PIXELS = 64,
};

static bool window_fits(uint16_t x, uint16_t y, uint16_t width, uint16_t height)
{
    return width != 0 && height != 0 &&
           (uint32_t)x + width <= ILI9341_WIDTH &&
           (uint32_t)y + height <= ILI9341_HEIGHT;
}

/* RGB888 (0xRRGGBB) -> RGB565, MSB first. */
static uint16_t color565(uint32_t rgb)
{
    return (uint16_t)(((rgb & 0xF80000u) >> 8) |
                      ((rgb & 0x00FC00u) >> 5) |
                      ((rgb & 0x0000F8u) >> 3));
}

static void set_window_bytes(uint8_t *buffer, uint16_t start, uint16_t end)
{
    buffer[0] = (uint8_t)(start >> 8);
    buffer[1] = (uint8_t)(start & 0xFF);
    buffer[2] = (uint8_t)(end >> 8);
    buffer[3] = (uint8_t)(end & 0xFF);
}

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

    if (display != NULL)
    {
        *display = (display_mif_t){
            .context = driver,
            .width = ILI9341_WIDTH,
            .height = ILI9341_HEIGHT,
            .write = ili9341_display_write,
            .fill = ili9341_display_fill,
        };
    }
}

bool ili9341_start(const ili9341_driver_t *driver)
{
    if (driver == NULL || driver->reset == NULL || driver->reset->set == NULL ||
        driver->time == NULL || driver->time->delay_ms == NULL)
        return false;

    ili9341_set_backlight(driver, false);
    driver->reset->set(driver->reset->context, false);
    driver->time->delay_ms(driver->time->context, ILI9341_RESET_LOW_MS);
    driver->reset->set(driver->reset->context, true);
    driver->time->delay_ms(driver->time->context, ILI9341_RESET_RECOVERY_MS);

    /* Panel exits sleep and needs at least 120 ms before pixel configuration. */
    if (!ili9341_write_command(driver, ILI9341_SLPOUT, NULL, 0))
        return false;
    driver->time->delay_ms(driver->time->context, ILI9341_SLPOUT_MS);

    const uint8_t rgb565_mode = 0x55;
    const uint8_t portrait_bgr = 0x48;
    if (!ili9341_write_command(driver, ILI9341_COLMOD, &rgb565_mode, 1) ||
        !ili9341_write_command(driver, ILI9341_MADCTL_WRITE, &portrait_bgr, 1) ||
        !ili9341_write_command(driver, ILI9341_DISPON, NULL, 0))
        return false;

    ili9341_set_backlight(driver, true);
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

/* Register 0x0B returns one byte, without a dummy byte in 4-wire mode. */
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

static bool set_window(const ili9341_driver_t *driver,
                       uint16_t x, uint16_t y, uint16_t width, uint16_t height)
{
    uint8_t columns[4];
    uint8_t rows[4];
    const uint16_t end_x = (uint16_t)((uint32_t)x + width - 1);
    const uint16_t end_y = (uint16_t)((uint32_t)y + height - 1);
    set_window_bytes(columns, x, end_x);
    set_window_bytes(rows, y, end_y);
    return ili9341_write_command(driver, ILI9341_CASET, columns, sizeof columns) &&
           ili9341_write_command(driver, ILI9341_PASET, rows, sizeof rows);
}

static bool write_area(const ili9341_driver_t *driver, uint16_t x, uint16_t y,
                       uint16_t width, uint16_t height,
                       const uint32_t *pixels, uint32_t fill_color)
{
    if (driver == NULL || !window_fits(x, y, width, height))
        return false;
    if (!set_window(driver, x, y, width, height))
        return false;

    if (!ili9341_bus_begin_write(&driver->bus, ILI9341_RAMWR))
        return false;

    /* CS stays asserted over every chunk in the RAMWR transaction. */
    uint8_t bytes[ILI9341_CHUNK_PIXELS * 2];
    const size_t count = (size_t)width * height;
    size_t index = 0;
    bool success = true;
    while (index < count)
    {
        size_t chunk = count - index;
        if (chunk > ILI9341_CHUNK_PIXELS)
            chunk = ILI9341_CHUNK_PIXELS;

        for (size_t i = 0; i < chunk; ++i)
        {
            const uint32_t rgb = pixels != NULL ? pixels[index + i] : fill_color;
            const uint16_t v = color565(rgb);
            bytes[i * 2] = (uint8_t)(v >> 8);
            bytes[i * 2 + 1] = (uint8_t)v;
        }

        if (!ili9341_bus_write_data(&driver->bus, bytes, chunk * 2))
        {
            success = false;
            break;
        }
        index += chunk;
    }
    ili9341_bus_end(&driver->bus);
    return success;
}

bool ili9341_display_write(void *context, uint16_t x, uint16_t y,
                           uint16_t width, uint16_t height,
                           const uint32_t *pixels)
{
    if (pixels == NULL)
        return false;
    return write_area(context, x, y, width, height, pixels, 0);
}

bool ili9341_display_fill(void *context, uint16_t x, uint16_t y,
                          uint16_t width, uint16_t height, uint32_t color)
{
    return write_area(context, x, y, width, height, NULL, color);
}
