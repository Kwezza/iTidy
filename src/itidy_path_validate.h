#ifndef ITIDY_PATH_VALIDATE_H
#define ITIDY_PATH_VALIDATE_H

#include <stddef.h>

#define ITIDY_PATH_CAPACITY 256

int itidy_copy_normalized_path(const char *source,
                               char *destination,
                               size_t destination_size);

int itidy_join_path(const char *parent,
                    const char *component,
                    char *destination,
                    size_t destination_size);

int itidy_append_path_suffix(const char *source,
                             const char *suffix,
                             char *destination,
                             size_t destination_size);

int itidy_build_info_path(const char *path,
                          char *destination,
                          size_t destination_size);

int itidy_build_disk_object_path(const char *path,
                                 char *destination,
                                 size_t destination_size);

#endif
