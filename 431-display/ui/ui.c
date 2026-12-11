#include "ui/ui.h"

#include <stddef.h>

bool ui_bands(const display_mif_t *display)
{
    if (display == NULL || display->fill == NULL ||
        display->width < 3 || display->height == 0)
        return false;

    const uint16_t band = display->width / 3;
    if (!display->fill(display->context, 0, 0, band, display->height, 0xFF0000))
        return false;
    if (!display->fill(display->context, band, 0, band, display->height, 0x00FF00))
        return false;
    return display->fill(display->context, (uint16_t)(2 * band), 0,
                         (uint16_t)(display->width - 2 * band), display->height,
                         0x0000FF);
}
