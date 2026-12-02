#include "bme280-model.h"
#include <string.h>

// Deliberately not instantaneous: a forced conversion completes after 7.5 ms.
static void refresh(bme280_model_t *model)
{
    if (model->resetting && !model->freeze_reset &&
        model->now_us >= model->reset_finish_us)
    {
        model->resetting = false;
        model->regs[0xF3] &= (uint8_t)~0x01u;
    }

    if (model->measuring && !model->freeze_measurement &&
        model->now_us >= model->measurement_finish_us)
    {
        model->measuring = false;
        model->regs[0xF3] &= (uint8_t)~0x08u;
        model->regs[0xF4] &= (uint8_t)~0x03u;
        ++model->sample_count;
        const uint32_t pressure = model->use_reference_sample
            ? 415148u : 318000u + model->sample_count * 20u;
        const uint32_t temperature = model->use_reference_sample
            ? 519888u : 552000u + model->sample_count * 35u;
        const uint16_t humidity = model->use_reference_sample
            ? model->reference_humidity
            : (uint16_t)(20400u + model->sample_count * 53u);
        model->regs[0xF7] = (uint8_t)(pressure >> 12);
        model->regs[0xF8] = (uint8_t)(pressure >> 4);
        model->regs[0xF9] = (uint8_t)(pressure << 4);
        model->regs[0xFA] = (uint8_t)(temperature >> 12);
        model->regs[0xFB] = (uint8_t)(temperature >> 4);
        model->regs[0xFC] = (uint8_t)(temperature << 4);
        model->regs[0xFD] = (uint8_t)(humidity >> 8);
        model->regs[0xFE] = (uint8_t)humidity;
    }
}

uint64_t model_time_us(void *ctx)
{
    bme280_model_t *model = ctx;
    model->now_us += 125;
    refresh(model);
    return model->now_us;
}

bool model_read(void *ctx, uint8_t reg, uint8_t *buffer, size_t length)
{
    bme280_model_t *model = ctx;
    ++model->calls;
    model->now_us += 125;
    refresh(model);
    if (model->fail_read || length == 0 || length > 256u - reg)
        return false;
    if (reg == 0xE1 && model->fail_next_calibration_read)
    {
        model->fail_next_calibration_read = false;
        return false;
    }
    if (reg == 0xF7 && model->fail_next_data_read)
    {
        model->fail_next_data_read = false;
        return false;
    }
    memcpy(buffer, model->regs + reg, length);
    return true;
}

bool model_write(void *ctx, uint8_t reg, const uint8_t *data, size_t size)
{
    bme280_model_t *model = ctx;
    ++model->writes;
    model->now_us += 125;
    refresh(model);
    if (model->fail_write || data == NULL || size == 0 || size > 256u - reg)
        return false;
    memcpy(model->regs + reg, data, size);
    if (reg == 0xE0 && data[0] == 0xB6)
    {
        model->resetting = true;
        model->reset_finish_us = model->now_us + 1500;
        model->regs[0xF3] = 0x01;
        model->regs[0xF2] = 0x00;
        model->regs[0xF4] = 0x00;
        model->regs[0xF5] = 0x00;
        model->measuring = false;
    }
    if (reg == 0xF4 && (data[0] & 0x03u) == 0x01u)
    {
        model->measuring = true;
        model->measurement_finish_us = model->now_us + 7500;
        model->regs[0xF3] |= 0x08;
    }
    return true;
}

void model_log(void *ctx, const char *message)
{
    bme280_model_t *model = ctx;
    ++model->log_calls;
    strncpy(model->last_log, message, sizeof(model->last_log) - 1);
    model->last_log[sizeof(model->last_log) - 1] = '\0';
}

// Manufacturer-reference calibration set from practice 4.2.3.
static void set_le16(bme280_model_t *model, unsigned addr, uint16_t value)
{
    model->regs[addr] = (uint8_t)value;
    model->regs[addr + 1] = (uint8_t)(value >> 8);
}

void model_seed_calibration(bme280_model_t *model)
{
    set_le16(model, 0x88, 27504);
    set_le16(model, 0x8A, 26435);
    set_le16(model, 0x8C, (uint16_t)(int16_t)-1000);
    set_le16(model, 0x8E, 36477);
    set_le16(model, 0x90, (uint16_t)(int16_t)-10685);
    set_le16(model, 0x92, 3024);
    set_le16(model, 0x94, 2855);
    set_le16(model, 0x96, 140);
    set_le16(model, 0x98, (uint16_t)(int16_t)-7);
    set_le16(model, 0x9A, 15500);
    set_le16(model, 0x9C, (uint16_t)(int16_t)-14600);
    set_le16(model, 0x9E, 6000);
    model->regs[0xA1] = 75;
    set_le16(model, 0xE1, 362);
    model->regs[0xE3] = 0;
    model->regs[0xE4] = 300 >> 4;
    model->regs[0xE5] = (uint8_t)(((uint16_t)-50 & 0x000Fu) << 4) |
                        (uint8_t)(300 & 0x0F);
    model->regs[0xE6] = (uint8_t)(((uint16_t)-50 & 0x0FFFu) >> 4);
    model->regs[0xE7] = (uint8_t)(int8_t)-10;
    model->reference_humidity = 25000;
}
