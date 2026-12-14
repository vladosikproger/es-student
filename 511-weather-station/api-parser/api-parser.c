#include "api-parser/api-parser.h"
#include <string.h>

static bool digits(const char *text, size_t count, uint32_t *value)
{
    uint32_t number = 0;
    for (size_t i = 0; i < count; ++i)
    {
        if (text[i] < '0' || text[i] > '9')
            return false;
        number = number * 10u + (uint32_t)(text[i] - '0');
    }
    *value = number;
    return true;
}

bool api_parse_datetime(const command_t *command, clock_datetime_t *datetime)
{
    if (command == NULL || datetime == NULL || command->argc != 2 ||
        command->argv[0] == NULL || command->argv[1] == NULL ||
        strlen(command->argv[0]) != 10u || strlen(command->argv[1]) != 8u)
        return false;

    const char *date = command->argv[0];
    const char *time = command->argv[1];
    uint32_t year, month, day, hour, minute, second;
    if (date[4] != '-' || date[7] != '-' || time[2] != ':' || time[5] != ':' ||
        !digits(date, 4, &year) || !digits(date + 5, 2, &month) ||
        !digits(date + 8, 2, &day) || !digits(time, 2, &hour) ||
        !digits(time + 3, 2, &minute) || !digits(time + 6, 2, &second) ||
        month < 1u || month > 12u || day < 1u || day > 31u ||
        hour > 23u || minute > 59u || second > 59u)
        return false;
    *datetime = (clock_datetime_t){
        .year = (uint16_t)year, .month = (uint8_t)month, .day = (uint8_t)day,
        .hour = (uint8_t)hour, .minute = (uint8_t)minute,
        .second = (uint8_t)second,
    };
    return true; /* Calendar-day validation lives in clock_set(). */
}
