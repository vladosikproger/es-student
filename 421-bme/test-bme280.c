#include "bme280-driver.h"
#include "bme280-model.h"
#include <stdio.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #expr); return 1; \
} } while (0)

static bme280_model_t model;
static bme280_t sensor;

static void setup(uint8_t id)
{
    memset(&model, 0, sizeof(model));
    model.regs[0xD0] = id;
    memset(&sensor, 0, sizeof(sensor));
    sensor.interface = &model;
    sensor.read = model_read;
    sensor.log = model_log;
}

static int test_init(void)
{
    setup(0x60);
    CHECK(bme280_init(&sensor) == BME280_OK);
    CHECK(sensor._init && !sensor.ready);
    CHECK(model.calls == 1 && model.log_calls == 0);
    CHECK(bme280_init(&sensor) == BME280_OK);
    CHECK(sensor._init);
    model.fail_read = true;
    CHECK(bme280_init(&sensor) == BME280_IO_ERROR);
    CHECK(!sensor._init && !sensor.ready);
    CHECK(model.log_calls == 1);
    CHECK(strcmp(model.last_log, "Не удалось прочитать регистр ID") == 0);
    model.fail_read = false;
    CHECK(bme280_init(&sensor) == BME280_OK);
    CHECK(sensor._init);
    return 0;
}

static int test_wrong_id(void)
{
    setup(0x00);
    CHECK(bme280_init(&sensor) == BME280_WRONG_DEVICE);
    CHECK(!sensor._init && !sensor.ready);
    CHECK(model.log_calls == 0);
    CHECK(model.calls == 1);
    return 0;
}

static int test_check_id(void)
{
    setup(0x60);
    CHECK(bme280_init(&sensor) == BME280_OK);
    CHECK(bme280_check_id(&sensor) == BME280_OK);
    model.regs[0xD0] = 0x58;
    CHECK(bme280_check_id(&sensor) == BME280_WRONG_DEVICE);
    CHECK(sensor._init);
    model.fail_read = true;
    CHECK(bme280_check_id(&sensor) == BME280_IO_ERROR);
    CHECK(bme280_check_id(NULL) == BME280_BAD_ARGUMENT);
    return 0;
}

static int test_read_id(void)
{
    setup(0x60);
    CHECK(bme280_init(&sensor) == BME280_OK);
    uint8_t values[3] = {0xEE, 0xEE, 0xEE};
    model.regs[0xD1] = 0xA5;
    CHECK(bme280_read_reg(&sensor, 0xD0, values, 2) == BME280_OK);
    CHECK(values[0] == 0x60 && values[1] == 0xA5 && values[2] == 0xEE);
    CHECK(bme280_read_reg(&sensor, 0xFF, values, 2) == BME280_BAD_ARGUMENT);
    CHECK(bme280_read_reg(&sensor, 0xD0, values, 0) == BME280_BAD_ARGUMENT);
    CHECK(bme280_read_reg(&sensor, 0xD0, NULL, 1) == BME280_BAD_ARGUMENT);
    model.fail_read = true;
    CHECK(bme280_read_reg(&sensor, 0xD0, values, 1) == BME280_IO_ERROR);
    CHECK(sensor._init && !sensor.ready);
    CHECK(bme280_write_reg(&sensor, 0xF5, 0x00) == BME280_UNIMPLEMENTED);
    CHECK(bme280_measure_raw(&sensor, (bme280_raw_t *)values) == BME280_UNIMPLEMENTED);
    return 0;
}

static int test_read_before_init(void)
{
    setup(0x60);
    uint8_t byte = 0xEE;
    CHECK(bme280_read_reg(&sensor, 0xD0, &byte, 1) == BME280_NOT_INITIALIZED);
    CHECK(byte == 0xEE && model.calls == 0);
    CHECK(bme280_check_id(&sensor) == BME280_NOT_INITIALIZED);
    CHECK(bme280_init(NULL) == BME280_BAD_ARGUMENT);
    CHECK(bme280_read_reg(NULL, 0xD0, &byte, 1) == BME280_BAD_ARGUMENT);
    CHECK(bme280_write_reg(&sensor, 0xF5, 0) == BME280_NOT_INITIALIZED);
    CHECK(bme280_measure_raw(&sensor, NULL) == BME280_NOT_INITIALIZED);
    CHECK(bme280_measure(&sensor, NULL) == BME280_NOT_INITIALIZED);
    return 0;
}

int main(int argc, char **argv)
{
    if (argc != 2) { fputs("Provide scenario name\n", stderr); return 2; }
    if (!strcmp(argv[1], "init")) return test_init();
    if (!strcmp(argv[1], "init-wrong-device")) return test_wrong_id();
    if (!strcmp(argv[1], "check-id")) return test_check_id();
    if (!strcmp(argv[1], "read-id")) return test_read_id();
    if (!strcmp(argv[1], "read-before-init")) return test_read_before_init();
    fprintf(stderr, "Unknown test: %s\n", argv[1]);
    return 2;
}
