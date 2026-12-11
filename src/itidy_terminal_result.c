#include <platform/platform.h>
#include <platform/platform_io.h>

#include <proto/dos.h>
#include <stdio.h>
#include <string.h>

#include "itidy_terminal_result.h"
#include "itidy_script_options.h"
#include "itidy_terminal_escape.h"

static const char *itidy_process_status_text(iTidy_ProcessStatus status)
{
    switch (status)
    {
        case ITIDY_PROCESS_SUCCESS: return "SUCCESS";
        case ITIDY_PROCESS_PARTIAL: return "PARTIAL";
        case ITIDY_PROCESS_CANCELLED: return "CANCELLED";
        case ITIDY_PROCESS_FAILED:
        default: return "FAILED";
    }
}

static const char *itidy_committed_text(iTidy_CommittedState committed)
{
    switch (committed)
    {
        case ITIDY_COMMITTED_YES: return "YES";
        case ITIDY_COMMITTED_UNKNOWN: return "UNKNOWN";
        case ITIDY_COMMITTED_NONE:
        default: return "NONE";
    }
}

static const char *itidy_live_text(iTidy_LiveSyncStatus live)
{
    switch (live)
    {
        case ITIDY_LIVE_SYNC_OK: return "APPLIED";
        case ITIDY_LIVE_SYNC_FAILED: return "FAILED";
        case ITIDY_LIVE_SYNC_UNKNOWN: return "UNKNOWN";
        case ITIDY_LIVE_SYNC_NOT_ATTEMPTED:
        default: return "NOT_ATTEMPTED";
    }
}

BOOL itidy_format_terminal_result(char *buffer, UWORD buffer_size,
                                  const char *target,
                                  const iTidy_ProcessResult *result,
                                  int rc, const char *reason)
{
    char target_text[768];
    char backup_text[768];
    char font_text[768];
    char reason_text[768];
    int length;

    if (!buffer || buffer_size == 0 || !result)
        return FALSE;

    if (!itidy_escape_terminal_value(
            target, target_text, sizeof(target_text)) ||
        !itidy_escape_terminal_value(
            result->backup_reference[0]
                ? result->backup_reference : "NONE",
            backup_text, sizeof(backup_text)) ||
        !itidy_escape_terminal_value(
            reason ? reason : "NONE",
            reason_text, sizeof(reason_text)) ||
        !itidy_escape_terminal_value(
            result->target_font_name[0]
                ? result->target_font_name : "UNAVAILABLE",
            font_text, sizeof(font_text)))
        return FALSE;

    length = snprintf(buffer, buffer_size,
        "ITIDY RESULT=1 OP=TIDY STATUS=%s RC=%d RCNAME=%s "
        "TARGET=%s COMMITTED=%s FOLDERS=%lu ICONS=%lu SAVED=%lu "
        "SAVEFAIL=%lu CREATED=%lu ERRORS=%lu WARNINGS=%lu "
        "BACKUP=%s BACKUPFOLDERS=%u BACKUPFAIL=%u LIVE=%s "
        "SCREEN=%dx%dx%u FONT=%s/%u RECURSIVE=%s CREATEICONS=%s "
        "PROTECTED=%s LIVE_REQUESTED=%s REASON=%s",
        itidy_process_status_text(result->status), rc,
        itidy_cli_return_name(rc), target_text,
        itidy_committed_text(result->committed_state),
        (unsigned long)result->folders_processed,
        (unsigned long)result->icons_processed,
        (unsigned long)result->icons_saved,
        (unsigned long)result->icon_save_failures,
        (unsigned long)result->icons_created,
        (unsigned long)result->errors,
        (unsigned long)result->warnings,
        backup_text, (unsigned int)result->backup_folders,
        (unsigned int)result->backup_failures,
        itidy_live_text(result->live_sync_status),
        result->target_screen_width,
        result->target_screen_height,
        (unsigned int)result->target_screen_depth,
        font_text, (unsigned int)result->target_font_size,
        result->effective_recursive ? "YES" : "NO",
        result->effective_create_icons ? "YES" : "NO",
        result->effective_backup ? "YES" : "NO",
        result->effective_live_sync ? "YES" : "NO",
        reason_text);

    return length > 0 && (UWORD)length < buffer_size;
}

BOOL itidy_format_terminal_result_fallback(
    char *buffer, UWORD buffer_size,
    const iTidy_ProcessResult *result, int rc)
{
    int length;

    if (!buffer || buffer_size == 0 || !result)
        return FALSE;
    length = snprintf(buffer, buffer_size,
        "ITIDY RESULT=1 OP=TIDY STATUS=%s RC=%d RCNAME=%s "
        "COMMITTED=%s FOLDERS=%lu ICONS=%lu SAVED=%lu SAVEFAIL=%lu "
        "CREATED=%lu ERRORS=%lu WARNINGS=%lu BACKUPFOLDERS=%u "
        "BACKUPFAIL=%u LIVE=%s REASON=FORMAT",
        itidy_process_status_text(result->status), rc,
        itidy_cli_return_name(rc),
        itidy_committed_text(result->committed_state),
        (unsigned long)result->folders_processed,
        (unsigned long)result->icons_processed,
        (unsigned long)result->icons_saved,
        (unsigned long)result->icon_save_failures,
        (unsigned long)result->icons_created,
        (unsigned long)result->errors,
        (unsigned long)result->warnings,
        (unsigned int)result->backup_folders,
        (unsigned int)result->backup_failures,
        itidy_live_text(result->live_sync_status));
    return length > 0 && (UWORD)length < buffer_size;
}

void itidy_print_preflight_result(const char *target,
                                  int rc, const char *reason)
{
    char line[4096];
    iTidy_ProcessResult result;

    itidy_init_process_result(&result, target);
    result.status = ITIDY_PROCESS_FAILED;
    result.errors = 1;
    if (itidy_format_terminal_result(line, sizeof(line), target,
                                     &result, rc, reason))
        PutStr((STRPTR)line);
    else if (itidy_format_terminal_result_fallback(
                 line, sizeof(line), &result, rc))
        PutStr((STRPTR)line);
    else
        PutStr((STRPTR)"ITIDY RESULT=1 OP=TIDY STATUS=FAILED "
                       "COMMITTED=NONE REASON=FORMAT");
    PutStr((STRPTR)"\n");
}
