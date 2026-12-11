#ifndef ITIDY_AREXX_COMMANDS_H
#define ITIDY_AREXX_COMMANDS_H

#include <stddef.h>

#define ITIDY_AREXX_COMMAND_MAX 512
#define ITIDY_AREXX_RESULT_MAX 2048

int itidy_arexx_dispatch(const char *command, char *result,
                         size_t result_size, int *quit);

#endif
