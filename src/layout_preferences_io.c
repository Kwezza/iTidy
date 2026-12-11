#include <platform/platform_io.h>

#include <string.h>

#include "layout_preferences_io.h"
#include "utilities.h"
#include "writeLog.h"

BOOL itidy_save_preferences_to_file(const char *filepath,
                                    const LayoutPreferences *prefs,
                                    const DefIconsExcludePaths *ep)
{
    BPTR file;
    const char header[] = "ITIDYPREFS";
    ULONG version = 3;
    ULONG struct_size = sizeof(LayoutPreferences);
    ULONG ep_size = sizeof(DefIconsExcludePaths);
    char validation_error[160];

    if (!filepath || !prefs || !ep)
    {
        log_error(LOG_GUI, "itidy_save_preferences_to_file: Invalid parameters\n");
        return FALSE;
    }

    if (!itidy_validate_processing_preferences(prefs, ep,
                                                validation_error,
                                                sizeof(validation_error)))
    {
        log_error(LOG_GUI, "Cannot save invalid preferences: %s\n",
                  validation_error);
        return FALSE;
    }

    if (!CreateDirectoryForFile(filepath))
    {
        log_error(LOG_GUI, "Failed to create directory path for: %s\n", filepath);
        return FALSE;
    }

    file = Open((STRPTR)filepath, MODE_NEWFILE);
    if (!file)
    {
        log_error(LOG_GUI, "Failed to create file: %s (IoErr: %ld)\n",
                  filepath, IoErr());
        return FALSE;
    }

    log_info(LOG_GUI, "Saving preferences to: %s (v%lu, size=%lu)\n",
             filepath, version, struct_size);

    if (Write(file, (APTR)header, 10) != 10 ||
        Write(file, (APTR)&version, sizeof(ULONG)) != sizeof(ULONG) ||
        Write(file, (APTR)&struct_size, sizeof(ULONG)) != sizeof(ULONG) ||
        Write(file, (APTR)prefs, sizeof(LayoutPreferences)) !=
            sizeof(LayoutPreferences) ||
        Write(file, (APTR)&ep_size, sizeof(ULONG)) != sizeof(ULONG) ||
        Write(file, (APTR)ep, sizeof(DefIconsExcludePaths)) !=
            sizeof(DefIconsExcludePaths))
    {
        log_error(LOG_GUI, "Failed while writing preferences file: %s\n",
                  filepath);
        Close(file);
        return FALSE;
    }

    Close(file);
    log_info(LOG_GUI, "Successfully saved preferences to: %s\n", filepath);
    return TRUE;
}

BOOL itidy_load_preferences_from_file(const char *filepath,
                                      LayoutPreferences *prefs,
                                      DefIconsExcludePaths *ep)
{
    BPTR file;
    char header[11];
    ULONG version;
    char validation_error[160];

    if (!filepath || !prefs || !ep)
    {
        log_error(LOG_GUI, "itidy_load_preferences_from_file: Invalid parameters\n");
        return FALSE;
    }

    log_info(LOG_GUI, "Loading preferences from: %s\n", filepath);

    InitLayoutPreferences(prefs);
    reset_deficons_exclude_paths_to_defaults(ep);

    file = Open((STRPTR)filepath, MODE_OLDFILE);
    if (!file)
    {
        log_error(LOG_GUI, "Failed to open file for reading: %s\n", filepath);
        return FALSE;
    }

    memset(header, 0, sizeof(header));
    if (Read(file, (APTR)header, 10) != 10 ||
        strncmp(header, "ITIDYPREFS", 10) != 0)
    {
        log_error(LOG_GUI, "Invalid preferences file header\n");
        Close(file);
        return FALSE;
    }

    if (Read(file, (APTR)&version, sizeof(ULONG)) != sizeof(ULONG))
    {
        log_error(LOG_GUI, "Failed to read preferences version\n");
        Close(file);
        return FALSE;
    }

    if (version == 1 || version == 2)
    {
        log_warning(LOG_GUI,
                    "v%lu preferences file is no longer compatible "
                    "(struct layout changed) - please re-save your settings\n",
                    version);
        Close(file);
        return FALSE;
    }
    else if (version == 3)
    {
        ULONG stored_size;
        ULONG read_size;
        ULONG stored_ep_size = 0;
        ULONG read_ep_size;

        if (Read(file, (APTR)&stored_size, sizeof(ULONG)) != sizeof(ULONG))
        {
            log_error(LOG_GUI, "Failed to read v3 struct size\n");
            Close(file);
            return FALSE;
        }

        read_size = (stored_size < sizeof(LayoutPreferences))
                  ? stored_size
                  : sizeof(LayoutPreferences);

        if (Read(file, (APTR)prefs, read_size) != (LONG)read_size)
        {
            log_error(LOG_GUI, "Failed to read v3 preferences structure\n");
            Close(file);
            return FALSE;
        }

        if (stored_size > sizeof(LayoutPreferences) &&
            Seek(file, stored_size - sizeof(LayoutPreferences),
                 OFFSET_CURRENT) == -1)
        {
            log_error(LOG_GUI, "Failed to skip extended v3 preferences data\n");
            Close(file);
            return FALSE;
        }

        if (Read(file, (APTR)&stored_ep_size, sizeof(ULONG)) != sizeof(ULONG))
        {
            log_warning(LOG_GUI,
                        "v3 file: failed to read ep size, using defaults\n");
            Close(file);
        }
        else
        {
            read_ep_size = (stored_ep_size < sizeof(DefIconsExcludePaths))
                         ? stored_ep_size
                         : sizeof(DefIconsExcludePaths);

            if (Read(file, (APTR)ep, read_ep_size) != (LONG)read_ep_size)
            {
                log_warning(LOG_GUI,
                            "v3 file: failed to read ep data, using defaults\n");
                reset_deficons_exclude_paths_to_defaults(ep);
            }
            Close(file);
        }

        log_info(LOG_GUI, "Loaded v3 preferences: prefs_stored=%lu, ep_stored=%lu\n",
                 stored_size,
                 stored_ep_size);
    }
    else
    {
        log_error(LOG_GUI, "Unsupported file version: %lu\n", version);
        Close(file);
        return FALSE;
    }

    {
        UWORD max_colors = prefs->deficons_max_icon_colors;

        if (prefs->deficons_harmonised_palette && max_colors == 256)
        {
            log_info(LOG_GUI,
                     "Normalising legacy harmonised max_icon_colors 256 to 29\n");
            prefs->deficons_max_icon_colors = 29;
            max_colors = 29;
        }

        if ((max_colors != 4 && max_colors != 8 && max_colors != 16 &&
            max_colors != 29 &&
            max_colors != 32 && max_colors != 64 && max_colors != 128 &&
            max_colors != 256) ||
            (max_colors == 29 && !prefs->deficons_harmonised_palette) ||
            (prefs->deficons_harmonised_palette && max_colors != 29))
        {
            log_warning(LOG_GUI,
                        "Invalid max_icon_colors %u, resetting to 256\n",
                        (unsigned)max_colors);
            prefs->deficons_max_icon_colors = DEFAULT_DEFICONS_MAX_ICON_COLORS;
        }

        if (prefs->deficons_dither_method > 3)
        {
            prefs->deficons_dither_method = DEFAULT_DEFICONS_DITHER_METHOD;
        }

        if (prefs->deficons_lowcolor_mapping > 2)
        {
            prefs->deficons_lowcolor_mapping =
                DEFAULT_DEFICONS_LOWCOLOR_MAPPING;
        }
    }

    if (!itidy_validate_processing_preferences(prefs, ep,
                                                validation_error,
                                                sizeof(validation_error)))
    {
        log_error(LOG_GUI, "Loaded preferences are invalid: %s\n",
                  validation_error);
        return FALSE;
    }

    if (prefs->enable_deficons_icon_creation)
    {
        log_info(LOG_GUI, "Post-load: DefIcons icon creation enabled\n");
    }

    log_info(LOG_GUI, "Successfully loaded preferences from: %s\n", filepath);
    return TRUE;
}
