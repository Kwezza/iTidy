#include <platform/platform.h>
#include <platform/platform_io.h>

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <dos/dosextens.h>
#include <proto/dos.h>

#include "itidy_script_options.h"
#include "layout_preferences_io.h"
#include "itidy_path_validate.h"
#include "utilities.h"

static int itidy_ascii_casecmp(const char *left, const char *right)
{
    unsigned char a;
    unsigned char b;

    while (*left && *right)
    {
        a = (unsigned char)toupper((unsigned char)*left++);
        b = (unsigned char)toupper((unsigned char)*right++);
        if (a != b)
            return (int)a - (int)b;
    }
    return (int)(unsigned char)toupper((unsigned char)*left) -
           (int)(unsigned char)toupper((unsigned char)*right);
}

static BOOL itidy_copy_error(char *error, UWORD error_size,
                             const char *message)
{
    if (error && error_size > 0)
    {
        strncpy(error, message, error_size - 1);
        error[error_size - 1] = '\0';
    }
    return FALSE;
}

static BOOL itidy_parse_yes_no(const char *value, BOOL *out)
{
    if (itidy_ascii_casecmp(value, "YES") == 0)
    {
        *out = TRUE;
        return TRUE;
    }
    if (itidy_ascii_casecmp(value, "NO") == 0)
    {
        *out = FALSE;
        return TRUE;
    }
    return FALSE;
}

static BOOL itidy_parse_long_value(const char *value, long minimum,
                                   long maximum, int *out)
{
    char *end;
    long parsed;

    if (!value || !*value)
        return FALSE;

    parsed = strtol(value, &end, 10);
    if (*end != '\0' || parsed < minimum || parsed > maximum)
        return FALSE;

    *out = (int)parsed;
    return TRUE;
}

static BOOL itidy_parse_uword_value(const char *value, ULONG minimum,
                                    ULONG maximum, UWORD *out)
{
    char *end;
    unsigned long parsed;

    if (!value || !*value)
        return FALSE;

    parsed = strtoul(value, &end, 10);
    if (*end != '\0' || parsed < minimum || parsed > maximum)
        return FALSE;

    *out = (UWORD)parsed;
    return TRUE;
}

static BOOL itidy_apply_enum(const char *name, const char *value,
                             iTidy_ScriptOptions *options,
                             char *error, UWORD error_size)
{
    LayoutPreferences *prefs = &options->preferences;

    if (itidy_ascii_casecmp(name, "GROUPING") == 0)
    {
        if (itidy_ascii_casecmp(value, "FOLDERSFIRST") == 0)
        {
            prefs->sortPriority = SORT_PRIORITY_FOLDERS_FIRST;
            prefs->blockGroupMode = BLOCK_GROUP_NONE;
        }
        else if (itidy_ascii_casecmp(value, "FILESFIRST") == 0)
        {
            prefs->sortPriority = SORT_PRIORITY_FILES_FIRST;
            prefs->blockGroupMode = BLOCK_GROUP_NONE;
        }
        else if (itidy_ascii_casecmp(value, "MIXED") == 0)
        {
            prefs->sortPriority = SORT_PRIORITY_MIXED;
            prefs->blockGroupMode = BLOCK_GROUP_NONE;
        }
        else if (itidy_ascii_casecmp(value, "BYTYPE") == 0)
        {
            prefs->blockGroupMode = BLOCK_GROUP_BY_TYPE;
        }
        else
            return itidy_copy_error(error, error_size,
                                    "Unsupported GROUPING value");
    }
    else if (itidy_ascii_casecmp(name, "SORTBY") == 0)
    {
        if (itidy_ascii_casecmp(value, "NAME") == 0)
            prefs->sortBy = SORT_BY_NAME;
        else if (itidy_ascii_casecmp(value, "TYPE") == 0)
            prefs->sortBy = SORT_BY_TYPE;
        else if (itidy_ascii_casecmp(value, "DATE") == 0)
            prefs->sortBy = SORT_BY_DATE;
        else if (itidy_ascii_casecmp(value, "SIZE") == 0)
            prefs->sortBy = SORT_BY_SIZE;
        else
            return itidy_copy_error(error, error_size,
                                    "Unsupported SORTBY value");
    }
    else if (itidy_ascii_casecmp(name, "LAYOUTASPECT") == 0)
    {
        prefs->useCustomAspectRatio = FALSE;
        if (itidy_ascii_casecmp(value, "TALL") == 0)
            prefs->aspectRatio = 750;
        else if (itidy_ascii_casecmp(value, "SQUARE") == 0)
            prefs->aspectRatio = 1000;
        else if (itidy_ascii_casecmp(value, "COMPACT") == 0)
            prefs->aspectRatio = 1300;
        else if (itidy_ascii_casecmp(value, "CLASSIC") == 0)
            prefs->aspectRatio = 1000;
        else if (itidy_ascii_casecmp(value, "WIDE") == 0)
            prefs->aspectRatio = 2000;
        else
            return itidy_copy_error(error, error_size,
                                    "Unsupported LAYOUTASPECT value");
    }
    else if (itidy_ascii_casecmp(name, "WHENFULL") == 0)
    {
        if (itidy_ascii_casecmp(value, "HORIZONTAL") == 0)
            prefs->overflowMode = OVERFLOW_HORIZONTAL;
        else if (itidy_ascii_casecmp(value, "VERTICAL") == 0)
            prefs->overflowMode = OVERFLOW_VERTICAL;
        else if (itidy_ascii_casecmp(value, "BOTH") == 0)
            prefs->overflowMode = OVERFLOW_BOTH;
        else
            return itidy_copy_error(error, error_size,
                                    "Unsupported WHENFULL value");
    }
    else if (itidy_ascii_casecmp(name, "ALIGNVERTICAL") == 0)
    {
        if (itidy_ascii_casecmp(value, "TOP") == 0)
            prefs->textAlignment = TEXT_ALIGN_TOP;
        else if (itidy_ascii_casecmp(value, "MIDDLE") == 0)
            prefs->textAlignment = TEXT_ALIGN_MIDDLE;
        else if (itidy_ascii_casecmp(value, "BOTTOM") == 0)
            prefs->textAlignment = TEXT_ALIGN_BOTTOM;
        else
            return itidy_copy_error(error, error_size,
                                    "Unsupported ALIGNVERTICAL value");
    }
    else if (itidy_ascii_casecmp(name, "WINDOWPOSITION") == 0)
    {
        if (itidy_ascii_casecmp(value, "CENTER") == 0)
            prefs->windowPositionMode = WINDOW_POS_CENTER_SCREEN;
        else if (itidy_ascii_casecmp(value, "KEEP") == 0)
            prefs->windowPositionMode = WINDOW_POS_KEEP_POSITION;
        else if (itidy_ascii_casecmp(value, "NEARPARENT") == 0)
            prefs->windowPositionMode = WINDOW_POS_NEAR_PARENT;
        else if (itidy_ascii_casecmp(value, "NOCHANGE") == 0)
            prefs->windowPositionMode = WINDOW_POS_NO_CHANGE;
        else
            return itidy_copy_error(error, error_size,
                                    "Unsupported WINDOWPOSITION value");
    }
    else if (itidy_ascii_casecmp(name, "GROUPGAP") == 0)
    {
        if (itidy_ascii_casecmp(value, "SMALL") == 0)
            prefs->blockGapSize = BLOCK_GAP_SMALL;
        else if (itidy_ascii_casecmp(value, "MEDIUM") == 0)
            prefs->blockGapSize = BLOCK_GAP_MEDIUM;
        else if (itidy_ascii_casecmp(value, "LARGE") == 0)
            prefs->blockGapSize = BLOCK_GAP_LARGE;
        else
            return itidy_copy_error(error, error_size,
                                    "Unsupported GROUPGAP value");
    }
    else if (itidy_ascii_casecmp(name, "FOLDERICONS") == 0)
    {
        if (itidy_ascii_casecmp(value, "SMART") == 0)
            prefs->deficons_folder_icon_mode = 0;
        else if (itidy_ascii_casecmp(value, "ALWAYS") == 0)
            prefs->deficons_folder_icon_mode = 1;
        else if (itidy_ascii_casecmp(value, "NEVER") == 0)
            prefs->deficons_folder_icon_mode = 2;
        else
            return itidy_copy_error(error, error_size,
                                    "Unsupported FOLDERICONS value");
    }
    else if (itidy_ascii_casecmp(name, "THUMBNAILSIZE") == 0)
    {
        if (itidy_ascii_casecmp(value, "SMALL") == 0)
            prefs->deficons_icon_size_mode = 0;
        else if (itidy_ascii_casecmp(value, "MEDIUM") == 0)
            prefs->deficons_icon_size_mode = 1;
        else if (itidy_ascii_casecmp(value, "LARGE") == 0)
            prefs->deficons_icon_size_mode = 2;
        else
            return itidy_copy_error(error, error_size,
                                    "Unsupported THUMBNAILSIZE value");
    }
    else if (itidy_ascii_casecmp(name, "THUMBNAILBORDER") == 0)
    {
        if (itidy_ascii_casecmp(value, "NONE") == 0)
            prefs->deficons_thumbnail_border_mode = ITIDY_THUMB_BORDER_NONE;
        else if (itidy_ascii_casecmp(value, "WORKBENCHSMART") == 0)
            prefs->deficons_thumbnail_border_mode = ITIDY_THUMB_BORDER_WB_AUTO;
        else if (itidy_ascii_casecmp(value, "WORKBENCHALWAYS") == 0)
            prefs->deficons_thumbnail_border_mode = ITIDY_THUMB_BORDER_WB_ALWAYS;
        else if (itidy_ascii_casecmp(value, "BEVELSMART") == 0)
            prefs->deficons_thumbnail_border_mode = ITIDY_THUMB_BORDER_BEVEL_AUTO;
        else if (itidy_ascii_casecmp(value, "BEVELALWAYS") == 0)
            prefs->deficons_thumbnail_border_mode = ITIDY_THUMB_BORDER_BEVEL_ALWAYS;
        else
            return itidy_copy_error(error, error_size,
                                    "Unsupported THUMBNAILBORDER value");
    }
    else if (itidy_ascii_casecmp(name, "THUMBNAILCOLOURS") == 0)
    {
        UWORD colours;
        prefs->deficons_ultra_mode = FALSE;
        prefs->deficons_harmonised_palette = FALSE;
        if (itidy_ascii_casecmp(value, "GLOWICONS") == 0)
        {
            prefs->deficons_max_icon_colors = 29;
            prefs->deficons_harmonised_palette = TRUE;
        }
        else if (itidy_ascii_casecmp(value, "ULTRA") == 0)
        {
            prefs->deficons_max_icon_colors = 256;
            prefs->deficons_ultra_mode = TRUE;
        }
        else if (itidy_parse_uword_value(value, 4, 256, &colours) &&
                 (colours == 4 || colours == 8 || colours == 16 ||
                  colours == 32 || colours == 64 || colours == 128 ||
                  colours == 256))
            prefs->deficons_max_icon_colors = colours;
        else
            return itidy_copy_error(error, error_size,
                                    "Unsupported THUMBNAILCOLOURS value");
    }
    else if (itidy_ascii_casecmp(name, "THUMBNAILDITHER") == 0)
    {
        if (itidy_ascii_casecmp(value, "NONE") == 0)
            prefs->deficons_dither_method = 0;
        else if (itidy_ascii_casecmp(value, "ORDERED") == 0)
            prefs->deficons_dither_method = 1;
        else if (itidy_ascii_casecmp(value, "FLOYD") == 0)
            prefs->deficons_dither_method = 2;
        else if (itidy_ascii_casecmp(value, "AUTO") == 0)
            prefs->deficons_dither_method = 3;
        else
            return itidy_copy_error(error, error_size,
                                    "Unsupported THUMBNAILDITHER value");
    }
    else if (itidy_ascii_casecmp(name, "LOWCOLOURPALETTE") == 0)
    {
        if (itidy_ascii_casecmp(value, "GREYSCALE") == 0)
            prefs->deficons_lowcolor_mapping = 0;
        else if (itidy_ascii_casecmp(value, "WORKBENCH") == 0)
            prefs->deficons_lowcolor_mapping = 1;
        else if (itidy_ascii_casecmp(value, "HYBRID") == 0)
            prefs->deficons_lowcolor_mapping = 2;
        else
            return itidy_copy_error(error, error_size,
                                    "Unsupported LOWCOLOURPALETTE value");
    }
    else
        return FALSE;

    return TRUE;
}

static BOOL itidy_apply_option(const char *name, const char *value,
                               iTidy_ScriptOptions *options,
                               char *error, UWORD error_size)
{
    LayoutPreferences *prefs = &options->preferences;
    BOOL bool_value;
    int int_value;
    UWORD word_value;

    if (itidy_apply_enum(name, value, options, error, error_size))
        return TRUE;

    if (itidy_ascii_casecmp(name, "RECURSIVE") == 0)
        return itidy_parse_yes_no(value, &prefs->recursive_subdirs);
    if (itidy_ascii_casecmp(name, "CREATEICONS") == 0)
        return itidy_parse_yes_no(value,
            &prefs->enable_deficons_icon_creation);
    if (itidy_ascii_casecmp(name, "COLUMNLAYOUT") == 0)
    {
        if (!itidy_parse_yes_no(value, &bool_value))
            return FALSE;
        prefs->layoutMode = bool_value ? LAYOUT_MODE_COLUMN : LAYOUT_MODE_ROW;
        return TRUE;
    }
    if (itidy_ascii_casecmp(name, "AUTOFITCOLUMNS") == 0)
        return itidy_parse_yes_no(value, &prefs->useColumnWidthOptimization);
    if (itidy_ascii_casecmp(name, "REVERSESORT") == 0)
        return itidy_parse_yes_no(value, &prefs->reverseSort);
    if (itidy_ascii_casecmp(name, "STRIPNEWICONBORDERS") == 0)
        return itidy_parse_yes_no(value, &prefs->stripNewIconBorders);
    if (itidy_ascii_casecmp(name, "SKIPHIDDENFOLDERS") == 0)
        return itidy_parse_yes_no(value, &prefs->skipHiddenFolders);
    if (itidy_ascii_casecmp(name, "SKIPWHDLOAD") == 0)
        return itidy_parse_yes_no(value,
            &prefs->deficons_skip_whdload_folders);
    if (itidy_ascii_casecmp(name, "TEXTPREVIEWS") == 0)
        return itidy_parse_yes_no(value,
            &prefs->deficons_enable_text_previews);
    if (itidy_ascii_casecmp(name, "PICTUREPREVIEWS") == 0)
        return itidy_parse_yes_no(value,
            &prefs->deficons_enable_picture_previews);
    if (itidy_ascii_casecmp(name, "UPSCALESMALLIMAGES") == 0)
        return itidy_parse_yes_no(value,
            &prefs->deficons_upscale_thumbnails);
    if (itidy_ascii_casecmp(name, "REPLACEIMAGETHUMBNAILS") == 0)
        return itidy_parse_yes_no(value,
            &prefs->deficons_replace_itidy_thumbnails);
    if (itidy_ascii_casecmp(name, "REPLACETEXTPREVIEWS") == 0)
        return itidy_parse_yes_no(value,
            &prefs->deficons_replace_itidy_text_previews);

    if (itidy_ascii_casecmp(name, "PREVIEWILBM") == 0 ||
        itidy_ascii_casecmp(name, "PREVIEWPNG") == 0 ||
        itidy_ascii_casecmp(name, "PREVIEWGIF") == 0 ||
        itidy_ascii_casecmp(name, "PREVIEWJPEG") == 0 ||
        itidy_ascii_casecmp(name, "PREVIEWBMP") == 0 ||
        itidy_ascii_casecmp(name, "PREVIEWACBM") == 0 ||
        itidy_ascii_casecmp(name, "PREVIEWOTHER") == 0)
    {
        ULONG bit = 0;
        if (!itidy_parse_yes_no(value, &bool_value))
            return FALSE;
        if (itidy_ascii_casecmp(name, "PREVIEWILBM") == 0)
            bit = ITIDY_PICTFMT_ILBM;
        else if (itidy_ascii_casecmp(name, "PREVIEWPNG") == 0)
            bit = ITIDY_PICTFMT_PNG;
        else if (itidy_ascii_casecmp(name, "PREVIEWGIF") == 0)
            bit = ITIDY_PICTFMT_GIF;
        else if (itidy_ascii_casecmp(name, "PREVIEWJPEG") == 0)
            bit = ITIDY_PICTFMT_JPEG;
        else if (itidy_ascii_casecmp(name, "PREVIEWBMP") == 0)
            bit = ITIDY_PICTFMT_BMP;
        else if (itidy_ascii_casecmp(name, "PREVIEWACBM") == 0)
            bit = ITIDY_PICTFMT_ACBM;
        else
            bit = ITIDY_PICTFMT_OTHER;
        if (bool_value)
            prefs->deficons_picture_formats_enabled |= bit;
        else
            prefs->deficons_picture_formats_enabled &= ~bit;
        return TRUE;
    }

    if (itidy_ascii_casecmp(name, "HSPACING") == 0 ||
        itidy_ascii_casecmp(name, "VSPACING") == 0)
    {
        if (!itidy_parse_uword_value(value, 0, 20, &word_value))
            return FALSE;
        if (itidy_ascii_casecmp(name, "HSPACING") == 0)
            prefs->iconSpacingX = word_value;
        else
            prefs->iconSpacingY = word_value;
        return TRUE;
    }
    if (itidy_ascii_casecmp(name, "MINICONS") == 0)
    {
        if (!itidy_parse_uword_value(value, 0, 30, &word_value))
            return FALSE;
        prefs->minIconsPerRow = word_value;
        return TRUE;
    }
    if (itidy_ascii_casecmp(name, "MAXICONS") == 0)
    {
        if (itidy_ascii_casecmp(value, "AUTO") == 0)
            prefs->maxIconsPerRow = 0;
        else
        {
            if (!itidy_parse_uword_value(value, 2, 40, &word_value))
                return FALSE;
            prefs->maxIconsPerRow = word_value;
        }
        return TRUE;
    }
    if (itidy_ascii_casecmp(name, "MAXWINDOWWIDTH") == 0)
    {
        if (itidy_ascii_casecmp(value, "AUTO") == 0)
            word_value = DEFAULT_MAX_WIDTH_PCT;
        else if (!itidy_parse_uword_value(value, 30, 100, &word_value) ||
                 (word_value != 30 && word_value != 50 &&
                  word_value != 70 && word_value != 90 &&
                  word_value != 100))
            return FALSE;
        prefs->maxWindowWidthPct = word_value;
        return TRUE;
    }

    if (itidy_ascii_casecmp(name, "SCREENWIDTH") == 0 ||
        itidy_ascii_casecmp(name, "SCREENHEIGHT") == 0)
    {
        if (itidy_ascii_casecmp(value, "AUTO") != 0 &&
            !itidy_parse_long_value(value, 1, 32767, &int_value))
            return FALSE;
        if (itidy_ascii_casecmp(name, "SCREENWIDTH") == 0)
        {
            options->screen_width_source =
                itidy_ascii_casecmp(value, "AUTO") == 0
                    ? ITIDY_TARGET_AUTO : ITIDY_TARGET_EXPLICIT;
            if (options->screen_width_source == ITIDY_TARGET_EXPLICIT)
                options->screen_width = int_value;
        }
        else
        {
            options->screen_height_source =
                itidy_ascii_casecmp(value, "AUTO") == 0
                    ? ITIDY_TARGET_AUTO : ITIDY_TARGET_EXPLICIT;
            if (options->screen_height_source == ITIDY_TARGET_EXPLICIT)
                options->screen_height = int_value;
        }
        return TRUE;
    }
    if (itidy_ascii_casecmp(name, "SCREENDEPTH") == 0)
    {
        if (itidy_ascii_casecmp(value, "AUTO") == 0)
        {
            options->screen_depth_source = ITIDY_TARGET_AUTO;
            return TRUE;
        }
        if (!itidy_parse_uword_value(value, 1, 255, &word_value))
            return FALSE;
        options->screen_depth = word_value;
        options->screen_depth_source = ITIDY_TARGET_EXPLICIT;
        return TRUE;
    }
    if (itidy_ascii_casecmp(name, "FONTNAME") == 0)
    {
        if (itidy_ascii_casecmp(value, "AUTO") == 0)
            options->font_name_source = ITIDY_TARGET_AUTO;
        else
        {
            if (value[0] == '\0' ||
                strlen(value) >= sizeof(options->font_name))
                return FALSE;
            strncpy(options->font_name, value,
                    sizeof(options->font_name) - 1);
            options->font_name_source = ITIDY_TARGET_EXPLICIT;
        }
        return TRUE;
    }
    if (itidy_ascii_casecmp(name, "FONTSIZE") == 0)
    {
        if (itidy_ascii_casecmp(value, "AUTO") == 0)
            options->font_size_source = ITIDY_TARGET_AUTO;
        else
        {
            if (!itidy_parse_uword_value(value, 1, 255, &word_value))
                return FALSE;
            options->font_size = word_value;
            options->font_size_source = ITIDY_TARGET_EXPLICIT;
        }
        return TRUE;
    }
    if (itidy_ascii_casecmp(name, "LIVESYNC") == 0)
    {
        if (itidy_ascii_casecmp(value, "AUTO") == 0)
            options->live_sync = ITIDY_LIVE_SYNC_AUTO;
        else if (itidy_ascii_casecmp(value, "YES") == 0)
            return itidy_copy_error(error, error_size,
                                    "LIVESYNC=YES is not supported");
        else if (itidy_ascii_casecmp(value, "NO") == 0)
            options->live_sync = ITIDY_LIVE_SYNC_NO;
        else
            return FALSE;
        return TRUE;
    }
    if (itidy_ascii_casecmp(name, "BACKUP") == 0)
    {
        if (!itidy_parse_yes_no(value, &options->backup_requested))
            return FALSE;
        options->backup_option_present = TRUE;
        prefs->enable_backup = options->backup_requested;
        prefs->backupPrefs.enableUndoBackup = options->backup_requested;
        return TRUE;
    }
    if (itidy_ascii_casecmp(name, "PERFLOG") == 0)
        return itidy_parse_yes_no(value, &options->performance_logging);
    if (itidy_ascii_casecmp(name, "DEBUGLEVEL") == 0)
    {
        const char *number = value;
        if (itidy_ascii_casecmp(value, "DEBUG") == 0)
            prefs->logLevel = 0;
        else if (itidy_ascii_casecmp(value, "INFO") == 0)
            prefs->logLevel = 1;
        else if (itidy_ascii_casecmp(value, "WARNING") == 0)
            prefs->logLevel = 2;
        else if (itidy_ascii_casecmp(value, "ERROR") == 0)
            prefs->logLevel = 3;
        else if (itidy_ascii_casecmp(value, "DISABLED") == 0)
            prefs->logLevel = 4;
        else if (itidy_parse_uword_value(number, 0, 4, &word_value))
            prefs->logLevel = word_value;
        else
            return FALSE;
        return TRUE;
    }

    if (itidy_ascii_casecmp(name, "GROUPING") == 0 ||
        itidy_ascii_casecmp(name, "SORTBY") == 0 ||
        itidy_ascii_casecmp(name, "LAYOUTASPECT") == 0 ||
        itidy_ascii_casecmp(name, "WHENFULL") == 0 ||
        itidy_ascii_casecmp(name, "ALIGNVERTICAL") == 0 ||
        itidy_ascii_casecmp(name, "WINDOWPOSITION") == 0 ||
        itidy_ascii_casecmp(name, "GROUPGAP") == 0 ||
        itidy_ascii_casecmp(name, "FOLDERICONS") == 0 ||
        itidy_ascii_casecmp(name, "THUMBNAILSIZE") == 0 ||
        itidy_ascii_casecmp(name, "THUMBNAILBORDER") == 0 ||
        itidy_ascii_casecmp(name, "THUMBNAILCOLOURS") == 0 ||
        itidy_ascii_casecmp(name, "THUMBNAILDITHER") == 0 ||
        itidy_ascii_casecmp(name, "LOWCOLOURPALETTE") == 0)
    {
        return FALSE;
    }

    itidy_copy_error(error, error_size, "Unknown option");
    return FALSE;
}

BOOL itidy_is_script_cli_invocation(int argc, char **argv)
{
    return argc >= 2 && argv && argv[1] &&
           itidy_ascii_casecmp(argv[1], "TIDY") == 0;
}

BOOL itidy_resolve_script_preset_path(const char *value,
                                      char *resolved,
                                      UWORD resolved_size)
{
    const char prefix[] = "PROGDIR:userdata/Settings/";
    char device_name[128];
    const char *colon;
    struct DosList *dos_list;
    struct DosList *entry;
    size_t needed;

    if (!value || !*value || !resolved || resolved_size < 2)
        return FALSE;

    if (strchr(value, ':'))
    {
        colon = strchr(value, ':');
        needed = (size_t)(colon - value);
        if (needed == 0 || needed >= sizeof(device_name))
            return FALSE;
        memcpy(device_name, value, needed);
        device_name[needed] = '\0';

        if (itidy_ascii_casecmp(device_name, "PROGDIR") != 0)
        {
            dos_list = LockDosList(
                LDF_READ | LDF_DEVICES | LDF_ASSIGNS | LDF_VOLUMES);
            entry = FindDosEntry(dos_list, (STRPTR)device_name,
                LDF_DEVICES | LDF_ASSIGNS | LDF_VOLUMES);
            UnLockDosList(
                LDF_READ | LDF_DEVICES | LDF_ASSIGNS | LDF_VOLUMES);
            if (!entry)
                return FALSE;
        }

        needed = strlen(value) + 1;
        if (needed > resolved_size)
            return FALSE;
        strcpy(resolved, value);
        return TRUE;
    }

    if (strchr(value, '/') || strchr(value, '\\'))
        return FALSE;

    needed = strlen(prefix) + strlen(value) + 1;
    if (needed > resolved_size)
        return FALSE;
    strcpy(resolved, prefix);
    strcat(resolved, value);
    return TRUE;
}

static BOOL itidy_option_previously_seen(int argc, char **argv,
                                         int current, const char *name)
{
    int i;
    for (i = 2; i < current; i++)
    {
        char *separator = strchr(argv[i], '=');
        size_t length = separator ? (size_t)(separator - argv[i]) : 0;
        if (separator && strlen(name) == length &&
            strncasecmp_custom(argv[i], name, length) == 0)
            return TRUE;
    }
    return FALSE;
}

int itidy_parse_script_tidy_args(int argc, char **argv,
                                 iTidy_ScriptOptions *options,
                                 char *error, UWORD error_size)
{
    int i;
    BOOL drawer_seen = FALSE;
    BOOL preset_seen = FALSE;
    char validation_error[160];
    char original_drawer[256];

    if (!options || !argv)
    {
        itidy_copy_error(error, error_size, "Missing argument data");
        return ITIDY_CLI_RC_INVALID_ARGUMENT;
    }

    memset(options, 0, sizeof(*options));
    InitLayoutPreferences(&options->preferences);
    reset_deficons_exclude_paths_to_defaults(&options->exclude_paths);
    options->live_sync = ITIDY_LIVE_SYNC_AUTO;
    options->screen_width_source = ITIDY_TARGET_AUTO;
    options->screen_height_source = ITIDY_TARGET_AUTO;
    options->screen_depth_source = ITIDY_TARGET_AUTO;
    options->font_name_source = ITIDY_TARGET_AUTO;
    options->font_size_source = ITIDY_TARGET_AUTO;

    if (argc < 3)
    {
        itidy_copy_error(error, error_size, "DRAWER= is required");
        return ITIDY_CLI_RC_INVALID_ARGUMENT;
    }

    for (i = 2; i < argc; i++)
    {
        char *separator = strchr(argv[i], '=');
        char name[48];
        char *value;
        size_t name_length;

        if (!separator || separator == argv[i])
        {
            itidy_copy_error(error, error_size,
                             "Malformed argument; expected NAME=value");
            return ITIDY_CLI_RC_INVALID_ARGUMENT;
        }

        name_length = (size_t)(separator - argv[i]);
        if (name_length >= sizeof(name))
        {
            itidy_copy_error(error, error_size, "Option name is too long");
            return ITIDY_CLI_RC_INVALID_ARGUMENT;
        }
        memcpy(name, argv[i], name_length);
        name[name_length] = '\0';
        value = separator + 1;

        if (itidy_option_previously_seen(argc, argv, i, name))
        {
            itidy_copy_error(error, error_size, "Duplicate option");
            return ITIDY_CLI_RC_INVALID_ARGUMENT;
        }

        if (itidy_ascii_casecmp(name, "DRAWER") == 0)
        {
            if (value[0] == '\0' || strlen(value) >= sizeof(options->drawer) ||
                !itidy_copy_normalized_path(value, options->drawer,
                                            sizeof(options->drawer)))
            {
                itidy_copy_error(error, error_size, "Invalid DRAWER");
                return ITIDY_CLI_RC_INVALID_ARGUMENT;
            }
            drawer_seen = TRUE;
        }
        else if (itidy_ascii_casecmp(name, "PRESET") == 0)
        {
            if (!itidy_resolve_script_preset_path(value,
                    options->preset_path, sizeof(options->preset_path)))
            {
                itidy_copy_error(error, error_size, "Invalid PRESET path");
                return ITIDY_CLI_RC_INVALID_ARGUMENT;
            }
            preset_seen = TRUE;
        }
    }

    if (!drawer_seen)
    {
        itidy_copy_error(error, error_size, "DRAWER= is required");
        return ITIDY_CLI_RC_INVALID_ARGUMENT;
    }

    if (preset_seen &&
        !itidy_load_preferences_from_file(options->preset_path,
            &options->preferences, &options->exclude_paths))
    {
        itidy_copy_error(error, error_size, "Unable to load PRESET");
        return ITIDY_CLI_RC_INVALID_ARGUMENT;
    }

    strncpy(original_drawer, options->drawer, sizeof(original_drawer) - 1);
    original_drawer[sizeof(original_drawer) - 1] = '\0';
    options->backup_requested = options->preferences.enable_backup;

    for (i = 2; i < argc; i++)
    {
        char *separator = strchr(argv[i], '=');
        char name[48];
        size_t name_length = (size_t)(separator - argv[i]);
        char *value = separator + 1;
        memcpy(name, argv[i], name_length);
        name[name_length] = '\0';

        if (itidy_ascii_casecmp(name, "DRAWER") == 0 ||
            itidy_ascii_casecmp(name, "PRESET") == 0)
            continue;

        if (!itidy_apply_option(name, value, options, error, error_size))
        {
            if (error[0] == '\0')
                itidy_copy_error(error, error_size, "Invalid option or value");
            if (strstr(error, "not supported"))
                return ITIDY_CLI_RC_UNSUPPORTED;
            return ITIDY_CLI_RC_INVALID_ARGUMENT;
        }
    }

    strncpy(options->preferences.folder_path, original_drawer,
            sizeof(options->preferences.folder_path) - 1);
    options->preferences.folder_path[
        sizeof(options->preferences.folder_path) - 1] = '\0';

    if (!itidy_validate_processing_preferences(
            &options->preferences, &options->exclude_paths,
            validation_error, sizeof(validation_error)))
    {
        itidy_copy_error(error, error_size, validation_error);
        return ITIDY_CLI_RC_INVALID_ARGUMENT;
    }

    return ITIDY_CLI_RC_OK;
}

const char *itidy_cli_return_name(int rc)
{
    switch (rc)
    {
        case ITIDY_CLI_RC_OK: return "OK";
        case ITIDY_CLI_RC_UNSUPPORTED: return "UNSUPPORTED";
        case ITIDY_CLI_RC_INVALID_ARGUMENT: return "INVALID_ARGUMENT";
        case ITIDY_CLI_RC_UNKNOWN_COMMAND: return "UNKNOWN_COMMAND";
        case ITIDY_CLI_RC_DEPENDENCY_UNAVAILABLE:
            return "DEPENDENCY_UNAVAILABLE";
        case ITIDY_CLI_RC_FAILED: return "FAILED";
        case ITIDY_CLI_RC_BUSY: return "BUSY";
        case ITIDY_CLI_RC_CANCELLED: return "CANCELLED";
        case ITIDY_CLI_RC_PARTIAL: return "PARTIAL";
    }
    return "UNKNOWN";
}

int itidy_cli_rc_from_process_status(const iTidy_ProcessResult *result)
{
    if (!result)
        return ITIDY_CLI_RC_FAILED;
    switch (result->status)
    {
        case ITIDY_PROCESS_SUCCESS: return ITIDY_CLI_RC_OK;
        case ITIDY_PROCESS_PARTIAL: return ITIDY_CLI_RC_PARTIAL;
        case ITIDY_PROCESS_CANCELLED: return ITIDY_CLI_RC_CANCELLED;
        case ITIDY_PROCESS_FAILED:
        default: return ITIDY_CLI_RC_FAILED;
    }
}
