#ifndef ITIDY_TERMINAL_RESULT_H
#define ITIDY_TERMINAL_RESULT_H

#include <exec/types.h>
#include "layout_processor.h"

BOOL itidy_format_terminal_result(char *buffer, UWORD buffer_size,
                                  const char *target,
                                  const iTidy_ProcessResult *result,
                                  int rc, const char *reason);

BOOL itidy_format_terminal_result_fallback(
    char *buffer, UWORD buffer_size,
    const iTidy_ProcessResult *result, int rc);

void itidy_print_preflight_result(const char *target,
                                  int rc, const char *reason);

#endif
