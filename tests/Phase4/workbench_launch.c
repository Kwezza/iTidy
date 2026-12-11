/* Create a RAM-only tool icon and ask Workbench to launch it. */
#include <exec/types.h>
#include <workbench/workbench.h>
#include <workbench/icon.h>
#include <proto/exec.h>
#include <proto/icon.h>
#include <proto/wb.h>
#include <stdio.h>
#include <string.h>

int main(int argc, char **argv)
{
    struct Library *IconBase;
    struct Library *WorkbenchBase;
    struct DiskObject *icon;
    STRPTR *old_tooltypes;
    STRPTR tooltypes[] = {(STRPTR)"PORT=ITIDY.PHASE4WB", NULL, NULL};
    BOOL ok;

    if (argc > 2 || (argc == 2 && strcmp(argv[1], "GUIFIXTURE") != 0))
        return 20;
    if (argc == 2)
        tooltypes[1] = (STRPTR)"LOADPREFS=RAM:Phase4/gui.prefs";
    IconBase = OpenLibrary((STRPTR)"icon.library", 0);
    WorkbenchBase = OpenLibrary((STRPTR)"workbench.library", 0);
    if (!IconBase || !WorkbenchBase)
    {
        if (WorkbenchBase) CloseLibrary(WorkbenchBase);
        if (IconBase) CloseLibrary(IconBase);
        return 20;
    }
    icon = GetDefDiskObject(WBTOOL);
    if (!icon)
    {
        CloseLibrary(WorkbenchBase);
        CloseLibrary(IconBase);
        return 20;
    }
    old_tooltypes = icon->do_ToolTypes;
    icon->do_ToolTypes = tooltypes;
    ok = PutDiskObject((STRPTR)"RAM:Phase4/iTidy2", icon);
    icon->do_ToolTypes = old_tooltypes;
    FreeDiskObject(icon);
    if (ok)
        ok = OpenWorkbenchObjectA((STRPTR)"RAM:Phase4/iTidy2", NULL);
    CloseLibrary(WorkbenchBase);
    CloseLibrary(IconBase);
    printf("Workbench launch request: %s\n", ok ? "OK" : "FAIL");
    return ok ? 0 : 20;
}
