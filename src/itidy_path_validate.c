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
