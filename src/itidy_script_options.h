#ifndef ITIDY_SCRIPT_OPTIONS_H
#define ITIDY_SCRIPT_OPTIONS_H

#include <exec/types.h>
#include "layout_preferences.h"
#include "layout_processor.h"
#include "itidy_script_rc.h"

typedef enum {
    ITIDY_TARGET_AUTO = 0,
    ITIDY_TARGET_EXPLICIT
} iTidy_TargetValueSource;

typedef enum {
    ITIDY_LIVE_SYNC_AUTO = 0,
    ITIDY_LIVE_SYNC_YES,
    ITIDY_LIVE_SYNC_NO
} iTidy_LiveSyncMode;

typedef struct {
    LayoutPreferences preferences;
    DefIconsExcludePaths exclude_paths;
    char drawer[256];
    char preset_path[256];
    int screen_width;
    int screen_height;
    UWORD screen_depth;
    char font_name[256];
    UWORD font_size;
    iTidy_TargetValueSource screen_width_source;
    iTidy_TargetValueSource screen_height_source;
    iTidy_TargetValueSource screen_depth_source;
    iTidy_TargetValueSource font_name_source;
    iTidy_TargetValueSource font_size_source;
    iTidy_LiveSyncMode live_sync;
    BOOL backup_requested;
    BOOL backup_option_present;
    BOOL performance_logging;
} iTidy_ScriptOptions;

BOOL itidy_is_script_cli_invocation(int argc, char **argv);

int itidy_parse_script_tidy_args(int argc, char **argv,
                                 iTidy_ScriptOptions *options,
                                 char *error, UWORD error_size);

BOOL itidy_resolve_script_preset_path(const char *value,
                                      char *resolved,
                                      UWORD resolved_size);

const char *itidy_cli_return_name(int rc);

int itidy_cli_rc_from_process_status(const iTidy_ProcessResult *result);

#endif
