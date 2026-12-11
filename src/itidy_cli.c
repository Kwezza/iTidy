#include <platform/platform.h>
#include <platform/platform_io.h>

#include <dos/dos.h>
#include <proto/dos.h>
#include <proto/exec.h>
#include <workbench/workbench.h>
#include <dos/dosextens.h>

#include <stdio.h>
#include <string.h>

#include "itidy_cli.h"
#include "itidy_script_options.h"
#include "itidy_headless_environment.h"
#include "itidy_terminal_result.h"
#include "layout_processor.h"
#include "layout_preferences.h"
#include "deficons/deficons_parser.h"
#include "utilities.h"
#include "writeLog.h"
#include "platform/platform.h"
#include "itidy_types.h"
#include "spinner.h"
#include "icon_types/path_manager.h"
#include "icon_types/tool_cache.h"
#include "backups/protected_backup.h"

extern BOOL user_folderViewMode;
extern BOOL user_folderFlags;
extern BOOL user_stripIconPosition;
extern BOOL user_forceStandardIcons;
extern struct IconErrorTrackerStruct iconsErrorTracker;
extern DeficonTypeTreeNode *g_cached_deficons_tree;
extern int g_cached_deficons_count;

static void itidy_cli_init_error_tracker(void)
{
    memset(&iconsErrorTracker, 0, sizeof(iconsErrorTracker));
    iconsErrorTracker.size = ERROR_LIST_INITIAL_SIZE;
    iconsErrorTracker.list =
        (STRPTR *)whd_malloc(iconsErrorTracker.size * sizeof(STRPTR));
}

static void itidy_cli_free_error_tracker(void)
{
    ULONG i;

    if (iconsErrorTracker.list)
    {
        for (i = 0; i < iconsErrorTracker.count; i++)
        {
            if (iconsErrorTracker.list[i])
                whd_free(iconsErrorTracker.list[i]);
        }
        whd_free(iconsErrorTracker.list);
    }
    memset(&iconsErrorTracker, 0, sizeof(iconsErrorTracker));
}

static BOOL itidy_cli_dependency_exists(const char *path)
{
    BPTR lock = Lock((STRPTR)path, ACCESS_READ);
    if (!lock)
        return FALSE;
    UnLock(lock);
    return TRUE;
}

static BOOL itidy_cli_prepare_deficons(void)
{
    BOOL template_available;

    if (!FindPort((STRPTR)"DEFICONS") && !FindPort((STRPTR)"deficons"))
        return FALSE;
    if (!itidy_cli_dependency_exists("ENV:deficons.prefs"))
        return FALSE;
    template_available =
        itidy_cli_dependency_exists("ENVARC:Sys/def_ascii.info") ||
        itidy_cli_dependency_exists(
            "SYS:Prefs/Env-Archive/Sys/def_ascii.info") ||
        itidy_cli_dependency_exists("ENVARC:def_ascii.info") ||
        itidy_cli_dependency_exists("ENV:Sys/def_ascii.info") ||
        itidy_cli_dependency_exists("ENV:def_ascii.info");
    if (!template_available)
        return FALSE;
    if (!parse_deficons_prefs(&g_cached_deficons_tree,
                              &g_cached_deficons_count))
        return FALSE;
    return g_cached_deficons_count > 0;
}

static void itidy_cli_cleanup_common(void)
{
    if (g_cached_deficons_tree)
    {
        free_deficons_type_tree(g_cached_deficons_tree);
        g_cached_deficons_tree = NULL;
        g_cached_deficons_count = 0;
    }
    FreeToolCache();
    FreePathSearchList();
    itidy_cli_free_error_tracker();
    disposeTimer();
    whd_memory_report();
    shutdown_log_system();
}

int itidy_run_tidy_cli(int argc, char **argv)
{
    iTidy_ScriptOptions options;
    iTidy_HeadlessEnvironment environment;
    iTidy_ProcessResult process_result;
    char error[160];
    char result_line[4096];
    int rc;
    BOOL process_started = FALSE;
    struct Process *process =
        (struct Process *)FindTask(NULL);
    APTR previous_window_ptr = process ? process->pr_WindowPtr : NULL;
    BOOL requesters_suppressed = FALSE;

    if (process && process->pr_Task.tc_Node.ln_Type == NT_PROCESS)
    {
        process->pr_WindowPtr = (APTR)-1;
        requesters_suppressed = TRUE;
    }

    error[0] = '\0';
    rc = itidy_parse_script_tidy_args(argc, argv, &options,
                                      error, sizeof(error));
    if (rc != ITIDY_CLI_RC_OK)
    {
        itidy_print_preflight_result(options.drawer, rc, error);
        if (requesters_suppressed)
            process->pr_WindowPtr = previous_window_ptr;
        return rc;
    }

    if (setupTimer() != 0)
    {
        itidy_print_preflight_result(options.drawer,
            ITIDY_CLI_RC_DEPENDENCY_UNAVAILABLE,
            "Timer device unavailable");
        if (requesters_suppressed)
            process->pr_WindowPtr = previous_window_ptr;
        return ITIDY_CLI_RC_DEPENDENCY_UNAVAILABLE;
    }

    initialize_log_system(FALSE);
    whd_memory_init();
    set_global_log_level((LogLevel)options.preferences.logLevel);
    set_performance_logging_enabled(options.performance_logging);
    itidy_cli_init_error_tracker();
    user_folderViewMode = DDVM_BYICON;
    user_folderFlags = DDFLAGS_SHOWICONS;
    user_stripIconPosition = FALSE;
    user_forceStandardIcons = FALSE;
    options.preferences.validate_default_tools = FALSE;

    if (options.preferences.enable_deficons_icon_creation &&
        !itidy_cli_prepare_deficons())
    {
        itidy_print_preflight_result(options.drawer,
            ITIDY_CLI_RC_DEPENDENCY_UNAVAILABLE,
            "DefIcons ARexx host, preferences or templates unavailable");
        itidy_cli_cleanup_common();
        if (requesters_suppressed)
            process->pr_WindowPtr = previous_window_ptr;
        return ITIDY_CLI_RC_DEPENDENCY_UNAVAILABLE;
    }

    memset(&environment, 0, sizeof(environment));
    if (!itidy_headless_environment_init(&environment, &options,
                                         error, sizeof(error)))
    {
        itidy_print_preflight_result(options.drawer,
            ITIDY_CLI_RC_DEPENDENCY_UNAVAILABLE, error);
        itidy_cli_cleanup_common();
        if (requesters_suppressed)
            process->pr_WindowPtr = previous_window_ptr;
        return ITIDY_CLI_RC_DEPENDENCY_UNAVAILABLE;
    }

    if (options.backup_requested)
    {
        if (!itidy_protected_backup_begin(
                options.preferences.backupPrefs.backupRootPath,
                options.drawer, error, sizeof(error)))
        {
            iTidy_ProtectedError protected_error =
                itidy_protected_backup_error();
            rc = (protected_error ==
                      ITIDY_PROTECTED_ERROR_DEPENDENCY_UNAVAILABLE ||
                  protected_error ==
                      ITIDY_PROTECTED_ERROR_FILESYSTEM_UNVERIFIED)
                ? ITIDY_CLI_RC_DEPENDENCY_UNAVAILABLE
                : ITIDY_CLI_RC_FAILED;
            itidy_print_preflight_result(options.drawer, rc, error);
            itidy_headless_environment_cleanup(&environment);
            itidy_cli_cleanup_common();
            if (requesters_suppressed)
                process->pr_WindowPtr = previous_window_ptr;
            return rc;
        }
    }

    options.preferences.enable_backup = FALSE;
    options.preferences.backupPrefs.enableUndoBackup = FALSE;
    process_started = itidy_process_directory_sync(
        options.drawer, &options.preferences, &options.exclude_paths,
        &environment.process, NULL, &process_result);
    (void)process_started;
    itidy_protected_backup_finish(&process_result);
    process_result.target_screen_width = environment.process.screen_width;
    process_result.target_screen_height = environment.process.screen_height;
    process_result.target_screen_depth = environment.process.screen_depth;
    process_result.target_font_size = environment.font_size;
    strncpy(process_result.target_font_name, environment.font_name,
            sizeof(process_result.target_font_name) - 1);
    process_result.effective_recursive =
        options.preferences.recursive_subdirs;
    process_result.effective_create_icons =
        options.preferences.enable_deficons_icon_creation;
    process_result.effective_backup = options.backup_requested;
    process_result.effective_live_sync =
        options.live_sync == ITIDY_LIVE_SYNC_YES;

    rc = itidy_cli_rc_from_process_status(&process_result);
    if (!itidy_format_terminal_result(result_line, sizeof(result_line),
            options.drawer, &process_result, rc, "NONE"))
    {
        if (itidy_format_terminal_result_fallback(
                result_line, sizeof(result_line),
                &process_result, rc))
        {
            PutStr((STRPTR)result_line);
            PutStr((STRPTR)"\n");
        }
        else
        {
            PutStr((STRPTR)"ITIDY RESULT=1 OP=TIDY "
                            "STATUS=UNKNOWN COMMITTED=UNKNOWN "
                            "REASON=FORMAT\n");
        }
    }
    else
    {
        PutStr((STRPTR)result_line);
        PutStr((STRPTR)"\n");
    }

    itidy_headless_environment_cleanup(&environment);
    itidy_cli_cleanup_common();
    if (requesters_suppressed)
        process->pr_WindowPtr = previous_window_ptr;
    return rc;
}
