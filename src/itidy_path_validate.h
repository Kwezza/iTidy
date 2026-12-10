#ifndef ITIDY_PATH_VALIDATE_H
#define ITIDY_PATH_VALIDATE_H

#include <stddef.h>

int itidy_copy_normalized_path(const char *source,
                               char *destination,
                               size_t destination_size);

#endif
