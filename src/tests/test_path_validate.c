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
    char child[256];
    char child_at_limit[256];
    char info_path[256];
    char root_info_path[256];
    char root_at_limit[248];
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

    expect_true("root child join has no separator",
                itidy_join_path("VOL:", "Child", child, sizeof(child)));
    expect_true("root child join is complete",
                strcmp(child, "VOL:Child") == 0);

    memset(child_at_limit, 'B', 251);
    child_at_limit[251] = '\0';
    expect_true("descendant exact boundary fits",
                itidy_join_path("VOL:", child_at_limit, child,
                                sizeof(child)));
    expect_true("descendant exact boundary is complete",
                strlen(child) == 255);
    memset(child_at_limit, 'B', 252);
    child_at_limit[252] = '\0';
    expect_true("descendant one byte over is rejected",
                !itidy_join_path("VOL:", child_at_limit, child,
                                 sizeof(child)));

    expect_true("drawer info suffix fits",
                itidy_build_info_path("VOL:Drawer", info_path,
                                      sizeof(info_path)));
    expect_true("drawer info suffix is complete",
                strcmp(info_path, "VOL:Drawer.info") == 0);
    expect_true("root info suffix fits",
                itidy_build_info_path("VOL:", root_info_path,
                                      sizeof(root_info_path)));
    expect_true("root info suffix is Disk.info",
                strcmp(root_info_path, "VOL:Disk.info") == 0);
    memset(root_at_limit, 'R', 245);
    root_at_limit[245] = ':';
    root_at_limit[246] = '\0';
    expect_true("volume-root suffix exact boundary fits",
                itidy_build_info_path(root_at_limit, root_info_path,
                                      sizeof(root_info_path)));
    expect_true("volume-root suffix exact boundary is complete",
                strlen(root_info_path) == 255);
    memset(root_at_limit, 'R', 246);
    root_at_limit[246] = ':';
    root_at_limit[247] = '\0';
    memset(root_info_path, 0x7f, sizeof(root_info_path));
    expect_true("volume-root suffix one byte over is rejected",
                !itidy_build_info_path(root_at_limit, root_info_path,
                                       sizeof(root_info_path)));
    expect_true("volume-root rejection leaves destination untouched",
                root_info_path[0] == 0x7f);
    expect_true("drawer over capacity is rejected before suffix",
                !itidy_build_info_path(source, info_path, 256));
    expect_true("disk object root target is built",
                itidy_build_disk_object_path("VOL:", child, sizeof(child)));
    expect_true("disk object root target is Disk",
                strcmp(child, "VOL:Disk") == 0);

    return failures != 0;
}
