#include <stdio.h>
#include <string.h>

#include "../itidy_path_validate.h"

static int failures = 0;

static void expect_true(const char *name, int condition)
{
    if (!condition)
    {
        fprintf(stderr, "FAIL: %s\n", name);
        failures++;
    }
}

int main(void)
{
    char exact[256];
    char boundary[256];
    char untouched[8];
    char normalized[64];
    char source[256];
    int i;

    for (i = 0; i < 255; i++)
        source[i] = 'A';
    source[255] = '\0';

    expect_true("exact storage boundary fits",
                itidy_copy_normalized_path(source, exact,
                                           sizeof(exact)));
    expect_true("exact storage boundary is complete",
                strlen(exact) == 255);

    memset(boundary, 0x7f, sizeof(boundary));
    expect_true("one-byte-over boundary is rejected",
                !itidy_copy_normalized_path(source, boundary, 255));
    expect_true("overlong rejection leaves destination untouched",
                boundary[0] == 0x7f);

    strcpy(untouched, "marker");
    expect_true("overlong short buffer is rejected",
                !itidy_copy_normalized_path("12345678", untouched,
                                           sizeof(untouched)));
    expect_true("short rejection leaves destination untouched",
                strcmp(untouched, "marker") == 0);

    expect_true("spaces and roots normalize",
                itidy_copy_normalized_path("PC://Folder With Spaces//Child",
                                           normalized,
                                           sizeof(normalized)));
    expect_true("spaces preserved and redundant root slash removed",
                strcmp(normalized,
                       "PC:Folder With Spaces/Child") == 0);

    return failures != 0;
}
