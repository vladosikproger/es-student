#include "api/api.h"
#include "api-callbacks.h"
#include "platform/platform.h"
#include "middleware/middleware.h"
#include "ui/ui.h"
#include <stdio.h>

int main(void)
{
    pif_t *pif = platform_init();
    middleware_t *middleware = middleware_init(pif);

    /* The ILI9341 is initialized in middleware_init. */
    ui_bands(&middleware->display);
    ui_es(&middleware->display);

    api_init(middleware);
    stdio_text_protocol_init();

    while (1)
    {
        const command_t *command = stdio_text_protocol_handle();
        if (command != NULL)
        {
            if (command->malformed && !command->truncated)
                puts("ERR_ARGS");
            else
                api_handle(command);
        }
    }
}
