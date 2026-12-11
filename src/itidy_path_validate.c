#include <string.h>

#include "itidy_path_validate.h"

int itidy_copy_normalized_path(const char *source,
                               char *destination,
                               size_t destination_size)
{
    size_t read_index;
    size_t write_index;

    if (!source || !destination || destination_size == 0)
        return 0;

    if (strlen(source) >= destination_size)
        return 0;

    read_index = 0;
    write_index = 0;
    while (source[read_index] != '\0')
    {
        if (source[read_index] == ':')
        {
            destination[write_index++] = source[read_index++];
            while (source[read_index] == '/')
                read_index++;
        }
        else if (source[read_index] == '/' &&
                 source[read_index + 1] == '/')
        {
            read_index++;
        }
        else
        {
            destination[write_index++] = source[read_index++];
        }
    }

    destination[write_index] = '\0';
    return 1;
}

int itidy_join_path(const char *parent,
                    const char *component,
                    char *destination,
                    size_t destination_size)
{
    size_t parent_length;
    size_t component_length;
    size_t separator_length;

    if (!parent || !component || !destination || destination_size == 0)
        return 0;

    parent_length = strlen(parent);
    component_length = strlen(component);
    separator_length =
        (parent_length > 0 &&
         parent[parent_length - 1] != ':' &&
         parent[parent_length - 1] != '/') ? 1UL : 0UL;

    if (parent_length + separator_length + component_length >=
        destination_size)
    {
        return 0;
    }

    memcpy(destination, parent, parent_length);
    if (separator_length)
        destination[parent_length++] = '/';
    memcpy(destination + parent_length, component, component_length);
    destination[parent_length + component_length] = '\0';
    return 1;
}

int itidy_append_path_suffix(const char *source,
                             const char *suffix,
                             char *destination,
                             size_t destination_size)
{
    size_t source_length;
    size_t suffix_length;

    if (!source || !suffix || !destination || destination_size == 0)
        return 0;

    source_length = strlen(source);
    suffix_length = strlen(suffix);
    if (source_length + suffix_length >= destination_size)
        return 0;

    memcpy(destination, source, source_length);
    memcpy(destination + source_length, suffix, suffix_length);
    destination[source_length + suffix_length] = '\0';
    return 1;
}

int itidy_build_info_path(const char *path,
                          char *destination,
                          size_t destination_size)
{
    size_t path_length;

    if (!path)
        return 0;

    path_length = strlen(path);
    if (path_length > 0 && path[path_length - 1] == ':')
        return itidy_append_path_suffix(path, "Disk.info",
                                        destination, destination_size);

    return itidy_append_path_suffix(path, ".info",
                                    destination, destination_size);
}

int itidy_build_disk_object_path(const char *path,
                                 char *destination,
                                 size_t destination_size)
{
    size_t path_length;

    if (!path)
        return 0;

    path_length = strlen(path);
    if (path_length > 0 && path[path_length - 1] == ':')
        return itidy_append_path_suffix(path, "Disk",
                                        destination, destination_size);

    return itidy_copy_normalized_path(path, destination, destination_size);
}
