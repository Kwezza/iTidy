#ifndef PROTECTED_BACKUP_H
#define PROTECTED_BACKUP_H

#include <exec/types.h>
#include <workbench/icon.h>
#include <utility/tagitem.h>
#include "itidy_write_outcome.h"
#include "layout_processor.h"
#include "backup_restore.h"

typedef enum {
    ITIDY_PROTECTED_ERROR_NONE = 0,
    ITIDY_PROTECTED_ERROR_INVALID_ARGUMENT,
    ITIDY_PROTECTED_ERROR_DEPENDENCY_UNAVAILABLE,
    ITIDY_PROTECTED_ERROR_FILESYSTEM_UNVERIFIED,
    ITIDY_PROTECTED_ERROR_STORAGE,
    ITIDY_PROTECTED_ERROR_JOURNAL,
    ITIDY_PROTECTED_ERROR_BLOCKED,
    ITIDY_PROTECTED_ERROR_RESTORE_NOT_QUIESCENT
} iTidy_ProtectedError;

BOOL itidy_protected_backup_begin(const char *backup_root,
                                  const char *target_drawer,
                                  char *error, UWORD error_size);

iTidy_ProtectedError itidy_protected_backup_error(void);

void itidy_protected_backup_finish(iTidy_ProcessResult *result);

BOOL itidy_protected_backup_active(void);

BOOL itidy_protected_backup_blocked(void);

BOOL itidy_protected_filesystem_validated(const char *target_path);

const char *itidy_protected_backup_run_directory(void);

BOOL itidy_protected_prepare_path(const char *info_path);

BOOL itidy_protected_write_disk_object(
    const char *disk_object_path,
    struct DiskObject *disk_object,
    const struct TagItem *put_tags,
    iTidy_WriteOutcome *outcome);

BOOL itidy_protected_copy_file(const char *source_path,
                               const char *destination_path,
                               iTidy_WriteOutcome *outcome);

BOOL itidy_protected_run_restore(RestoreContext *restore,
                                 const char *run_directory,
                                 BOOL restore_windows);

#endif
