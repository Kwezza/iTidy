#include "itidy_terminal_escape.h"

BOOL itidy_escape_terminal_value(const char *input, char *output,
                                 size_t output_size)
{
    const unsigned char hex[] = "0123456789ABCDEF";
    size_t used = 0;

    if (!output || output_size == 0)
        return FALSE;
    output[0] = '\0';
    if (!input)
        return TRUE;

    while (*input)
    {
        unsigned char c = (unsigned char)*input++;
        if ((c >= 0x21 && c <= 0x7e) && c != '"' && c != '\\')
        {
            if (used + 2 > output_size)
            {
                output[used] = '\0';
                return FALSE;
            }
            output[used++] = (char)c;
        }
        else
        {
            if (used + 4 > output_size)
            {
                output[used] = '\0';
                return FALSE;
            }
            output[used++] = '\\';
            output[used++] = (char)hex[(c >> 4) & 0x0f];
            output[used++] = (char)hex[c & 0x0f];
        }
    }
    output[used] = '\0';
    return TRUE;
}
