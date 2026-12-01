#include "bme280-model.h"
#include <string.h>
bool model_read(void *ctx, uint8_t reg, uint8_t *buffer, size_t length)
{
    bme280_model_t *model = ctx;
    ++model->calls;
    if (model->fail_read || length == 0 || length > 256u - reg)
        return false;
    memcpy(buffer, model->regs + reg, length);
    return true;
}
void model_log(void *ctx, const char *message)
{
    bme280_model_t *model = ctx;
    ++model->log_calls;
    strncpy(model->last_log, message, sizeof(model->last_log) - 1);
    model->last_log[sizeof(model->last_log) - 1] = '\0';
}
