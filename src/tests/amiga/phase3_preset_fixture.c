#include <platform/platform.h>
#include <dos/dos.h>
#include <proto/dos.h>

#include <stdio.h>
#include <string.h>

#include "layout_preferences.h"

long __stack = 20000L;

int main(int argc, char **argv)
{
    LayoutPreferences prefs;
    DefIconsExcludePaths excludes;
    BPTR file;
    const char header[10] = "ITIDYPREFS";
    ULONG version = 3;
    ULONG prefs_size = sizeof(LayoutPreferences);
    ULONG excludes_size = sizeof(DefIconsExcludePaths);

    if (argc < 2 || argc > 3)
    {
        PutStr((STRPTR)"Usage: iTidyPresetFixture <output-file> [drawer]\n");
        return RETURN_ERROR;
    }

    InitLayoutPreferences(&prefs);
    reset_deficons_exclude_paths_to_defaults(&excludes);
    prefs.sortBy = SORT_BY_DATE;
    prefs.recursive_subdirs = TRUE;
    prefs.logLevel = 0;
    if (argc == 3 && strlen(argv[2]) < sizeof(prefs.folder_path))
        strcpy(prefs.folder_path, argv[2]);
    else
        strcpy(prefs.folder_path, "RAM:PresetDefault");

    file = Open((STRPTR)argv[1], MODE_NEWFILE);
    if (!file)
    {
        PrintFault(IoErr(), argv[1]);
        return RETURN_FAIL;
    }

    if (Write(file, (APTR)header, sizeof(header)) != sizeof(header) ||
        Write(file, &version, sizeof(version)) != sizeof(version) ||
        Write(file, &prefs_size, sizeof(prefs_size)) != sizeof(prefs_size) ||
        Write(file, &prefs, sizeof(prefs)) != sizeof(prefs) ||
        Write(file, &excludes_size, sizeof(excludes_size)) !=
            sizeof(excludes_size) ||
        Write(file, &excludes, sizeof(excludes)) != sizeof(excludes))
    {
        Close(file);
        DeleteFile((STRPTR)argv[1]);
        return RETURN_FAIL;
    }

    Close(file);
    return RETURN_OK;
}
