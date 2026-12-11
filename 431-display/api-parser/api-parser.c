#include "api-parser/api-parser.h"

#include <string.h>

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
