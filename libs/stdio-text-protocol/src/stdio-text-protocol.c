#include "stdio-text-protocol/stdio-text-protocol.h"

#include "pico/stdlib.h"
#include <stddef.h>
#include <stdio.h>

static char line_buffer[STDIO_TEXT_PROTOCOL_LINE_SIZE];
static uint32_t line_length;
static bool is_truncated;
static command_t current_command;

void stdio_text_protocol_init(void)
{
    line_length = 0;
    is_truncated = false;
}

static const command_t *poll_command(bool with_tail)
{
    int c = getchar_timeout_us(0);
    if (c == PICO_ERROR_TIMEOUT)
        return NULL;

    if (c == '\r' || c == '\n')
    {
        if (line_length == 0)
            return NULL;
        printf("\r\n");
        line_buffer[line_length] = '\0';
        current_command = (command_t){0};
        current_command.truncated = is_truncated;

        char *p = line_buffer;
        while (*p != '\0')
        {
            while (*p == ' ')
                ++p;
            if (*p == '\0')
                break;

            if (current_command.name == NULL)
                current_command.name = p;
            else if (current_command.argc < STDIO_TEXT_PROTOCOL_MAX_ARGS)
                current_command.argv[current_command.argc++] = p;
            else if (with_tail && current_command.tail == NULL)
                current_command.tail = p;
            else if (!with_tail)
                current_command.truncated = true;

            while (*p != '\0' && *p != ' ')
                ++p;

            if (*p == ' ')
            {
                /* Preserve the rest of the line after argument #4. */
                if (with_tail && current_command.argc == STDIO_TEXT_PROTOCOL_MAX_ARGS &&
                    current_command.tail == NULL)
                {
                    *p++ = '\0';
                    while (*p == ' ')
                        ++p;
                    if (*p != '\0')
                        current_command.tail = p;
                    break;
                }
                *p++ = '\0';
            }
        }

        line_length = 0;
        is_truncated = false;
        /* An all-spaces line must not reach api_handle with a NULL name. */
        return current_command.name != NULL ? &current_command : NULL;
    }

    if (c == '\b' || c == 0x7F)
    {
        if (line_length > 0)
        {
            --line_length;
            is_truncated = false;
            printf("\b \b");
        }
        return NULL;
    }

    if (c >= 32 && c <= 126)
    {
        if (line_length < STDIO_TEXT_PROTOCOL_LINE_SIZE - 1)
        {
            line_buffer[line_length++] = (char)c;
            putchar(c);
        }
        else
            is_truncated = true;
    }
    return NULL;
}

const command_t *stdio_text_protocol_handle(void)
{
    return poll_command(false);
}

const command_t *stdio_text_protocol_handle_with_tail(void)
{
    return poll_command(true);
}
