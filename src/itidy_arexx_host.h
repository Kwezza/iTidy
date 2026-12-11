#ifndef ITIDY_AREXX_HOST_H
#define ITIDY_AREXX_HOST_H

#include <exec/types.h>

#define ITIDY_AREXX_PORT_NAME_SIZE 64

BOOL itidy_arexx_start(const char *name, const char **error);
ULONG itidy_arexx_signal(void);
BOOL itidy_arexx_handle(void);
void itidy_arexx_stop(void);

#endif
