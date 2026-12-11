#include <stdio.h>
#include <string.h>

#include "itidy_terminal_escape.h"

static int fail(const char *message)
{
    printf("FAIL: %s\n", message);
    return 1;
}

int main(void)
{
    char input[256];
    char output[766];
    char too_small[765];
    int i;

    memset(input, ' ', 255);
    input[255] = '\0';

    if (!itidy_escape_terminal_value(input, output, sizeof(output)))
        return fail("255-space worst case should fit");
    if (strlen(output) != 765)
        return fail("255 spaces should encode to 765 bytes");
    if (strncmp(output, "\\20\\20\\20", 9) != 0)
        return fail("space encoding");
    if (itidy_escape_terminal_value(input, too_small,
                                    sizeof(too_small)))
        return fail("missing terminator must be detected");
    if (!itidy_escape_terminal_value("\"A\\B", output, sizeof(output)))
        return fail("quotes and backslash should fit");
    if (strcmp(output, "\\22A\\5CB") != 0)
        return fail("quote/backslash encoding");

    for (i = 0; i < 255; i++)
        input[i] = (char)(i + 1);
    input[255] = '\0';
    if (!itidy_escape_terminal_value(input, output, sizeof(output)))
        return fail("255 byte mixed input should fit");

    printf("All terminal escape tests passed\n");
    return 0;
}
