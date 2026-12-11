/**
 * layout_processor.h - Icon Processing with Layout Preferences
 * 
 * Provides the main processing function that applies LayoutPreferences
 * to directories and their icons. This is the bridge between the GUI
 * preferences and the actual icon manipulation code.
 */

#ifndef LAYOUT_PROCESSOR_H
#define LAYOUT_PROCESSOR_H

#include <exec/types.h>
#include "itidy_write_outcome.h"
#include "layout_preferences.h"
#include "Settings/IControlPrefs.h"
#include "Settings/WorkbenchPrefs.h"

struct RastPort;

typedef enum {
    ITIDY_PROCESS_SUCCESS = 0,
    ITIDY_PROCESS_FAILED,
    ITIDY_PROCESS_PARTIAL,
    ITIDY_PROCESS_CANCELLED
} iTidy_ProcessStatus;

typedef enum {
    ITIDY_COMMITTED_NONE = 0,
    ITIDY_COMMITTED_YES,
    ITIDY_COMMITTED_UNKNOWN
} iTidy_CommittedState;

typedef enum {
    ITIDY_LIVE_SYNC_NOT_ATTEMPTED = 0,
    ITIDY_LIVE_SYNC_OK,
    ITIDY_LIVE_SYNC_FAILED,
    ITIDY_LIVE_SYNC_UNKNOWN
} iTidy_LiveSyncStatus;

typedef struct {
    int screen_width;
    int screen_height;
    UWORD screen_depth;
    struct WorkbenchSettings workbench;
    struct IControlPrefsDetails icontrol;
    struct RastPort *icon_rast_port;
} iTidy_ProcessEnvironment;

typedef void (*iTidy_ProcessStatusCallback)(void *user_data, const char *message);
typedef void (*iTidy_ProcessHeartbeatCallback)(void *user_data,
                                                const char *phase,
                                                LONG current,
                                                LONG total);
typedef BOOL (*iTidy_ProcessCheckpointCallback)(void *user_data);

typedef struct {
    void *user_data;
    iTidy_ProcessStatusCallback status;
    iTidy_ProcessHeartbeatCallback heartbeat;
    iTidy_ProcessCheckpointCallback checkpoint;
} iTidy_ProcessCallbacks;

typedef struct {
    iTidy_ProcessStatus status;
    iTidy_CommittedState committed_state;
    iTidy_LiveSyncStatus live_sync_status;
    ULONG folders_processed;
    ULONG icons_processed;
    ULONG icons_saved;
    ULONG icon_save_failures;
    ULONG icons_created;
    UWORD backup_folders;
    UWORD backup_failures;
    ULONG backup_bytes;
    ULONG warnings;
    ULONG errors;
    char drawer[256];
    char backup_reference[256];
    int target_screen_width;
    int target_screen_height;
    UWORD target_screen_depth;
    UWORD target_font_size;
    char target_font_name[256];
    BOOL effective_recursive;
    BOOL effective_create_icons;
    BOOL effective_backup;
    BOOL effective_live_sync;
} iTidy_ProcessResult;

void itidy_init_process_result(iTidy_ProcessResult *result, const char *drawer);

BOOL itidy_process_directory_sync(const char *drawer,
                                 const LayoutPreferences *preferences,
                                 const DefIconsExcludePaths *exclude_paths,
                                 const iTidy_ProcessEnvironment *environment,
                                 const iTidy_ProcessCallbacks *callbacks,
                                 iTidy_ProcessResult *result);

BOOL itidy_process_checkpoint(void);

void itidy_process_status(const char *message);

void itidy_process_heartbeat(const char *phase, LONG current, LONG total);

void itidy_process_clear_heartbeat(void);

void itidy_process_record_write(iTidy_WriteOutcome outcome);

void itidy_process_record_error(void);

void itidy_process_record_icon_save(iTidy_WriteOutcome outcome);

/**
 * @brief Process directory with layout preferences
 * 
 * Applies the global layout preferences to a directory's icons,
 * including sorting, positioning, and window resizing.
 * 
 * Uses the global preferences set via UpdateGlobalPreferences().
 * The path and recursive mode are also read from global preferences.
 * 
 * @return TRUE if successful, FALSE on error
 * 
 * @note This function may take time for large directories or when
 *       processing recursively. Consider adding progress feedback.
 * 
 * @example
 * // Set preferences first
 * LayoutPreferences prefs;
 * InitLayoutPreferences(&prefs);
 * ApplyPreset(&prefs, PRESET_MODERN);
 * strcpy(prefs.folder_path, "SYS:Utilities");
 * prefs.recursive_subdirs = FALSE;
 * UpdateGlobalPreferences(&prefs);
 * 
 * // Then process
 * if (ProcessDirectoryWithPreferences())
 * {
 *     printf("Processing complete!\n");
 * }
 */
BOOL ProcessDirectoryWithPreferences(void);

/**
 * @brief Process directory with progress window integration
 * 
 * Same as ProcessDirectoryWithPreferences() but routes all status
 * updates to the provided progress window. Supports cancellation
 * via the progress window's Cancel button.
 * 
 * @param progress_window Pointer to initialized progress window
 * @return TRUE if successful, FALSE on error or cancellation
 * 
 * @note The progress window must be opened by the caller before
 *       calling this function, and closed after it returns.
 * 
 * @example
 * struct iTidyMainProgressWindow progress_window;
 * if (itidy_main_progress_window_open(&progress_window))
 * {
 *     BOOL success = ProcessDirectoryWithPreferencesAndProgress(&progress_window);
 *     itidy_main_progress_window_close(&progress_window);
 * }
 */
struct iTidyMainProgressWindow;
BOOL ProcessDirectoryWithPreferencesAndProgress(struct iTidyMainProgressWindow *progress_window);

/**
 * @brief Scan directory for default tools only (no tidying)
 * 
 * Walks through directories and loads icons purely to validate their
 * default tools and populate the tool cache. Does NOT sort, layout,
 * resize, or save any changes to icons.
 * 
 * Uses the global preferences for path, recursive mode, and skipHiddenFolders.
 * 
 * This is useful for rebuilding the tool cache in the Tool Cache Window
 * without modifying any icon positions.
 * 
 * @return TRUE if scan completed successfully, FALSE on error
 * 
 * @note The tool cache remains active after scanning. Call FreeToolCache()
 *       when you're done viewing the results.
 * 
 * @example
 * // Set path and recursive mode first
 * SetGlobalScanPath("Work:");
 * SetGlobalRecursiveMode(TRUE);
 * 
 * // Rebuild tool cache for Tool Cache Window
 * if (ScanDirectoryForToolsOnly())
 * {
 *     printf("Tool cache rebuilt - %d tools found\n", g_ToolCacheCount);
 *     DumpToolCache();
 * }
 */
BOOL ScanDirectoryForToolsOnly(void);

/**
 * @brief Scan directory for default tools with progress window integration
 * 
 * Same as ScanDirectoryForToolsOnly() but routes all status updates to the
 * provided progress window. Supports cancellation via the progress window's
 * Cancel button.
 * 
 * @param progress_window Pointer to initialized progress window
 * @return TRUE if scan completed successfully, FALSE on error or cancellation
 * 
 * @note The progress window must be opened by the caller before
 *       calling this function, and closed after it returns.
 * 
 * @example
 * struct iTidyMainProgressWindow progress_window;
 * if (itidy_main_progress_window_open(&progress_window))
 * {
 *     BOOL success = ScanDirectoryForToolsOnlyWithProgress(&progress_window);
 *     itidy_main_progress_window_close(&progress_window);
 * }
 */
BOOL ScanDirectoryForToolsOnlyWithProgress(struct iTidyMainProgressWindow *progress_window);

/**
 * @brief Get current progress window pointer (for heartbeat updates)
 * 
 * Returns the currently active progress window, or NULL if no processing
 * is in progress. Used by icon scanning and saving functions to provide
 * per-icon heartbeat feedback.
 * 
 * @return Pointer to active progress window, or NULL
 */
struct iTidyMainProgressWindow *GetCurrentProgressWindow(void);

/**
 * @brief Set current progress window pointer
 * 
 * Allows sub-modules (e.g. tool_scanner.c) to update the active progress
 * window stored in layout_processor.c.  Pass NULL to clear.
 * 
 * @param pw Pointer to progress window, or NULL to clear
 */
void SetCurrentProgressWindow(struct iTidyMainProgressWindow *pw);

#endif /* LAYOUT_PROCESSOR_H */
