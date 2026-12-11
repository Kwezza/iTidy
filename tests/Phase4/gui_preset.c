/* Produce a RAM-only GUI fixture from the existing Phase 3 preset. */
#include <exec/types.h>
#include <dos/dos.h>
#include <proto/dos.h>
#include <string.h>
#include <stdio.h>
#include "../../src/layout_preferences.h"

long __stack = 20000L;

int main(void)
{
    BPTR source, target;
    char magic[10];
    ULONG version, size, exclude_size;
    LayoutPreferences prefs;
    DefIconsExcludePaths excludes;
    BOOL ok;

    source = Open((STRPTR)"RAM:Phase4/phase3.prefs", MODE_OLDFILE);
    if (!source)
        return 20;
    ok = Read(source, magic, sizeof(magic)) == sizeof(magic) &&
         Read(source, &version, sizeof(version)) == sizeof(version) &&
         Read(source, &size, sizeof(size)) == sizeof(size) &&
         memcmp(magic, "ITIDYPREFS", sizeof(magic)) == 0 &&
         version == 3 && size == sizeof(prefs) &&
         Read(source, &prefs, sizeof(prefs)) == sizeof(prefs) &&
         Read(source, &exclude_size, sizeof(exclude_size)) == sizeof(exclude_size) &&
         exclude_size == sizeof(excludes) &&
         Read(source, &excludes, sizeof(excludes)) == sizeof(excludes);
    Close(source);
    if (!ok)
        return 20;
    strcpy(prefs.folder_path, "RAM:Phase4/gui");
    prefs.recursive_subdirs = FALSE;
    prefs.enable_backup = FALSE;
    prefs.backupPrefs.enableUndoBackup = FALSE;
    prefs.enable_deficons_icon_creation = TRUE;
    prefs.deficons_enable_text_previews = FALSE;
    prefs.logLevel = 0;
    target = Open((STRPTR)"RAM:Phase4/gui.prefs", MODE_NEWFILE);
    if (!target)
        return 20;
    ok = Write(target, magic, sizeof(magic)) == sizeof(magic) &&
         Write(target, &version, sizeof(version)) == sizeof(version) &&
         Write(target, &size, sizeof(size)) == sizeof(size) &&
         Write(target, &prefs, sizeof(prefs)) == sizeof(prefs) &&
         Write(target, &exclude_size, sizeof(exclude_size)) == sizeof(exclude_size) &&
         Write(target, &excludes, sizeof(excludes)) == sizeof(excludes);
    Close(target);
    printf("GUI fixture preset: %s\n", ok ? "OK" : "FAIL");
    return ok ? 0 : 20;
}
