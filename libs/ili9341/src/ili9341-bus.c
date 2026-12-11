#include "ili9341/ili9341-bus.h"

#include <stddef.h>

/* CS is active low. D/C=0 means command, D/C=1 means data. */
void ili9341_bus_end(const ili9341_bus_t *bus)
{
    if (bus != NULL && bus->cs != NULL && bus->cs->set != NULL)
        bus->cs->set(bus->cs->context, true);
}

static bool begin_command(const ili9341_bus_t *bus, uint8_t command)
{
    if (bus == NULL || bus->spi == NULL || bus->spi->write == NULL ||
        bus->cs == NULL || bus->cs->set == NULL ||
        bus->dc == NULL || bus->dc->set == NULL)
        return false;

    bus->cs->set(bus->cs->context, false);
    bus->dc->set(bus->dc->context, false);

    if (bus->spi->write(bus->spi->context, &command, 1) != 1)
    {
        ili9341_bus_end(bus);
        return false;
    }
    return true;
}

bool ili9341_bus_begin_write(const ili9341_bus_t *bus, uint8_t command)
{
    if (!begin_command(bus, command))
        return false;
    bus->dc->set(bus->dc->context, true);
    return true;
}

bool ili9341_bus_write_data(const ili9341_bus_t *bus, const uint8_t *data, size_t size)
{
    if (bus == NULL || bus->spi == NULL || bus->spi->write == NULL ||
        (size != 0 && data == NULL))
        return false;
    if (size == 0)
        return true;
    return bus->spi->write(bus->spi->context, data, size) == size;
}

bool ili9341_bus_write_command(const ili9341_bus_t *bus, uint8_t command,
                               const uint8_t *data, size_t size)
{
    if (size != 0 && data == NULL)
        return false;
    if (!ili9341_bus_begin_write(bus, command))
        return false;
    bool ok = ili9341_bus_write_data(bus, data, size);
    ili9341_bus_end(bus);
    return ok;
}

bool ili9341_bus_read_command(const ili9341_bus_t *bus, uint8_t command,
                              uint8_t *buffer, size_t length)
{
    if (bus == NULL || bus->spi == NULL || bus->spi->read == NULL ||
        (length != 0 && buffer == NULL))
        return false;
    if (!begin_command(bus, command))
        return false;
    bus->dc->set(bus->dc->context, true);
    bool ok = length == 0 || bus->spi->read(bus->spi->context, buffer, length) == length;
    ili9341_bus_end(bus);
    return ok;
}
