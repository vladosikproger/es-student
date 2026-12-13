#pragma once

#include <stdbool.h>
#include <stdint.h>

#define STDIO_TEXT_PROTOCOL_LINE_SIZE 128
#define STDIO_TEXT_PROTOCOL_MAX_ARGS 8

typedef struct {
    const char *name;
    uint32_t argc;
    const char *argv[STDIO_TEXT_PROTOCOL_MAX_ARGS];
    bool truncated; /* More than 127 input bytes or eight arguments. */
    bool malformed; /* Invalid quoting or escaping. */
    const char *tail; /* Kept for ABI/source compatibility with 4.3.3. */
} command_t;

void stdio_text_protocol_init(void);
const command_t *stdio_text_protocol_handle(void);
const command_t *stdio_text_protocol_handle_with_tail(void);
