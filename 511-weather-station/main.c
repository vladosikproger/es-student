#include "api/api.h"
#include "api-callbacks.h"
#include "clock/clock.h"
#include "middleware/middleware.h"
#include "platform/platform.h"
#include "stdio-text-protocol/stdio-text-protocol.h"
#include "ui/ui.h"
#include "weather/weather.h"
#include <stdio.h>
#include <string.h>

int main(void)
{
    pif_t *pif = platform_init();
    middleware_t *middleware = middleware_init(pif);
    if (middleware == NULL)
        return 1;

    weather_t weather;
    weather_init(&weather, &middleware->sensor);
    clock_init(&pif->time);
    station_api_init(&weather);
    stdio_text_protocol_init();

    ui_t ui = {0};
    bool screen_ready = middleware->screen_ready &&
                        ui_init(&ui, &middleware->display, "vladosikproger");

    /* No USB connection is required to begin measuring. */
    (void)weather_poll(&weather);
    if (screen_ready)
        (void)ui_draw_measurements(&ui, weather_get(&weather));

    uint64_t last_poll = pif->time.now_ms(pif->time.context);
    uint64_t last_clock_draw = last_poll;
    bool clock_changed = false;
    while (true)
    {
        /* Nonblocking, one character per iteration. */
        const command_t *command = stdio_text_protocol_handle();
        if (command != NULL)
        {
            if (command->malformed || command->truncated)
                puts("ERR_ARGS");
            else
            {
                                    bool set_clock = command->name != NULL &&
                                     strcmp(command->name, "time_set") == 0;
api_handle(command);
                if (set_clock) clock_changed = true;
            }
        }
        const uint64_t now = pif->time.now_ms(pif->time.context);
        if (now - last_poll >= 1000u)
        {
            last_poll = now;
            (void)weather_poll(&weather);
            if (screen_ready)
                (void)ui_draw_measurements(&ui, weather_get(&weather));
        }
        if (screen_ready && (now - last_clock_draw >= 1000u || clock_changed))
        {
            last_clock_draw = now;
            clock_changed = false;
            clock_datetime_t datetime;
            if (clock_get(&datetime))
            {
                char date[32], time[16];
                clock_format(&datetime, date, sizeof date, time, sizeof time);
                (void)ui_draw_clock(&ui, date, time);
            }
            else
                (void)ui_draw_clock(&ui, NULL, NULL);
        }
    }
}
