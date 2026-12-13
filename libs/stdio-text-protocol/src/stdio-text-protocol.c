#include "stdio-text-protocol/stdio-text-protocol.h"

#include "pico/stdlib.h"
#include <stddef.h>
#include <stdio.h>

static char line_buffer[STDIO_TEXT_PROTOCOL_LINE_SIZE];
static uint32_t line_length;
static bool line_overflow;
static command_t current_command;

void stdio_text_protocol_init(void)
{
    line_length = 0;
    line_overflow = false;
}

/* Parse in place: the write cursor never runs ahead of the read cursor.
 * A quoted argument is unescaped, preserving spaces and recognizing \\" and \\\\.
 * A closing quote must be followed by whitespace or the end of the line. */
static void parse_line(void)
{
    current_command = (command_t){0};
    current_command.truncated = line_overflow;
    char *read = line_buffer;
    char *write = line_buffer;

    while (*read != '\0')
    {
        while (*read == ' ')
            ++read;
        if (*read == '\0')
            break;

        bool quoted = (*read == '"');
        if (quoted)
            ++read;
        char *token = write;
        bool closed = !quoted;
        while (*read != '\0')
        {
            if (quoted)
            {
                if (*read == '"')
                {
                    ++read;
                    closed = true;
                    break;
                }
                if (*read == '\\')
                {
                    ++read;
                    if (*read != '"' && *read != '\\')
                    {
                        current_command.malformed = true;
                        return;
                    }
                }
            }
            else if (*read == ' ')
                break;
            else if (*read == '"')
            {
                current_command.malformed = true;
                return;
            }
            *write++ = *read++;
        }
        if (!closed || (*read != '\0' && *read != ' '))
        {
            current_command.malformed = true;
            return;
        }
        /* Save the delimiter before writing NUL, because read and write may
         * point to the same byte for unquoted arguments. */
        bool has_separator = (*read == ' ');
        *write++ = '\0';
        if (has_separator)
            ++read;

        if (current_command.name == NULL)
            current_command.name = token;
        else if (current_command.argc < STDIO_TEXT_PROTOCOL_MAX_ARGS)
            current_command.argv[current_command.argc++] = token;
        else
            current_command.truncated = true;
    }
}

const command_t *stdio_text_protocol_handle(void)
{
    int c = getchar_timeout_us(0);
    if (c == PICO_ERROR_TIMEOUT)
        return NULL;

    if (c == '\r' || c == '\n')
    {
        if (line_length == 0 && !line_overflow)
            return NULL;

        printf("\r\n");
        line_buffer[line_length] = '\0';
        parse_line();
        line_length = 0;
        line_overflow = false;
        return current_command.name != NULL || current_command.truncated ||
                       current_command.malformed ? &current_command : NULL;
    }

    if (c == '\b' || c == 0x7F)
    {
        if (line_length > 0)
        {
            --line_length;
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
            line_overflow = true;
    }
    return NULL;
}

/* 4.3.4 uses quotes instead of the legacy "tail" argument. */
const command_t *stdio_text_protocol_handle_with_tail(void)
{
    return stdio_text_protocol_handle();
}
