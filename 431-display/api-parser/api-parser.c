#include "api-parser/api-parser.h"

#include <string.h>
#include <stdint.h>

static int color_hex_digit(char c)
{
    if (c >= '0' && c <= '9')
        return c - '0';
    if (c >= 'a' && c <= 'f')
        return c - 'a' + 10;
    if (c >= 'A' && c <= 'F')
        return c - 'A' + 10;
    return -1;
}

/* Accept precisely 0xRRGGBB; reject bare FFEEDD and extra characters. */

/* Coordinates are unsigned decimal numbers in [0, 65535]. Out-of-screen
 * values in this range are syntactically valid and become ERR_DISPLAY later. */
static bool coordinate(const char *arg, uint16_t *value)
{
    if (arg == NULL || value == NULL || *arg == '\0')
        return false;

    uint32_t result = 0;
    for (const char *p = arg; *p != '\0'; ++p)
    {
        if (*p < '0' || *p > '9')
            return false;
        result = result * 10u + (uint32_t)(*p - '0');
        if (result > UINT16_MAX)
            return false;
    }
    *value = (uint16_t)result;
    return true;
}

static bool color(const char *arg, display_mif_color_t *value)
{
    if (arg == NULL || value == NULL || strlen(arg) != 8 ||
        arg[0] != '0' || arg[1] != 'x')
        return false;

    uint32_t rgb = 0;
    for (unsigned i = 2; i < 8; ++i)
    {
        const int digit = color_hex_digit(arg[i]);
        if (digit < 0)
            return false;
        rgb = (rgb << 4) | (uint32_t)digit;
    }
    *value = rgb;
    return true;
}

bool api_parse_backlight(const command_t *command, bool *enabled)
{
    if (command == NULL || enabled == NULL || command->argc != 1)
        return false;

    const char *arg = command->argv[0];
    if (arg == NULL || (strcmp(arg, "0") != 0 && strcmp(arg, "1") != 0))
        return false;

    *enabled = arg[0] == '1';
    return true;
}

bool api_parse_screen(const command_t *command, display_mif_color_t *rgb)
{
    if (command == NULL || command->argc != 1)
        return false;
    return color(command->argv[0], rgb);
}


bool api_parse_pixel(const command_t *command,
                     uint16_t *x, uint16_t *y, display_mif_color_t *rgb)
{
    if (command == NULL || command->truncated || command->argc != 3 ||
        command->tail != NULL)
        return false;

    return coordinate(command->argv[0], x) &&
           coordinate(command->argv[1], y) &&
           color(command->argv[2], rgb);
}

/* Text/shape protocol 4.3.4 supports at least five arguments in argv.
 * Geometric bounds remain the responsibility of the drawing library. */
bool api_parse_shape(const command_t *command,
                     uint16_t *x, uint16_t *y, uint16_t *a, uint16_t *b,
                     display_mif_color_t *rgb)
{
    if (command == NULL || command->truncated || command->malformed ||
        command->argc != 5)
        return false;

    return coordinate(command->argv[0], x) &&
           coordinate(command->argv[1], y) &&
           coordinate(command->argv[2], a) &&
           coordinate(command->argv[3], b) &&
           color(command->argv[4], rgb);
}

bool api_parse_text(const command_t *command,
                    uint16_t *x, uint16_t *y,
                    display_mif_color_t *fg, display_mif_color_t *bg,
                    const char **text)
{
    if (command == NULL || command->truncated || command->malformed ||
        command->argc != 5 || text == NULL)
        return false;

    if (!coordinate(command->argv[0], x) ||
        !coordinate(command->argv[1], y) ||
        !color(command->argv[2], fg) ||
        !color(command->argv[3], bg) ||
        command->argv[4] == NULL || command->argv[4][0] == '\0')
        return false;

    *text = command->argv[4];
    return true;
}
