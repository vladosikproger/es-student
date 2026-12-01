#include "bme280-driver.h"
#include "bme280-regs.h"

enum { RESET_STARTUP_US = 2000, READY_TIMEOUT_US = 20000 };

static bme280_status_t check_id(bme280_t *sensor)
{
    uint8_t id = 0;
    if (!sensor->read(sensor->interface, REG_ID, &id, 1))
        return BME280_IO_ERROR;
    return id == CHIP_ID ? BME280_OK : BME280_WRONG_DEVICE;
}

static bool write_byte(bme280_t *sensor, uint8_t reg, uint8_t value)
{
    return sensor->write(sensor->interface, reg, &value, 1);
}

// Wait for reset to finish or for a forced measurement to return to sleep.
// Both the polling period and the final result are bounded by one deadline.
static bme280_status_t wait_ready(bme280_t *sensor, bool resetting)
{
    const uint64_t start = sensor->time_us(sensor->interface);
    if (resetting)
    {
        while (sensor->time_us(sensor->interface) - start < RESET_STARTUP_US)
        {
        }
    }

    while (sensor->time_us(sensor->interface) - start < READY_TIMEOUT_US)
    {
        uint8_t regs[2] = {0};
        if (!sensor->read(sensor->interface, REG_STATUS,
                          regs, resetting ? 1u : 2u))
            return BME280_IO_ERROR;

        if (sensor->time_us(sensor->interface) - start >= READY_TIMEOUT_US)
            break;

        if (resetting ? !(regs[0] & STATUS_IM_UPDATE)
                      : !(regs[0] & STATUS_MEASURING) && !(regs[1] & MODE_MASK))
            return BME280_OK;
    }

    if (sensor->log != NULL)
        sensor->log(sensor->interface, resetting
                    ? "Истекло время ожидания после сброса"
                    : "Истекло время ожидания измерения");
    return BME280_TIMEOUT;
}

bme280_status_t bme280_init(bme280_t *sensor)
{
    if (sensor == NULL)
        return BME280_BAD_ARGUMENT;

    // An unsuccessful re-init must never leave stale readiness flags set.
    sensor->_init = false;
    sensor->ready = false;
    if (sensor->read == NULL || sensor->write == NULL || sensor->time_us == NULL)
        return BME280_BAD_ARGUMENT;

    bme280_status_t status = check_id(sensor);
    if (status == BME280_IO_ERROR && sensor->log != NULL)
        sensor->log(sensor->interface, "Не удалось прочитать регистр ID");
    if (status != BME280_OK)
        return status;

    if (!write_byte(sensor, REG_RESET, SOFT_RESET))
        return BME280_IO_ERROR;
    status = wait_ready(sensor, true);
    if (status != BME280_OK)
        return status;

    // Forced mode will be selected by bme280_measure_raw(), not by init.
    if (!write_byte(sensor, REG_CONFIG, 0x00) ||
        !write_byte(sensor, REG_CTRL_HUM, OSRS_X1) ||
        !write_byte(sensor, REG_CTRL_MEAS, CTRL_MEAS_X1))
        return BME280_IO_ERROR;

    sensor->_init = true;
    sensor->ready = true;
    return BME280_OK;
}

bme280_status_t bme280_check_id(bme280_t *sensor)
{
    if (sensor == NULL)
        return BME280_BAD_ARGUMENT;
    if (!sensor->_init)
        return BME280_NOT_INITIALIZED;
    if (sensor->read == NULL)
        return BME280_BAD_ARGUMENT;
    return check_id(sensor);
}

bme280_status_t bme280_read_reg(bme280_t *sensor, uint8_t reg,
                                uint8_t *buffer, size_t length)
{
    if (sensor == NULL)
        return BME280_BAD_ARGUMENT;
    if (!sensor->_init)
        return BME280_NOT_INITIALIZED;
    if (sensor->read == NULL || buffer == NULL || length == 0 ||
        length > (size_t)(0x100u - reg))
        return BME280_BAD_ARGUMENT;
    return sensor->read(sensor->interface, reg, buffer, length)
        ? BME280_OK : BME280_IO_ERROR;
}

bme280_status_t bme280_write_reg(bme280_t *sensor, uint8_t reg, uint8_t value)
{
    if (sensor == NULL)
        return BME280_BAD_ARGUMENT;
    if (!sensor->_init)
        return BME280_NOT_INITIALIZED;
    if (sensor->write == NULL)
        return BME280_BAD_ARGUMENT;
    // External writes invalidate our knowledge of configuration.
    sensor->ready = false;
    return write_byte(sensor, reg, value) ? BME280_OK : BME280_IO_ERROR;
}

static uint32_t read_adc20(const uint8_t *bytes)
{
    return ((uint32_t)bytes[0] << 12) |
           ((uint32_t)bytes[1] << 4) |
           ((uint32_t)bytes[2] >> 4);
}

bme280_status_t bme280_measure_raw(bme280_t *sensor, bme280_raw_t *out)
{
    if (sensor == NULL)
        return BME280_BAD_ARGUMENT;
    if (!sensor->_init)
        return BME280_NOT_INITIALIZED;
    if (out == NULL || !sensor->ready || sensor->read == NULL ||
        sensor->write == NULL || sensor->time_us == NULL)
        return BME280_BAD_ARGUMENT;

    // If any I/O or the deadline fails, the old sample must remain intact.
    sensor->ready = false;
    if (!write_byte(sensor, REG_CTRL_MEAS, CTRL_MEAS_X1 | MODE_FORCED))
        return BME280_IO_ERROR;

    bme280_status_t status = wait_ready(sensor, false);
    if (status != BME280_OK)
        return status;

    uint8_t buffer[8];
    if (!sensor->read(sensor->interface, REG_DATA, buffer, sizeof(buffer)))
        return BME280_IO_ERROR;

    *out = (bme280_raw_t){
        .pressure = read_adc20(buffer),
        .temperature = read_adc20(buffer + 3),
        .humidity = (uint16_t)(((uint16_t)buffer[6] << 8) | buffer[7]),
    };
    sensor->ready = true;
    return BME280_OK;
}

// The compensation equations and calibration reading belong to 4.2.3.
bme280_status_t bme280_measure(bme280_t *sensor, bme280_sample_t *out)
{
    if (sensor == NULL)
        return BME280_BAD_ARGUMENT;
    if (!sensor->_init)
        return BME280_NOT_INITIALIZED;
    if (out == NULL)
        return BME280_BAD_ARGUMENT;
    return BME280_UNIMPLEMENTED;
}
