#include "api-callbacks.h"
#include "api/api-commands.h"
#include "api-parser/api-parser.h"
#include "clock/clock.h"
#include <inttypes.h>
#include <stdio.h>

static weather_t *current_weather;
void station_api_init(weather_t *weather) { current_weather = weather; }

static void version_command(const command_t *command)
{
    if (command->argc != 0) { puts("ERR_ARGS"); return; }
    puts("OK 511-weather-station");
}
static void measure_command(const command_t *command)
{
    if (command->argc != 0) { puts("ERR_ARGS"); return; }
    const weather_sample_t *sample = weather_get(current_weather);
    if (sample == NULL) { puts("ERR_SENSOR"); return; }
    const bool negative = sample->temperature_deci_c < 0;
    const int64_t signed_deci = (int64_t)sample->temperature_deci_c;
    const uint32_t magnitude = (uint32_t)(negative ? -signed_deci : signed_deci);
    printf("OK %s%" PRIu32 ".%" PRIu32 " C, %" PRIu32 " mm Hg, %" PRIu32 ".%" PRIu32 " %%RH\n",
           negative ? "-" : "", magnitude / 10u, magnitude % 10u,
           sample->pressure_mm_hg, sample->humidity_deci_pct / 10u,
           sample->humidity_deci_pct % 10u);
}
static void time_set_command(const command_t *command)
{
    clock_datetime_t requested;
    if (!api_parse_datetime(command, &requested) || !clock_set(&requested))
    { puts("ERR_ARGS"); return; }
    puts("OK");
}
const api_command_t api_commands[] = {
    {"version", "show firmware name", version_command},
    {"measure", "show last temperature, pressure and humidity", measure_command},
    {"time_set", "set date and time YYYY-MM-DD HH:MM:SS", time_set_command},
};
const uint32_t api_command_count = sizeof api_commands / sizeof api_commands[0];
