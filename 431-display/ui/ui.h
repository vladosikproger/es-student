#pragma once

#include <stdbool.h>
#include "mif/display-mif.h"

/* Show three vertical RGB bars across the complete panel. */
bool ui_bands(const display_mif_t *display);

/* Draw a website and course name on top of the RGB bands. */
bool ui_es(const display_mif_t *display);
