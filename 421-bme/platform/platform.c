#include "platform/platform.h"
#include "hardware/i2c.h"
#include "pico/stdlib.h"
#include <stdio.h>

enum { I2C_TIMEOUT_US = 30000, BUS_BAUD = 100000 };

void platform_init(void)
{
    stdio_init_all();
    i2c_init(i2c0, BUS_BAUD);
    gpio_disable_pulls(8);
    gpio_set_function(8, GPIO_FUNC_I2C); // SDA, physically pin 11
    gpio_disable_pulls(9);
    gpio_set_function(9, GPIO_FUNC_I2C); // SCL, physically pin 12
}

bool platform_bme_read(void *interface, uint8_t reg,
                       uint8_t *buffer, size_t length)
{
    if (interface == NULL || buffer == NULL || length == 0 || length > 256u)
        return false;
    const platform_bme_bus_t *bus = interface;
    absolute_time_t deadline = make_timeout_time_us(I2C_TIMEOUT_US);
    // Point to the register. true = do not send STOP (repeated START follows).
    if (i2c_write_blocking_until(i2c0, bus->address, &reg, 1, true, deadline) != 1)
        return false;
    return i2c_read_blocking_until(i2c0, bus->address,
                                   buffer, length, false, deadline) == (int)length;
}

void platform_bme_log(void *interface, const char *message)
{
    (void)interface;
    puts(message);
}
