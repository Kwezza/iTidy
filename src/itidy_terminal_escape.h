#ifndef ITIDY_TERMINAL_ESCAPE_H
#define ITIDY_TERMINAL_ESCAPE_H

#include <exec/types.h>
#include <stddef.h>

BOOL itidy_escape_terminal_value(const char *input, char *output,
                                 size_t output_size);

#endif
