#include "ui/ui.h"
#include "display/display-geometry.h"
#include "display/display-text.h"

#include <stddef.h>

bool ui_bands(const display_mif_t *display)
{
    if (display == NULL || display->fill == NULL ||
        display->width < 3 || display->height == 0)
        return false;

    const uint16_t band = display->width / 3;
    if (!display_frect(display, 0, 0, band, display->height, 0xFF0000))
        return false;
    if (!display_frect(display, band, 0, band, display->height, 0x00FF00))
        return false;
    return display_frect(display, (uint16_t)(2 * band), 0,
                         (uint16_t)(display->width - 2 * band), display->height,
                         0x0000FF);
}

/* Built-in startup label: website and the Embedded Systems course.
 * Cyrillic text is stored in UTF-8 and decoded by display-text.c. */
bool ui_es(const display_mif_t *display)
{
    if (display == NULL || display->write == NULL || display->fill == NULL)
        return false;

    return display_frect(display, 0, 0, display->width, 45, 0x000000) &&
           disp_text(display, 5, 5, 0xFFFFFF, 0x000000, "es.ant-lab.ru") &&
           disp_text(display, 5, 24, 0xFFFFFF, 0x000000, "Встраиваемые системы");
}
