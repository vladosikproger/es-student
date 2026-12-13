#include "display/display-geometry.h"
#include "display/display.h"

#include <stddef.h>
#include <stdint.h>

/* A filled rectangle is either completely inside the screen or not drawn. */
bool display_frect(const display_mif_t *display,
                   uint16_t x, uint16_t y, uint16_t width, uint16_t height,
                   display_mif_color_t color)
{
    if (display == NULL || display->fill == NULL ||
        !display_contains(display, x, y, width, height))
        return false;

    return display->fill(display->context, x, y, width, height, color);
}

bool display_pixel(const display_mif_t *display,
                   uint16_t x, uint16_t y, display_mif_color_t color)
{
    return display_frect(display, x, y, 1, 1, color);
}

/* Inclusive endpoints, integer Bresenham algorithm. Validate both endpoints
 * before touching the framebuffer. A point is drawn as a 1x1 fill. */
bool display_line(const display_mif_t *display,
                  uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1,
                  display_mif_color_t color)
{
    if (display == NULL || display->fill == NULL ||
        !display_contains(display, x0, y0, 1, 1) ||
        !display_contains(display, x1, y1, 1, 1))
        return false;

    int32_t x = x0;
    int32_t y = y0;
    const int32_t end_x = x1;
    const int32_t end_y = y1;
    const int32_t dx = x > end_x ? x - end_x : end_x - x;
    const int32_t dy = y > end_y ? y - end_y : end_y - y;
    const int32_t sx = x < end_x ? 1 : -1;
    const int32_t sy = y < end_y ? 1 : -1;
    int32_t error = dx - dy;

    while (true)
    {
        if (!display_frect(display, (uint16_t)x, (uint16_t)y, 1, 1, color))
            return false;
        if (x == end_x && y == end_y)
            return true;

        const int32_t double_error = 2 * error;
        if (double_error > -dy)
        {
            error -= dy;
            x += sx;
        }
        if (double_error < dx)
        {
            error += dx;
            y += sy;
        }
    }
}

/* Outline: horizontal edges include corners; vertical edges exclude corners
 * (so corners are not written twice). Single-pixel width/height is filled. */
bool display_rect(const display_mif_t *display,
                  uint16_t x, uint16_t y, uint16_t width, uint16_t height,
                  display_mif_color_t color)
{
    if (display == NULL || display->fill == NULL ||
        !display_contains(display, x, y, width, height))
        return false;

    if (width == 1 || height == 1)
        return display_frect(display, x, y, width, height, color);

    const uint16_t bottom = (uint16_t)((uint32_t)y + height - 1);
    const uint16_t right = (uint16_t)((uint32_t)x + width - 1);

    if (!display_frect(display, x, y, width, 1, color) ||
        !display_frect(display, x, bottom, width, 1, color))
        return false;

    if (height > 2)
    {
        const uint16_t inner_y = (uint16_t)(y + 1);
        const uint16_t inner_height = (uint16_t)(height - 2);
        if (!display_frect(display, x, inner_y, 1, inner_height, color) ||
            !display_frect(display, right, inner_y, 1, inner_height, color))
            return false;
    }
    return true;
}
