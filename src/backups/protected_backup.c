#include "../platform/platform.h"

#include <dos/dos.h>
#include <proto/dos.h>
#include <proto/exec.h>
#include <proto/icon.h>

#include <stdio.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>

#include "../itidy_path_validate.h"
#include "../layout_processor.h"
#include "../utilities.h"
#include "../writeLog.h"
#include "backup_lha.h"
#include "backup_runs.h"
#include "protected_backup.h"

#define ITIDY_PROTECTED_VERSION 2
#define ITIDY_PROTECTED_RECORD_CAPACITY 2048
#define ITIDY_PROTECTED_NAME_LIMIT 256
#define ITIDY_PROTECTED_INITIAL_RECORDS 8
#define ITIDY_PROTECTED_MAX_RECORDS 1024

typedef struct {
    char destination[ITIDY_PROTECTED_NAME_LIMIT];
    char before_evidence[ITIDY_PROTECTED_NAME_LIMIT];
    char latest_evidence[ITIDY_PROTECTED_NAME_LIMIT];
    char displaced[ITIDY_PROTECTED_NAME_LIMIT];
    char archive[ITIDY_PROTECTED_NAME_LIMIT];
    char member[64];
    ULONG original_size;
    ULONG original_crc;
    LONG original_protection;
    ULONG latest_size;
    ULONG latest_crc;
    LONG latest_protection;
    ULONG original_sequence;
    ULONG intent_sequence;
    BOOL original_present;
    BOOL original_verified;
    BOOL prepared;
    BOOL has_intent;
    BOOL published;
} iTidy_ProtectedRecord;

typedef struct {
    BPTR journal_file;
    iTidy_ProtectedRecord *records;
    ULONG record_count;
    ULONG record_capacity;
    ULONG sequence;
    ULONG temp_sequence;
    char run_directory[ITIDY_PROTECTED_NAME_LIMIT];
    char protected_directory[ITIDY_PROTECTED_NAME_LIMIT];
    char archive_directory[ITIDY_PROTECTED_NAME_LIMIT];
    char stage_directory[ITIDY_PROTECTED_NAME_LIMIT];
    char verify_directory[ITIDY_PROTECTED_NAME_LIMIT];
    char lha_path[64];
    iTidy_ProtectedError error_category;
    BOOL active;
    BOOL blocked;
} iTidy_ProtectedSession;

static iTidy_ProtectedSession g_protected_session;
static const ULONG g_crc32_table[16] = {
    0x00000000UL, 0x1db71064UL, 0x3b6e20c8UL, 0x26d930acUL,
    0x76dc4190UL, 0x6b6b51f4UL, 0x4db26158UL, 0x5005713cUL,
    0xedb88320UL, 0xf00f9344UL, 0xd6d6a3e8UL, 0xcb61b38cUL,
    0x9b64c2b0UL, 0x86d3d2d4UL, 0xa00ae278UL, 0xbdbdf21cUL
};

static BOOL itidy_protected_set_error(char *error, UWORD error_size,
                                      iTidy_ProtectedError category,
                                      const char *message)
{
    g_protected_session.error_category = category;
    if (error && error_size > 0)
    {
        strncpy(error, message, error_size - 1);
        error[error_size - 1] = '\0';
    }
    return FALSE;
}

static BOOL itidy_protected_copy_path(char *destination, UWORD destination_size,
                                      const char *source)
{
    size_t length;

    if (!destination || !source || destination_size == 0)
        return FALSE;
    length = strlen(source);
    if (length >= destination_size)
        return FALSE;
    memcpy(destination, source, length + 1);
    return TRUE;
}

static BOOL itidy_protected_format(char *destination, UWORD destination_size,
                                   const char *format, ...)
{
    va_list arguments;
    int length;

    if (!destination || destination_size == 0 || !format)
        return FALSE;
    va_start(arguments, format);
    length = vsnprintf(destination, destination_size, format, arguments);
    va_end(arguments);
    return length > 0 && (size_t)length < destination_size;
}

static BOOL itidy_protected_path_exists(const char *path)
{
    BPTR lock = Lock((STRPTR)path, ACCESS_READ);

    if (!lock)
        return FALSE;
    UnLock(lock);
    return TRUE;
}

static BOOL itidy_protected_create_directory(const char *path)
{
    BPTR lock;

    if (itidy_protected_path_exists(path))
        return TRUE;
    lock = CreateDir((STRPTR)path);
    if (!lock)
        return FALSE;
    UnLock(lock);
    return TRUE;
}

static ULONG itidy_protected_crc_update(ULONG crc, const UBYTE *data,
                                        ULONG length)
{
    ULONG i;
    ULONG index;

    for (i = 0; i < length; i++)
    {
        index = (crc ^ data[i]) & 15UL;
        crc = (crc >> 4) ^ g_crc32_table[index];
        index = (crc ^ (data[i] >> 4)) & 15UL;
        crc = (crc >> 4) ^ g_crc32_table[index];
    }
    return crc;
}

static BOOL itidy_protected_crc32_file(const char *path, ULONG *crc_out,
                                      ULONG *size_out)
{
    BPTR file = 0;
    UBYTE *buffer;
    ULONG crc = 0xffffffffUL;
    ULONG size = 0;
    LONG bytes;
    BOOL success = FALSE;

    if (!path || !crc_out || !size_out)
        return FALSE;
    buffer = (UBYTE *)whd_malloc(1024);
    if (!buffer)
        return FALSE;
    file = Open((STRPTR)path, MODE_OLDFILE);
    if (!file)
        goto cleanup;
    while ((bytes = Read(file, buffer, 1024)) > 0)
    {
        if (size > 0xffffffffUL - (ULONG)bytes)
            goto cleanup;
        crc = itidy_protected_crc_update(crc, buffer, (ULONG)bytes);
        size += (ULONG)bytes;
    }
    if (bytes < 0)
        goto cleanup;
    success = TRUE;
    *crc_out = ~crc;
    *size_out = size;

cleanup:
    if (file && !Close(file))
        success = FALSE;
    whd_free(buffer);
    return success;
}

static ULONG itidy_protected_record_crc(const char *text)
{
    return ~itidy_protected_crc_update(0xffffffffUL,
                                      (const UBYTE *)text,
                                      (ULONG)strlen(text));
}

static BOOL itidy_protected_write_record(const char *payload)
{
    char line[ITIDY_PROTECTED_RECORD_CAPACITY];
    ULONG crc;
    int length;

    if (!g_protected_session.active || !g_protected_session.journal_file)
    {
        g_protected_session.error_category = ITIDY_PROTECTED_ERROR_JOURNAL;
        g_protected_session.blocked = TRUE;
        return FALSE;
    }
    crc = itidy_protected_record_crc(payload);
    length = snprintf(line, sizeof(line), "REC %08lx %lu %s\n",
                      (unsigned long)crc, (unsigned long)strlen(payload),
                      payload);
    if (length <= 0 || (size_t)length >= sizeof(line) ||
        Write(g_protected_session.journal_file, line, length) != length ||
        !Flush(g_protected_session.journal_file))
    {
        g_protected_session.error_category = ITIDY_PROTECTED_ERROR_JOURNAL;
        g_protected_session.blocked = TRUE;
        return FALSE;
    }
    g_protected_session.sequence++;
    return TRUE;
}

static BOOL itidy_protected_get_file_info(const char *path,
                                          ULONG *size,
                                          LONG *protection)
{
    BPTR lock = 0;
    struct FileInfoBlock *fib;
    BOOL success = FALSE;

    if (!path)
        return FALSE;
    lock = Lock((STRPTR)path, ACCESS_READ);
    if (!lock)
        return FALSE;
    fib = (struct FileInfoBlock *)AllocDosObject(DOS_FIB, NULL);
    if (fib && Examine(lock, fib) && fib->fib_DirEntryType < 0)
    {
        if (size)
            *size = (ULONG)fib->fib_Size;
        if (protection)
            *protection = fib->fib_Protection;
        success = TRUE;
    }
    if (fib)
        FreeDosObject(DOS_FIB, fib);
    UnLock(lock);
    return success;
}

static BOOL itidy_protected_copy_bytes(const char *source,
                                       const char *destination)
{
    BPTR input = 0;
    BPTR output = 0;
    UBYTE *buffer;
    LONG bytes;
    BOOL success = FALSE;

    buffer = (UBYTE *)whd_malloc(8192);
    if (!buffer)
        return FALSE;
    input = Open((STRPTR)source, MODE_OLDFILE);
    if (!input)
        goto cleanup;
    output = Open((STRPTR)destination, MODE_NEWFILE);
    if (!output)
        goto cleanup;
    while ((bytes = Read(input, buffer, 8192)) > 0)
    {
        if (Write(output, buffer, bytes) != bytes)
            goto cleanup;
    }
    if (bytes < 0 || !Flush(output))
        goto cleanup;
    success = TRUE;

cleanup:
    if (output && !Close(output))
        success = FALSE;
    if (input && !Close(input))
        success = FALSE;
    whd_free(buffer);
    return success;
}

#ifdef ITIDY_TEST_FAULTS
static BOOL itidy_protected_write_one(const char *path, UBYTE value)
{
    BPTR file = Open((STRPTR)path, MODE_NEWFILE);
    BOOL success;

    if (!file)
        return FALSE;
    success = Write(file, &value, 1) == 1 && Flush(file);
    if (!Close(file))
        success = FALSE;
    return success;
}
#endif

static BOOL itidy_protected_hex_path(const char *input,
                                     char *output, UWORD output_size)
{
    static const char hex[] = "0123456789ABCDEF";
    const UBYTE *p = (const UBYTE *)input;
    UWORD used = 0;
    size_t length;

    if (!input || !output || output_size == 0)
        return FALSE;
    length = strlen(input);
    if (length > ((size_t)output_size - 1) / 2)
        return FALSE;
    while (*p)
    {
        output[used++] = hex[(*p >> 4) & 15];
        output[used++] = hex[*p & 15];
        p++;
    }
    output[used] = '\0';
    return TRUE;
}

static BOOL itidy_protected_hex_nibble(char value, UBYTE *nibble)
{
    if (value >= '0' && value <= '9')
        *nibble = (UBYTE)(value - '0');
    else if (value >= 'A' && value <= 'F')
        *nibble = (UBYTE)(value - 'A' + 10);
    else if (value >= 'a' && value <= 'f')
        *nibble = (UBYTE)(value - 'a' + 10);
    else
        return FALSE;
    return TRUE;
}

static BOOL itidy_protected_decode_hex(const char *text, char *output,
                                       UWORD output_size)
{
    size_t length;
    size_t i;
    UBYTE high;
    UBYTE low;

    if (!text || !output || output_size == 0)
        return FALSE;
    length = strlen(text);
    if ((length & 1) != 0 || length / 2 >= output_size)
        return FALSE;
    for (i = 0; i < length; i += 2)
    {
        if (!itidy_protected_hex_nibble(text[i], &high) ||
            !itidy_protected_hex_nibble(text[i + 1], &low))
            return FALSE;
        if (((high << 4) | low) == 0)
            return FALSE;
        output[i / 2] = (char)((high << 4) | low);
    }
    output[length / 2] = '\0';
    return TRUE;
}

static BOOL itidy_protected_find_parent(const char *path,
                                        char *parent, UWORD parent_size)
{
    const char *slash = strrchr(path, '/');
    const char *colon = strrchr(path, ':');
    const char *separator = slash;
    size_t length;

    if (!separator || (colon && colon > separator))
        separator = colon;
    if (!separator)
        return FALSE;
    length = (size_t)(separator - path) + 1;
    if (length >= parent_size)
        return FALSE;
    memcpy(parent, path, length);
    parent[length] = '\0';
    return TRUE;
}

static BOOL itidy_protected_temp_path(const char *destination,
                                      const char *kind, char *path,
                                      UWORD path_size)
{
    char parent[ITIDY_PROTECTED_NAME_LIMIT];
    ULONG attempt;

    if (!itidy_protected_find_parent(destination, parent, sizeof(parent)))
        return FALSE;
    for (attempt = 0; attempt < 1024; attempt++)
    {
        g_protected_session.temp_sequence++;
        if (!itidy_protected_format(path, path_size,
                                    "%s_itidy_%s_%lu.tmp", parent, kind,
                                    (unsigned long)g_protected_session.temp_sequence))
            return FALSE;
        if (!itidy_protected_path_exists(path))
        {
            if (IoErr() == ERROR_OBJECT_NOT_FOUND)
                return TRUE;
        }
    }
    return FALSE;
}

static BOOL itidy_protected_expand_records(void)
{
    ULONG next_capacity;
    iTidy_ProtectedRecord *records;

    next_capacity = g_protected_session.record_capacity
        ? g_protected_session.record_capacity * 2
        : ITIDY_PROTECTED_INITIAL_RECORDS;
    if (next_capacity > ITIDY_PROTECTED_MAX_RECORDS ||
        next_capacity < g_protected_session.record_capacity)
        return FALSE;
    records = (iTidy_ProtectedRecord *)whd_malloc(
        next_capacity * sizeof(iTidy_ProtectedRecord));
    if (!records)
        return FALSE;
    memset(records, 0, next_capacity * sizeof(iTidy_ProtectedRecord));
    if (g_protected_session.records)
    {
        memcpy(records, g_protected_session.records,
               g_protected_session.record_count *
                   sizeof(iTidy_ProtectedRecord));
        whd_free(g_protected_session.records);
    }
    g_protected_session.records = records;
    g_protected_session.record_capacity = next_capacity;
    return TRUE;
}

static iTidy_ProtectedRecord *itidy_protected_find_record(
    const char *destination)
{
    ULONG i;

    for (i = 0; i < g_protected_session.record_count; i++)
    {
        if (strcmp(g_protected_session.records[i].destination,
                   destination) == 0)
            return &g_protected_session.records[i];
    }
    return NULL;
}

static BOOL itidy_protected_add_record(const char *destination,
                                       iTidy_ProtectedRecord **out)
{
    iTidy_ProtectedRecord *record;

    if (!destination || !out ||
        strlen(destination) >= ITIDY_PROTECTED_NAME_LIMIT)
        return FALSE;
    if (g_protected_session.record_count ==
        g_protected_session.record_capacity &&
        !itidy_protected_expand_records())
        return FALSE;
    record = &g_protected_session.records[
        g_protected_session.record_count++];
    memset(record, 0, sizeof(*record));
    strcpy(record->destination, destination);
    *out = record;
    return TRUE;
}

static BOOL itidy_protected_same_object(const char *first,
                                        const char *second)
{
    BPTR first_lock = 0;
    BPTR second_lock = 0;
    BOOL same = FALSE;

    first_lock = Lock((STRPTR)first, ACCESS_READ);
    if (!first_lock)
        return FALSE;
    second_lock = Lock((STRPTR)second, ACCESS_READ);
    if (second_lock)
        same = SameLock(first_lock, second_lock) == LOCK_SAME;
    if (second_lock)
        UnLock(second_lock);
    UnLock(first_lock);
    return same;
}

static BOOL itidy_protected_confirm_file(const char *path,
                                         ULONG expected_crc,
                                         ULONG expected_size,
                                         LONG expected_protection)
{
    ULONG actual_crc;
    ULONG actual_size;
    LONG actual_protection;

    return itidy_protected_crc32_file(path, &actual_crc, &actual_size) &&
        itidy_protected_get_file_info(path, NULL, &actual_protection) &&
        actual_crc == expected_crc &&
        actual_size == expected_size &&
        actual_protection == expected_protection;
}

static BOOL itidy_protected_delete_unless_missing(const char *path)
{
    if (DeleteFile((STRPTR)path))
        return TRUE;
    return IoErr() == ERROR_OBJECT_NOT_FOUND;
}

static BOOL itidy_protected_delete_private_copy(const char *path)
{
    LONG protection;
    LONG error;

    if (DeleteFile((STRPTR)path))
        return TRUE;
    error = IoErr();
    if (error == ERROR_OBJECT_NOT_FOUND)
        return TRUE;
    if (error != ERROR_DELETE_PROTECTED ||
        !itidy_protected_get_file_info(path, NULL, &protection) ||
        !SetProtection((STRPTR)path, protection & ~FIBF_DELETE))
        return FALSE;
    return DeleteFile((STRPTR)path) ||
           IoErr() == ERROR_OBJECT_NOT_FOUND;
}

#ifdef ITIDY_TEST_FAULTS
static BOOL itidy_protected_test_fault(const char *point)
{
    char configured[64];
    LONG length = GetVar((STRPTR)"ITIDY_TEST_PROTECTED_FAULT",
                         (STRPTR)configured, sizeof(configured), 0);

    return length >= 0 && strcmp(configured, point) == 0;
}
#else
#define itidy_protected_test_fault(point) FALSE
#endif

static BOOL itidy_protected_verify_archive_member(
    const char *archive_path, const char *member,
    ULONG expected_size, ULONG expected_crc,
    LONG expected_protection)
{
    char extracted[ITIDY_PROTECTED_NAME_LIMIT];
    ULONG verified_size = 0;
    ULONG verified_crc = 0;
    BOOL success = FALSE;

    if (!TestLhaArchive(g_protected_session.lha_path, archive_path) ||
        !itidy_join_path(g_protected_session.verify_directory, member,
                         extracted, sizeof(extracted)) ||
        itidy_protected_path_exists(extracted))
        return FALSE;
    if (!ExtractFileFromArchive(g_protected_session.lha_path,
            archive_path, member, g_protected_session.verify_directory))
        return FALSE;
#ifdef ITIDY_TEST_FAULTS
    if (itidy_protected_test_fault("LHA_MEMBER_MISSING"))
    {
        (void)itidy_protected_delete_private_copy(extracted);
        return FALSE;
    }
    if (itidy_protected_test_fault("LHA_MEMBER_CORRUPT") &&
        !itidy_protected_write_one(extracted, 'X'))
        return FALSE;
#endif
    success = itidy_protected_crc32_file(extracted,
                                         &verified_crc, &verified_size) &&
        verified_size == expected_size &&
        verified_crc == expected_crc;
    if (!SetProtection((STRPTR)extracted, expected_protection) ||
        !itidy_protected_confirm_file(extracted, expected_crc,
                                      expected_size,
                                      expected_protection))
        success = FALSE;
    if (!itidy_protected_delete_private_copy(extracted))
        success = FALSE;
    return success;
}

static BOOL itidy_protected_archive_original(
    const char *destination, iTidy_ProtectedRecord *record)
{
    char original_copy[ITIDY_PROTECTED_NAME_LIMIT];
    char archive_name[32];
    ULONG file_crc;
    ULONG file_size;
    LONG protection;
    ULONG index = g_protected_session.record_count;

    original_copy[0] = '\0';
    if (!itidy_protected_temp_path(destination, "before", record->before_evidence,
                                   sizeof(record->before_evidence)))
        return FALSE;
    {
        BPTR original_lock = Lock((STRPTR)destination, ACCESS_READ);
        BPTR evidence_lock = 0;
        BOOL link_valid = FALSE;

        if (!original_lock)
            return FALSE;
        if (MakeLink((STRPTR)record->before_evidence, original_lock, FALSE))
        {
            evidence_lock = Lock((STRPTR)record->before_evidence, ACCESS_READ);
            link_valid = evidence_lock &&
                SameLock(original_lock, evidence_lock) == LOCK_SAME;
        }
        if (evidence_lock)
            UnLock(evidence_lock);
        UnLock(original_lock);
        if (!link_valid)
        {
            if (itidy_protected_path_exists(record->before_evidence))
                if (!itidy_protected_delete_unless_missing(
                        record->before_evidence))
                    g_protected_session.blocked = TRUE;
            return FALSE;
        }
    }

    if (!itidy_protected_get_file_info(record->before_evidence, &file_size,
                                       &protection) ||
        !itidy_protected_crc32_file(record->before_evidence,
                                    &file_crc, &file_size) ||
        !itidy_protected_same_object(destination, record->before_evidence))
        return FALSE;

    if (!itidy_protected_format(record->member, sizeof(record->member),
                                "original_%05lu.info",
                                (unsigned long)index) ||
        !itidy_join_path(g_protected_session.stage_directory, record->member,
                         original_copy, sizeof(original_copy)) ||
        itidy_protected_path_exists(original_copy) ||
        !itidy_protected_copy_bytes(record->before_evidence, original_copy) ||
        !SetProtection((STRPTR)original_copy, protection) ||
        !itidy_protected_confirm_file(original_copy, file_crc, file_size,
                                      protection) ||
        !itidy_protected_format(archive_name, sizeof(archive_name),
                                "%05lu.lha", (unsigned long)index) ||
        !itidy_join_path(g_protected_session.archive_directory, archive_name,
                         record->archive, sizeof(record->archive)) ||
        itidy_protected_path_exists(record->archive))
    {
        (void)itidy_protected_delete_private_copy(original_copy);
        return FALSE;
    }
#ifdef ITIDY_TEST_FAULTS
    if (itidy_protected_test_fault("LHA_COMMAND"))
    {
        (void)itidy_protected_delete_private_copy(original_copy);
        return FALSE;
    }
#endif
    if (
        !AddFileToArchive(g_protected_session.lha_path,
                          record->archive, original_copy) ||
        !itidy_protected_verify_archive_member(
            record->archive, record->member, file_size, file_crc,
            protection))
    {
        (void)itidy_protected_delete_private_copy(original_copy);
        return FALSE;
    }
    if (!itidy_protected_delete_private_copy(original_copy))
        return FALSE;
    if (!itidy_protected_same_object(destination, record->before_evidence) ||
        !itidy_protected_confirm_file(destination, file_crc, file_size,
                                      protection))
        return FALSE;

    record->original_present = TRUE;
    record->original_verified = TRUE;
    record->original_size = file_size;
    record->original_crc = file_crc;
    record->original_protection = protection;
    return TRUE;
}

BOOL itidy_protected_filesystem_validated(const char *target_path)
{
#ifdef ITIDY_TEST_FAULTS
    char permission[32];
    LONG length = GetVar((STRPTR)"ITIDY_TEST_ALLOW_PROTECTED",
                         (STRPTR)permission, sizeof(permission), 0);

    (void)target_path;
    return length >= 0 &&
           strcmp(permission, "ITIDY_DISPOSABLE") == 0;
#else
    /* No filesystem implementation is approved for protected mutation. */
    (void)target_path;
    return FALSE;
#endif
}

BOOL itidy_protected_backup_begin(const char *backup_root,
                                  const char *target_drawer,
                                  char *error, UWORD error_size)
{
    char journal_path[ITIDY_PROTECTED_NAME_LIMIT];
    char payload[ITIDY_PROTECTED_RECORD_CAPACITY];
    char target_hex[ITIDY_PROTECTED_NAME_LIMIT * 2 + 1];
    UWORD run_number;
    int length;

    memset(&g_protected_session, 0, sizeof(g_protected_session));

    if (!backup_root || !target_drawer)
        return itidy_protected_set_error(
            error, error_size, ITIDY_PROTECTED_ERROR_INVALID_ARGUMENT,
            "Missing protected backup arguments");
    if (!CheckLhaAvailable(g_protected_session.lha_path))
        return itidy_protected_set_error(
            error, error_size,
            ITIDY_PROTECTED_ERROR_DEPENDENCY_UNAVAILABLE,
            "LhA is required for BACKUP=YES");
    if (!itidy_protected_filesystem_validated(target_drawer))
        return itidy_protected_set_error(
            error, error_size,
            ITIDY_PROTECTED_ERROR_FILESYSTEM_UNVERIFIED,
            "No protected filesystem identity validation is available");
    if (!CreateNextRunDirectory(backup_root,
                                g_protected_session.run_directory,
                                &run_number) ||
        !itidy_protected_format(g_protected_session.protected_directory,
                                sizeof(g_protected_session.protected_directory),
                                "%s/protected",
                                g_protected_session.run_directory) ||
        !itidy_protected_format(g_protected_session.archive_directory,
                                sizeof(g_protected_session.archive_directory),
                                "%s/archives",
                                g_protected_session.protected_directory) ||
        !itidy_protected_format(g_protected_session.stage_directory,
                                sizeof(g_protected_session.stage_directory),
                                "%s/stage",
                                g_protected_session.protected_directory) ||
        !itidy_protected_format(g_protected_session.verify_directory,
                                sizeof(g_protected_session.verify_directory),
                                "%s/verify",
                                g_protected_session.protected_directory) ||
        !itidy_protected_create_directory(
            g_protected_session.protected_directory) ||
        !itidy_protected_create_directory(
            g_protected_session.archive_directory) ||
        !itidy_protected_create_directory(
            g_protected_session.stage_directory) ||
        !itidy_protected_create_directory(
            g_protected_session.verify_directory) ||
        !itidy_join_path(g_protected_session.protected_directory,
                         "restore.txt", journal_path, sizeof(journal_path)))
        return itidy_protected_set_error(
            error, error_size, ITIDY_PROTECTED_ERROR_STORAGE,
            "Unable to initialise protected backup storage");

    g_protected_session.journal_file =
        Open((STRPTR)journal_path, MODE_NEWFILE);
    if (!g_protected_session.journal_file)
        return itidy_protected_set_error(
            error, error_size, ITIDY_PROTECTED_ERROR_JOURNAL,
            "Unable to open protected journal");
    g_protected_session.active = TRUE;
    if (!itidy_protected_hex_path(target_drawer, target_hex,
                                  sizeof(target_hex)))
    {
        (void)Close(g_protected_session.journal_file);
        g_protected_session.journal_file = 0;
        g_protected_session.active = FALSE;
        return itidy_protected_set_error(
            error, error_size, ITIDY_PROTECTED_ERROR_STORAGE,
            "Protected target path is too long");
    }
    length = snprintf(payload, sizeof(payload),
                      "ITIDYPROTECTED VERSION=%u RUN=%u TARGET=%s",
                      (unsigned int)ITIDY_PROTECTED_VERSION,
                      (unsigned int)run_number, target_hex);
    if (length <= 0 || (size_t)length >= sizeof(payload) ||
        !itidy_protected_write_record(payload))
    {
        (void)Close(g_protected_session.journal_file);
        g_protected_session.journal_file = 0;
        g_protected_session.active = FALSE;
        return itidy_protected_set_error(
            error, error_size, ITIDY_PROTECTED_ERROR_JOURNAL,
            "Unable to write protected journal header");
    }
    g_protected_session.sequence = 0;
    return TRUE;
}

BOOL itidy_protected_prepare_path(const char *info_path)
{
    iTidy_ProtectedRecord *record;
    char path_hex[520];
    char archive_hex[520];
    char evidence_hex[520];
    char member_hex[140];
    char payload[ITIDY_PROTECTED_RECORD_CAPACITY];
    BPTR lock = 0;
    LONG io_error;
    ULONG record_sequence;
    int length;

    if (!g_protected_session.active)
        return TRUE;
    if (g_protected_session.blocked || !info_path)
        return FALSE;
    record = itidy_protected_find_record(info_path);
    if (record && record->prepared)
        return TRUE;
    if (!itidy_protected_add_record(info_path, &record))
    {
        g_protected_session.blocked = TRUE;
        return FALSE;
    }

    lock = Lock((STRPTR)info_path, ACCESS_READ);
    if (lock)
    {
        UnLock(lock);
        lock = 0;
        if (!itidy_protected_archive_original(info_path, record))
        {
            g_protected_session.blocked = TRUE;
            return FALSE;
        }
#ifdef ITIDY_TEST_FAULTS
        if (itidy_protected_test_fault("ORIGINAL_CAPTURED"))
        {
            g_protected_session.blocked = TRUE;
            return FALSE;
        }
#endif
        if (!itidy_protected_hex_path(info_path, path_hex,
                                      sizeof(path_hex)) ||
            !itidy_protected_hex_path(record->before_evidence, evidence_hex,
                                      sizeof(evidence_hex)) ||
            !itidy_protected_hex_path(record->archive, archive_hex,
                                      sizeof(archive_hex)) ||
            !itidy_protected_hex_path(record->member, member_hex,
                                      sizeof(member_hex)))
        {
            g_protected_session.blocked = TRUE;
            return FALSE;
        }
        record_sequence = g_protected_session.sequence + 1;
        length = snprintf(payload, sizeof(payload),
            "ORIGINAL SEQ=%lu PATH=%s STATE=PRESENT EVIDENCE=%s "
            "ARCHIVE=%s MEMBER=%s SIZE=%lu CRC=%08lx PROTECTION=%ld",
            (unsigned long)record_sequence, path_hex, evidence_hex,
            archive_hex, member_hex,
            (unsigned long)record->original_size,
            (unsigned long)record->original_crc,
            (long)record->original_protection);
    }
    else
    {
        io_error = IoErr();
        if (io_error != ERROR_OBJECT_NOT_FOUND)
        {
            g_protected_session.blocked = TRUE;
            return FALSE;
        }
        record->original_present = FALSE;
        record->original_verified = TRUE;
        if (!itidy_protected_hex_path(info_path, path_hex,
                                      sizeof(path_hex)))
        {
            g_protected_session.blocked = TRUE;
            return FALSE;
        }
        record_sequence = g_protected_session.sequence + 1;
        length = snprintf(payload, sizeof(payload),
            "ORIGINAL SEQ=%lu PATH=%s STATE=ABSENT",
            (unsigned long)record_sequence, path_hex);
    }
    if (length <= 0 || (size_t)length >= sizeof(payload) ||
        !itidy_protected_write_record(payload))
    {
        g_protected_session.blocked = TRUE;
        return FALSE;
    }
    record->original_sequence = record_sequence;
    record->prepared = TRUE;
    return TRUE;
}

static BOOL itidy_protected_publish(const char *staged_path,
                                    const char *destination_path,
                                    LONG expected_protection,
                                    iTidy_WriteOutcome *outcome)
{
    iTidy_ProtectedRecord *record;
    char evidence_path[ITIDY_PROTECTED_NAME_LIMIT];
    char path_hex[520];
    char evidence_hex[520];
    char before_hex[520];
    char payload[ITIDY_PROTECTED_RECORD_CAPACITY];
    BPTR staged_lock = 0;
    BPTR evidence_lock = 0;
    BPTR destination_lock = 0;
    ULONG staged_size = 0;
    ULONG staged_crc = 0;
    ULONG intent_sequence;
    ULONG before_sequence;
    ULONG before_size;
    ULONG before_crc;
    LONG before_protection;
    LONG publication_protection;
    const char *before_evidence;
    BOOL before_present;
    BOOL mutation_started = FALSE;
    BOOL displaced_created = FALSE;
    BOOL protection_changed = FALSE;
    BOOL protection_uncertain = FALSE;
    int length;

    if (outcome)
        *outcome = ITIDY_WRITE_NONE;
    evidence_path[0] = '\0';
    record = itidy_protected_find_record(destination_path);
    if (!record || !record->prepared || !record->original_verified ||
        g_protected_session.blocked)
        return FALSE;

    if (expected_protection == 0xffffffffL &&
        !itidy_protected_get_file_info(staged_path, NULL,
                                       &expected_protection))
        return FALSE;
    publication_protection = expected_protection & ~FIBF_DELETE;
    if (!SetProtection((STRPTR)staged_path, publication_protection) ||
        !itidy_protected_crc32_file(staged_path, &staged_crc, &staged_size) ||
        !itidy_protected_confirm_file(staged_path, staged_crc, staged_size,
                                      publication_protection) ||
        !itidy_protected_temp_path(destination_path, "proof", evidence_path,
                                   sizeof(evidence_path)))
        return FALSE;

    staged_lock = Lock((STRPTR)staged_path, ACCESS_READ);
    if (!staged_lock ||
        !MakeLink((STRPTR)evidence_path, staged_lock, FALSE))
        goto failed_before;
    evidence_lock = Lock((STRPTR)evidence_path, ACCESS_READ);
    if (!evidence_lock ||
        SameLock(staged_lock, evidence_lock) != LOCK_SAME)
        goto failed_before;
    before_present = record->original_present || record->has_intent;
    if (record->has_intent)
    {
        before_evidence = record->latest_evidence;
        before_sequence = record->intent_sequence;
        before_crc = record->latest_crc;
        before_size = record->latest_size;
        before_protection = record->latest_protection;
    }
    else
    {
        before_evidence = record->before_evidence;
        before_sequence = record->original_sequence;
        before_crc = record->original_crc;
        before_size = record->original_size;
        before_protection = record->original_protection;
    }

    if (before_present)
    {
        destination_lock = Lock((STRPTR)destination_path, ACCESS_READ);
        if (!destination_lock ||
            !itidy_protected_same_object(destination_path,
                                         before_evidence) ||
            !itidy_protected_confirm_file(destination_path,
                                          before_crc, before_size,
                                          before_protection))
            goto failed_before;
        UnLock(destination_lock);
        destination_lock = 0;
        if (!itidy_protected_hex_path(before_evidence, before_hex,
                                      sizeof(before_hex)))
            goto failed_before;
    }
    else
    {
        destination_lock = Lock((STRPTR)destination_path, ACCESS_READ);
        if (destination_lock)
            goto failed_before;
        if (IoErr() != ERROR_OBJECT_NOT_FOUND)
            goto failed_before;
        before_hex[0] = '\0';
    }

    if (!itidy_protected_hex_path(destination_path, path_hex,
                                  sizeof(path_hex)) ||
        !itidy_protected_hex_path(evidence_path, evidence_hex,
                                  sizeof(evidence_hex)))
        goto failed_before;
    intent_sequence = g_protected_session.sequence + 1;
    if (before_present)
        length = snprintf(payload, sizeof(payload),
            "INTENT SEQ=%lu PATH=%s BEFORESEQ=%lu BEFORESTATE=PRESENT "
            "BEFOREEVIDENCE=%s EVIDENCE=%s SIZE=%lu CRC=%08lx PROTECTION=%ld",
            (unsigned long)intent_sequence, path_hex,
            (unsigned long)before_sequence, before_hex,
            evidence_hex, (unsigned long)staged_size,
            (unsigned long)staged_crc, (long)expected_protection);
    else
        length = snprintf(payload, sizeof(payload),
            "INTENT SEQ=%lu PATH=%s BEFORESEQ=%lu BEFORESTATE=ABSENT "
            "EVIDENCE=%s SIZE=%lu CRC=%08lx PROTECTION=%ld",
            (unsigned long)intent_sequence, path_hex,
            (unsigned long)before_sequence, evidence_hex,
            (unsigned long)staged_size, (unsigned long)staged_crc,
            (long)expected_protection);
    if (length <= 0 || (size_t)length >= sizeof(payload) ||
        !itidy_protected_write_record(payload))
        goto failed_before;
#ifdef ITIDY_TEST_FAULTS
    if (itidy_protected_test_fault("INTENT_FLUSHED"))
        goto failed_before;
#endif

    record->intent_sequence = intent_sequence;
    record->has_intent = TRUE;
    itidy_protected_copy_path(record->latest_evidence,
                              sizeof(record->latest_evidence), evidence_path);
    record->latest_size = staged_size;
    record->latest_crc = staged_crc;
    record->latest_protection = expected_protection;

    if (before_present)
    {
        if (!itidy_protected_temp_path(destination_path, "displaced",
                                       record->displaced,
                                       sizeof(record->displaced)))
            goto failed_before;
        if (!itidy_protected_same_object(destination_path,
                                         before_evidence) ||
            !itidy_protected_confirm_file(destination_path,
                                          before_crc, before_size,
                                          before_protection))
            goto failed_before;
        protection_changed = TRUE;
        if (!SetProtection((STRPTR)destination_path,
                           before_protection &
                           ~(FIBF_WRITE | FIBF_DELETE)))
            goto failed_before;
#ifdef ITIDY_TEST_FAULTS
        if (itidy_protected_test_fault(
                "PROTECTION_CLEARED_BEFORE_MOVE"))
        {
            if (destination_lock)
                UnLock(destination_lock);
            if (evidence_lock)
                UnLock(evidence_lock);
            if (staged_lock)
                UnLock(staged_lock);
            if (outcome)
                *outcome = ITIDY_WRITE_UNKNOWN;
            g_protected_session.error_category =
                ITIDY_PROTECTED_ERROR_BLOCKED;
            g_protected_session.blocked = TRUE;
            return FALSE;
        }
#endif
        mutation_started = TRUE;
        if (!Rename((STRPTR)destination_path, (STRPTR)record->displaced))
            goto uncertain;
        displaced_created = TRUE;
        if (!itidy_protected_same_object(record->displaced,
                                         before_evidence))
        {
            if (itidy_protected_path_exists(destination_path) ||
                !Rename((STRPTR)record->displaced,
                        (STRPTR)destination_path))
                goto uncertain;
            displaced_created = FALSE;
            goto failed_before;
        }
    }
    else
    {
        destination_lock = Lock((STRPTR)destination_path, ACCESS_READ);
        if (destination_lock)
            goto failed_before;
        if (IoErr() != ERROR_OBJECT_NOT_FOUND)
            goto failed_before;
        mutation_started = TRUE;
    }

    if (!Rename((STRPTR)staged_path, (STRPTR)destination_path))
    {
        if (displaced_created &&
            !itidy_protected_path_exists(destination_path) &&
            !Rename((STRPTR)record->displaced,
                    (STRPTR)destination_path))
            goto uncertain;
        if (displaced_created)
            displaced_created = FALSE;
        goto uncertain;
    }
    if (!itidy_protected_same_object(destination_path, evidence_path) ||
        !SetProtection((STRPTR)destination_path, expected_protection) ||
        !itidy_protected_confirm_file(destination_path, staged_crc,
                                      staged_size, expected_protection))
        goto uncertain;
#ifdef ITIDY_TEST_FAULTS
    if (itidy_protected_test_fault("PUBLISHED_UNRECORDED"))
        goto uncertain;
#endif
    if (displaced_created &&
        !itidy_protected_delete_unless_missing(record->displaced))
        goto uncertain;
    displaced_created = FALSE;
    if (protection_changed &&
        !SetProtection((STRPTR)before_evidence, before_protection))
        goto uncertain;
    protection_changed = FALSE;

    length = snprintf(payload, sizeof(payload),
        "PUBLISHED SEQ=%lu PATH=%s INTENTSEQ=%lu STATE=VERIFIED",
        (unsigned long)(g_protected_session.sequence + 1), path_hex,
        (unsigned long)intent_sequence);
    if (length <= 0 || (size_t)length >= sizeof(payload) ||
        !itidy_protected_write_record(payload))
    {
        if (mutation_started && outcome)
            *outcome = ITIDY_WRITE_UNKNOWN;
        goto uncertain;
    }
#ifdef ITIDY_TEST_FAULTS
    if (itidy_protected_test_fault("PUBLISHED_RECORDED"))
        goto uncertain;
#endif
    record->published = TRUE;
    if (outcome)
        *outcome = ITIDY_WRITE_YES;
    if (destination_lock)
        UnLock(destination_lock);
    if (evidence_lock)
        UnLock(evidence_lock);
    if (staged_lock)
        UnLock(staged_lock);
    return TRUE;

failed_before:
    if (destination_lock)
        UnLock(destination_lock);
    if (evidence_lock)
        UnLock(evidence_lock);
    if (staged_lock)
        UnLock(staged_lock);
    if (protection_changed &&
        !SetProtection((STRPTR)before_evidence, before_protection))
    {
        g_protected_session.blocked = TRUE;
        protection_uncertain = TRUE;
    }
    if (evidence_path[0] &&
        !itidy_protected_delete_unless_missing(evidence_path))
        g_protected_session.blocked = TRUE;

    if (outcome)
        *outcome = protection_uncertain
            ? ITIDY_WRITE_UNKNOWN : ITIDY_WRITE_NONE;
    g_protected_session.error_category = ITIDY_PROTECTED_ERROR_BLOCKED;
    g_protected_session.blocked = TRUE;
    return FALSE;

uncertain:
    if (destination_lock)
        UnLock(destination_lock);
    if (evidence_lock)
        UnLock(evidence_lock);
    if (staged_lock)
        UnLock(staged_lock);
    if (protection_changed &&
        before_evidence[0] &&
        !SetProtection((STRPTR)before_evidence, before_protection))
        g_protected_session.error_category =
            ITIDY_PROTECTED_ERROR_BLOCKED;

    if (outcome)
        *outcome = ITIDY_WRITE_UNKNOWN;
    g_protected_session.error_category = ITIDY_PROTECTED_ERROR_BLOCKED;
    g_protected_session.blocked = TRUE;
    return FALSE;
}

static BOOL itidy_protected_copy_put_tags(
    const struct TagItem *source, struct TagItem *destination,
    UWORD capacity)
{
    UWORD count = 0;

    if (!source || !destination || capacity == 0)
        return FALSE;
    while (source[count].ti_Tag != TAG_DONE)
    {
        if (count + 1 >= capacity)
            return FALSE;
        destination[count] = source[count];
        if (destination[count].ti_Tag == ICONPUTA_NotifyWorkbench)
            destination[count].ti_Data = FALSE;
        count++;
    }
    destination[count].ti_Tag = TAG_DONE;
    destination[count].ti_Data = 0;
    return TRUE;
}

BOOL itidy_protected_write_disk_object(
    const char *disk_object_path,
    struct DiskObject *disk_object,
    const struct TagItem *put_tags,
    iTidy_WriteOutcome *outcome)
{
    char info_path[ITIDY_PROTECTED_NAME_LIMIT];
    char stage_path[ITIDY_PROTECTED_NAME_LIMIT];
    char stage_info[ITIDY_PROTECTED_NAME_LIMIT];
    struct TagItem stage_tags[16];
    iTidy_ProtectedRecord *record;
    LONG protection = 0xffffffffL;
    BOOL saved;

    if (outcome)
        *outcome = ITIDY_WRITE_NONE;
    if (!g_protected_session.active)
    {
        saved = put_tags
            ? PutIconTagList((STRPTR)disk_object_path, disk_object,
                             (struct TagItem *)put_tags)
            : PutDiskObject((STRPTR)disk_object_path, disk_object);
        if (outcome)
            *outcome = saved ? ITIDY_WRITE_YES : ITIDY_WRITE_FAILED;
        return saved;
    }
    if (g_protected_session.blocked || !disk_object_path || !disk_object)
        return FALSE;
    if (!itidy_build_info_path(disk_object_path, info_path,
                               sizeof(info_path)) ||
        !itidy_protected_prepare_path(info_path) ||
        !itidy_protected_temp_path(info_path, "stage", stage_path,
                                   sizeof(stage_path)) ||
        !itidy_build_info_path(stage_path, stage_info, sizeof(stage_info)) ||
        itidy_protected_path_exists(stage_info))
    {
        g_protected_session.blocked = TRUE;
        return FALSE;
    }
    record = itidy_protected_find_record(info_path);
    if (!record)
    {
        g_protected_session.blocked = TRUE;
        return FALSE;
    }
    if (record->original_present)
        protection = record->original_protection;
    if (put_tags &&
        !itidy_protected_copy_put_tags(put_tags, stage_tags,
                                       sizeof(stage_tags) /
                                       sizeof(stage_tags[0])))
    {
        g_protected_session.blocked = TRUE;
        return FALSE;
    }
    saved = put_tags
        ? PutIconTagList((STRPTR)stage_path, disk_object, stage_tags)
        : PutDiskObject((STRPTR)stage_path, disk_object);
    if (!saved)
    {
        if (outcome)
            *outcome = ITIDY_WRITE_NONE;
        return FALSE;
    }
    if (!itidy_protected_publish(stage_info, info_path, protection, outcome))
    {
        if (!itidy_protected_delete_private_copy(stage_info))
            g_protected_session.blocked = TRUE;
        return FALSE;
    }
    return TRUE;
}

BOOL itidy_protected_copy_file(const char *source_path,
                               const char *destination_path,
                               iTidy_WriteOutcome *outcome)
{
    char stage_path[ITIDY_PROTECTED_NAME_LIMIT];
    iTidy_ProtectedRecord *record;
    LONG protection = 0xffffffffL;

    if (outcome)
        *outcome = ITIDY_WRITE_NONE;
    if (!g_protected_session.active)
        return FALSE;
    if (g_protected_session.blocked || !source_path || !destination_path)
        return FALSE;
    if (!itidy_protected_prepare_path(destination_path) ||
        !itidy_protected_temp_path(destination_path, "stage", stage_path,
                                   sizeof(stage_path)))
    {
        g_protected_session.blocked = TRUE;
        return FALSE;
    }
    record = itidy_protected_find_record(destination_path);
    if (!record)
    {
        g_protected_session.blocked = TRUE;
        return FALSE;
    }
    if (record->original_present)
        protection = record->original_protection;
    if (!itidy_protected_copy_bytes(source_path, stage_path))
    {
        if (!itidy_protected_delete_private_copy(stage_path))
            g_protected_session.blocked = TRUE;
        return FALSE;
    }
    if (!itidy_protected_publish(stage_path, destination_path,
                                 protection, outcome))
    {
        if (!itidy_protected_delete_private_copy(stage_path))
            g_protected_session.blocked = TRUE;
        return FALSE;
    }
    return TRUE;
}

void itidy_protected_backup_finish(iTidy_ProcessResult *result)
{
    char payload[ITIDY_PROTECTED_RECORD_CAPACITY];
    const char *status = "STOPPED";
    int length;

    if (!g_protected_session.active)
        return;
    if (result)
    {
        itidy_protected_copy_path(result->backup_reference,
                                  sizeof(result->backup_reference),
                                  g_protected_session.run_directory);
        if (result->status == ITIDY_PROCESS_SUCCESS)
            status = "COMPLETE";
        else if (result->status == ITIDY_PROCESS_CANCELLED)
            status = "CANCELLED";
    }
    length = snprintf(payload, sizeof(payload),
        "TERMINAL SEQ=%lu STATE=%s BLOCKED=%s",
        (unsigned long)(g_protected_session.sequence + 1), status,
        g_protected_session.blocked ? "YES" : "NO");
    if (length <= 0 || (size_t)length >= sizeof(payload) ||
#ifdef ITIDY_TEST_FAULTS
        itidy_protected_test_fault("TERMINAL") ||
#endif
        !itidy_protected_write_record(payload))
        g_protected_session.blocked = TRUE;
    if (g_protected_session.journal_file &&
        !Close(g_protected_session.journal_file))
    {
        g_protected_session.error_category = ITIDY_PROTECTED_ERROR_JOURNAL;
        g_protected_session.blocked = TRUE;
    }
    g_protected_session.journal_file = 0;
    if (g_protected_session.records)
        whd_free(g_protected_session.records);
    if (result && g_protected_session.blocked)
    {
        if (result->committed_state == ITIDY_COMMITTED_YES)
            result->committed_state = ITIDY_COMMITTED_UNKNOWN;
        result->status = ITIDY_PROCESS_FAILED;
        result->errors++;
    }
    memset(&g_protected_session, 0, sizeof(g_protected_session));
}

BOOL itidy_protected_backup_active(void)
{
    return g_protected_session.active;
}

BOOL itidy_protected_backup_blocked(void)
{
    return g_protected_session.blocked;
}

iTidy_ProtectedError itidy_protected_backup_error(void)
{
    return g_protected_session.error_category;
}

const char *itidy_protected_backup_run_directory(void)
{
    return g_protected_session.active
        ? g_protected_session.run_directory : "";
}

static const char *itidy_protected_token(const char *payload,
                                         const char *key)
{
    size_t key_length = strlen(key);
    const char *p = payload;

    while (*p)
    {
        if ((p == payload || p[-1] == ' ') &&
            strncmp(p, key, key_length) == 0 &&
            p[key_length] == '=')
            return p + key_length + 1;
        p++;
    }
    return NULL;
}

static BOOL itidy_protected_copy_token(const char *payload, const char *key,
                                       char *output, UWORD output_size)
{
    const char *value = itidy_protected_token(payload, key);
    const char *end;
    size_t length;

    if (!value)
        return FALSE;
    end = strchr(value, ' ');
    length = end ? (size_t)(end - value) : strlen(value);
    if (length == 0 || length >= output_size)
        return FALSE;
    memcpy(output, value, length);
    output[length] = '\0';
    return TRUE;
}

static BOOL itidy_protected_parse_ulong_token(const char *payload,
                                              const char *key,
                                              ULONG base,
                                              ULONG *value)
{
    const char *text = itidy_protected_token(payload, key);
    char *end;
    unsigned long parsed;

    if (!text)
        return FALSE;
    parsed = strtoul(text, &end, (int)base);
    if (end == text || (*end && *end != ' ') || parsed > 0xffffffffUL)
        return FALSE;
    *value = (ULONG)parsed;
    return TRUE;
}

static BOOL itidy_protected_parse_long_token(const char *payload,
                                             const char *key, LONG *value)
{
    const char *text = itidy_protected_token(payload, key);
    char *end;
    long parsed;

    if (!text)
        return FALSE;
    parsed = strtol(text, &end, 10);
    if (end == text || (*end && *end != ' '))
        return FALSE;
    *value = (LONG)parsed;
    return TRUE;
}

typedef struct {
    char destination[ITIDY_PROTECTED_NAME_LIMIT];
    char evidence[ITIDY_PROTECTED_NAME_LIMIT];
    char previous_evidence[ITIDY_PROTECTED_NAME_LIMIT];
    char before_evidence[ITIDY_PROTECTED_NAME_LIMIT];
    char recovered_evidence[ITIDY_PROTECTED_NAME_LIMIT];
    char recovery_hold[ITIDY_PROTECTED_NAME_LIMIT];
    char hold_evidence[ITIDY_PROTECTED_NAME_LIMIT];
    char archive[ITIDY_PROTECTED_NAME_LIMIT];
    char member[64];
    ULONG original_size;
    ULONG original_crc;
    LONG original_protection;
    ULONG after_size;
    ULONG after_crc;
    LONG after_protection;
    ULONG previous_after_size;
    ULONG previous_after_crc;
    LONG previous_after_protection;
    ULONG previous_intent_sequence;
    ULONG recovered_size;
    ULONG recovered_crc;
    LONG recovered_protection;
    ULONG hold_size;
    ULONG hold_crc;
    LONG hold_protection;
    ULONG original_sequence;
    ULONG intent_sequence;
    ULONG published_sequence;
    BOOL original_present;
    BOOL has_original;
    BOOL has_intent;
    BOOL has_previous_intent;
    BOOL has_recovery_intent;
    BOOL has_hold_intent;
    BOOL published;
} iTidy_ProtectedRestoreRecord;

static iTidy_ProtectedRestoreRecord *itidy_protected_restore_find(
    iTidy_ProtectedRestoreRecord *records, ULONG count,
    const char *destination)
{
    ULONG i;

    for (i = 0; i < count; i++)
    {
        if (strcmp(records[i].destination, destination) == 0)
            return &records[i];
    }
    return NULL;
}

static BOOL itidy_protected_restore_add(
    iTidy_ProtectedRestoreRecord **records, ULONG *count, ULONG *capacity,
    const char *destination, iTidy_ProtectedRestoreRecord **out)
{
    ULONG next_capacity;
    iTidy_ProtectedRestoreRecord *grown;

    if (*count == *capacity)
    {
        next_capacity = *capacity
            ? *capacity * 2 : ITIDY_PROTECTED_INITIAL_RECORDS;
        if (next_capacity > ITIDY_PROTECTED_MAX_RECORDS ||
            next_capacity < *capacity)
            return FALSE;
        grown = (iTidy_ProtectedRestoreRecord *)whd_malloc(
            next_capacity * sizeof(iTidy_ProtectedRestoreRecord));
        if (!grown)
            return FALSE;
        memset(grown, 0,
               next_capacity * sizeof(iTidy_ProtectedRestoreRecord));
        if (*records)
        {
            memcpy(grown, *records,
                   *count * sizeof(iTidy_ProtectedRestoreRecord));
            whd_free(*records);
        }
        *records = grown;
        *capacity = next_capacity;
    }
    *out = &(*records)[*count];
    memset(*out, 0, sizeof(**out));
    if (!itidy_protected_copy_path((*out)->destination,
                                   sizeof((*out)->destination), destination))
        return FALSE;
    (*count)++;
    return TRUE;
}

static BOOL itidy_protected_destination_in_scope(const char *destination,
                                                  const char *target)
{
    char target_info[ITIDY_PROTECTED_NAME_LIMIT];
    size_t target_length = strlen(target);

    if (target_length == 0 ||
        target_length >= ITIDY_PROTECTED_NAME_LIMIT)
        return FALSE;
    if (target[target_length - 1] == ':')
    {
        if (!itidy_protected_format(target_info, sizeof(target_info),
                                    "%sDisk.info", target))
            return FALSE;
        return strcmp(destination, target_info) == 0 ||
            strncmp(destination, target, target_length) == 0;
    }
    if (!itidy_protected_format(target_info, sizeof(target_info),
                                "%s.info", target))
        return FALSE;
    if (strcmp(destination, target_info) == 0)
        return TRUE;
    if (!itidy_protected_format(target_info, sizeof(target_info),
                                "%s/", target))
        return FALSE;
    return strncmp(destination, target_info, strlen(target_info)) == 0;
}

static BOOL itidy_protected_path_is_canonical(const char *path)
{
    const char *component;
    const char *end;
    const char *colon;

    if (!path || !path[0])
        return FALSE;
    colon = strchr(path, ':');
    if (!colon || colon == path || strchr(colon + 1, ':'))
        return FALSE;
    component = colon + 1;
    while (*component)
    {
        end = strchr(component, '/');
        if (!end)
            end = component + strlen(component);
        if (end == component ||
            end - component == 1 && component[0] == '.' ||
            end - component == 2 &&
            component[0] == '.' && component[1] == '.')
            return FALSE;
        if (!*end)
            return TRUE;
        component = end + 1;
    }
    return TRUE;
}

static BOOL itidy_protected_private_evidence_in_scope(
    const char *destination, const char *evidence)
{
    char destination_parent[ITIDY_PROTECTED_NAME_LIMIT];
    char evidence_parent[ITIDY_PROTECTED_NAME_LIMIT];
    const char *name = strrchr(evidence, '/');

    if (!name)
        name = strrchr(evidence, ':');
    if (!name)
        return FALSE;
    name++;
    return itidy_protected_path_is_canonical(evidence) &&
        strncmp(name, "_itidy_", 7) == 0 &&
        itidy_protected_find_parent(destination, destination_parent,
                                    sizeof(destination_parent)) &&
        itidy_protected_find_parent(evidence, evidence_parent,
                                    sizeof(evidence_parent)) &&
        strcmp(destination_parent, evidence_parent) == 0;
}

static BOOL itidy_protected_parse_restore_journal(
    const char *run_directory, const char *journal_path,
    iTidy_ProtectedRestoreRecord **records_out, ULONG *record_count_out)
{
    BPTR journal = 0;
    iTidy_ProtectedRestoreRecord *records = NULL;
    iTidy_ProtectedRestoreRecord *record;
    ULONG record_count = 0;
    ULONG record_capacity = 0;
    ULONG expected_sequence = 1;
    ULONG sequence;
    ULONG declared_length;
    ULONG expected_crc;
    char line[ITIDY_PROTECTED_RECORD_CAPACITY];
    char encoded[520];
    char state[16];
    char decoded[ITIDY_PROTECTED_NAME_LIMIT];
    char target[ITIDY_PROTECTED_NAME_LIMIT];
    char archive_root[ITIDY_PROTECTED_NAME_LIMIT];
    char archive_parent[ITIDY_PROTECTED_NAME_LIMIT];
    char crc_text[9];
    char *length_text;
    char *end;
    char *payload;
    size_t line_length;
    BOOL success = FALSE;
    BOOL header_seen = FALSE;
    BOOL terminal_seen = FALSE;
    LONG read_error;

    *records_out = NULL;
    *record_count_out = 0;
    target[0] = '\0';
    if (!itidy_protected_format(archive_root, sizeof(archive_root),
                                "%s/protected/archives/",
                                run_directory))
        return FALSE;
    journal = Open((STRPTR)journal_path, MODE_OLDFILE);
    if (!journal)
        return FALSE;
    while (FGets(journal, line, sizeof(line)))
    {
        line_length = strlen(line);
        if (line_length == 0 ||
            line_length >= sizeof(line) - 1)
            goto cleanup;
        if (line[line_length - 1] != '\n')
        {
            break;
        }
        line[--line_length] = '\0';
        if (strncmp(line, "REC ", 4) != 0 || line_length <= 13 ||
            line[12] != ' ')
            goto cleanup;
        memcpy(crc_text, line + 4, 8);
        crc_text[8] = '\0';
        expected_crc = strtoul(crc_text, &end, 16);
        if (end != crc_text + 8)
            goto cleanup;
        length_text = line + 13;
        declared_length = strtoul(length_text, &end, 10);
        if (end == length_text || *end != ' ')
            goto cleanup;
        payload = end + 1;
        if (strlen(payload) != declared_length ||
            declared_length >= ITIDY_PROTECTED_RECORD_CAPACITY ||
            itidy_protected_record_crc(payload) != expected_crc)
            goto cleanup;

        if (!header_seen)
        {
            if (!itidy_protected_copy_token(payload, "TARGET", encoded,
                                            sizeof(encoded)) ||
                !itidy_protected_decode_hex(encoded, target,
                                            sizeof(target)))
                goto cleanup;
            if (strncmp(payload, "ITIDYPROTECTED ", 15) != 0 ||
                !itidy_protected_path_is_canonical(target) ||
                !itidy_protected_copy_token(payload, "VERSION", state,
                                            sizeof(state)) ||
                strcmp(state, "2") != 0 ||
                !itidy_protected_token(payload, "RUN") ||
                !itidy_protected_token(payload, "TARGET"))
                goto cleanup;
            header_seen = TRUE;
            continue;
        }
        if (terminal_seen)
            goto cleanup;
        if (!itidy_protected_parse_ulong_token(payload, "SEQ", 10,
                                               &sequence) ||
            sequence != expected_sequence++)
            goto cleanup;
        if (strncmp(payload, "TERMINAL ", 9) == 0)
        {
            if (!itidy_protected_copy_token(payload, "STATE", state,
                                            sizeof(state)) ||
                strcmp(state, "COMPLETE") != 0 &&
                strcmp(state, "CANCELLED") != 0 &&
                strcmp(state, "STOPPED") != 0 ||
                !itidy_protected_copy_token(payload, "BLOCKED", state,
                                            sizeof(state)) ||
                strcmp(state, "YES") != 0 &&
                strcmp(state, "NO") != 0)
                goto cleanup;
            terminal_seen = TRUE;
            continue;
        }
        if (!itidy_protected_copy_token(payload, "PATH", encoded,
                                        sizeof(encoded)) ||
            !itidy_protected_decode_hex(encoded, decoded, sizeof(decoded)))
            goto cleanup;
        record = itidy_protected_restore_find(records, record_count, decoded);
        if (!itidy_protected_path_is_canonical(decoded) ||
            !itidy_protected_destination_in_scope(decoded, target))
            goto cleanup;
        if (!record &&
            !itidy_protected_restore_add(&records, &record_count,
                                         &record_capacity, decoded, &record))
            goto cleanup;

        if (strncmp(payload, "ORIGINAL ", 9) == 0)
        {
            if (record->has_original ||
                !itidy_protected_copy_token(payload, "STATE", state,
                                            sizeof(state)))
                goto cleanup;
            if (strcmp(state, "ABSENT") == 0)
                record->original_present = FALSE;
            else if (strcmp(state, "PRESENT") == 0)
            {
                record->original_present = TRUE;
                if (!itidy_protected_copy_token(payload, "EVIDENCE", encoded,
                                                sizeof(encoded)) ||
                    !itidy_protected_decode_hex(encoded,
                        record->before_evidence,
                        sizeof(record->before_evidence)) ||
                    !itidy_protected_copy_token(payload, "ARCHIVE", encoded,
                                                sizeof(encoded)) ||
                    !itidy_protected_decode_hex(encoded, record->archive,
                                                sizeof(record->archive)) ||
                    !itidy_protected_copy_token(payload, "MEMBER", encoded,
                                                sizeof(encoded)) ||
                    !itidy_protected_decode_hex(encoded, record->member,
                                                sizeof(record->member)) ||
                    strlen(record->member) <= 5 ||
                    strcmp(record->member + strlen(record->member) - 5,
                           ".info") != 0 ||
                    strchr(record->member, '/') ||
                    strchr(record->member, ':') ||
                    !itidy_protected_parse_ulong_token(payload, "SIZE", 10,
                        &record->original_size) ||
                    !itidy_protected_parse_ulong_token(payload, "CRC", 16,
                        &record->original_crc) ||
                    !itidy_protected_parse_long_token(payload, "PROTECTION",
                        &record->original_protection))
                    goto cleanup;
                if (!itidy_protected_private_evidence_in_scope(
                        record->destination, record->before_evidence) ||
                    !itidy_protected_path_is_canonical(record->archive) ||
                    !itidy_protected_find_parent(record->archive,
                                                 archive_parent,
                                                 sizeof(archive_parent)) ||
                    strcmp(archive_parent, archive_root) != 0)
                    goto cleanup;
            }
            else
                goto cleanup;
            record->original_sequence = sequence;
            record->has_original = TRUE;
        }
        else if (strncmp(payload, "INTENT ", 7) == 0)
        {
            ULONG before_sequence;
            ULONG next_after_size;
            ULONG next_after_crc;
            LONG next_after_protection;
            char next_evidence[ITIDY_PROTECTED_NAME_LIMIT];
            BOOL previous_present = record->original_present;

            if (!record->has_original)
                goto cleanup;
            if (!itidy_protected_parse_ulong_token(payload, "BEFORESEQ",
                                                   10, &before_sequence))
                goto cleanup;
            if (record->has_intent)
            {
                if (!record->published ||
                    before_sequence != record->intent_sequence)
                    goto cleanup;
                previous_present = TRUE;
            }
            else if (before_sequence != record->original_sequence)
                goto cleanup;
            if (
                !itidy_protected_copy_token(payload, "BEFORESTATE", state,
                                            sizeof(state)) ||
                ((strcmp(state, "PRESENT") == 0) !=
                 previous_present) ||
                strcmp(state, "ABSENT") != 0 &&
                strcmp(state, "PRESENT") != 0)
                goto cleanup;
            if (previous_present &&
                (!itidy_protected_copy_token(payload, "BEFOREEVIDENCE",
                                              encoded, sizeof(encoded)) ||
                 !itidy_protected_decode_hex(encoded, decoded,
                                             sizeof(decoded)) ||
                 strcmp(decoded, record->has_intent
                        ? record->evidence
                        : record->before_evidence) != 0))
                goto cleanup;
            if (!itidy_protected_copy_token(payload, "EVIDENCE", encoded,
                                            sizeof(encoded)) ||
                !itidy_protected_decode_hex(encoded, next_evidence,
                                            sizeof(next_evidence)) ||
                !itidy_protected_parse_ulong_token(payload, "SIZE", 10,
                    &next_after_size) ||
                !itidy_protected_parse_ulong_token(payload, "CRC", 16,
                    &next_after_crc) ||
                !itidy_protected_parse_long_token(payload, "PROTECTION",
                    &next_after_protection))
                goto cleanup;
            if (!itidy_protected_private_evidence_in_scope(
                    record->destination, next_evidence))
                goto cleanup;
            if (record->has_intent)
            {
                itidy_protected_copy_path(record->previous_evidence,
                    sizeof(record->previous_evidence), record->evidence);
                record->previous_intent_sequence = record->intent_sequence;
                record->previous_after_size = record->after_size;
                record->previous_after_crc = record->after_crc;
                record->previous_after_protection = record->after_protection;
                record->has_previous_intent = TRUE;
            }
            itidy_protected_copy_path(record->evidence,
                                      sizeof(record->evidence),
                                      next_evidence);
            record->after_size = next_after_size;
            record->after_crc = next_after_crc;
            record->after_protection = next_after_protection;
            record->intent_sequence = sequence;
            record->has_intent = TRUE;
            record->published = FALSE;
            record->published_sequence = 0;
        }
        else if (strncmp(payload, "PUBLISHED ", 10) == 0)
        {
            ULONG intent_sequence;

            if (!record->has_intent || record->published ||
                !itidy_protected_parse_ulong_token(payload, "INTENTSEQ", 10,
                                                   &intent_sequence) ||
                intent_sequence != record->intent_sequence ||
                !itidy_protected_copy_token(payload, "STATE", state,
                                            sizeof(state)) ||
                strcmp(state, "VERIFIED") != 0)
                goto cleanup;
            record->published = TRUE;
            record->published_sequence = sequence;
        }
        else
            goto cleanup;
    }
    read_error = IoErr();
    if (journal && !Close(journal))
        goto cleanup;
    journal = 0;
    if (!header_seen || read_error != 0)
        goto cleanup;
    success = TRUE;
    *records_out = records;
    *record_count_out = record_count;

cleanup:
    if (journal)
        (void)Close(journal);
    if (!success)
    {
        if (records)
            whd_free(records);
    }
    return success;
}

static BOOL itidy_protected_append_recovery_record(
    const char *run_directory, const char *payload)
{
    char progress_path[ITIDY_PROTECTED_NAME_LIMIT];
    char protected_path[ITIDY_PROTECTED_NAME_LIMIT];
    char line[ITIDY_PROTECTED_RECORD_CAPACITY];
    BPTR progress = 0;
    BPTR lock = 0;
    ULONG crc;
    LONG valid_length = 0;
    char existing_line[ITIDY_PROTECTED_RECORD_CAPACITY];
    BOOL torn_tail = FALSE;
    int length;
    BOOL success = FALSE;
    BOOL created = FALSE;

    if (!itidy_join_path(run_directory, "protected", protected_path,
                         sizeof(protected_path)) ||
        !itidy_join_path(protected_path, "recovery.txt", progress_path,
                         sizeof(progress_path)))
        return FALSE;
    lock = Lock((STRPTR)progress_path, ACCESS_READ);
    if (lock)
    {
        UnLock(lock);
        progress = Open((STRPTR)progress_path, MODE_READWRITE);
        if (!progress)
            goto cleanup;
        while (FGets(progress, existing_line, sizeof(existing_line)))
        {
            size_t existing_length = strlen(existing_line);
            if (existing_length == 0)
                goto cleanup;
            if (existing_line[existing_length - 1] != '\n')
            {
                torn_tail = TRUE;
                break;
            }
            if (valid_length + (LONG)existing_length < valid_length)
                goto cleanup;
            valid_length += (LONG)existing_length;
        }
        if (IoErr() != 0)
            goto cleanup;
        if (torn_tail &&
            SetFileSize(progress, valid_length, OFFSET_BEGINNING) !=
                valid_length)
            goto cleanup;
        if (Seek(progress, 0, OFFSET_END) < 0 && IoErr() != 0)
            goto cleanup;
    }
    else if (IoErr() == ERROR_OBJECT_NOT_FOUND)
    {
        progress = Open((STRPTR)progress_path, MODE_NEWFILE);
        if (!progress)
            goto cleanup;
        created = TRUE;
    }
    else
        return FALSE;

    if (created)
    {
        const char *header = "ITIDYRECOVERY VERSION=2";
        crc = itidy_protected_record_crc(header);
        length = snprintf(line, sizeof(line), "REC %08lx %lu %s\n",
                          (unsigned long)crc, (unsigned long)strlen(header),
                          header);
        if (length <= 0 || (size_t)length >= sizeof(line) ||
            Write(progress, line, length) != length ||
            !Flush(progress))
            goto cleanup;
    }
    crc = itidy_protected_record_crc(payload);
    length = snprintf(line, sizeof(line), "REC %08lx %lu %s\n",
                      (unsigned long)crc, (unsigned long)strlen(payload),
                      payload);
    if (length <= 0 || (size_t)length >= sizeof(line) ||
        Write(progress, line, length) != length ||
        !Flush(progress))
        goto cleanup;
    success = TRUE;

cleanup:
    if (progress && !Close(progress))
        success = FALSE;
    if (!success && created &&
        !itidy_protected_delete_unless_missing(progress_path))
        success = FALSE;
    return success;
}

static BOOL itidy_protected_record_recovery_intent(
    const char *run_directory, const char *destination,
    const char *staged_path, ULONG restored_size, ULONG restored_crc,
    LONG staged_protection, LONG restored_protection)
{
    char evidence_path[ITIDY_PROTECTED_NAME_LIMIT];
    char destination_hex[ITIDY_PROTECTED_NAME_LIMIT * 2 + 1];
    char evidence_hex[ITIDY_PROTECTED_NAME_LIMIT * 2 + 1];
    char payload[ITIDY_PROTECTED_RECORD_CAPACITY];
    BPTR staged_lock = 0;
    BPTR evidence_lock = 0;
    BOOL success = FALSE;
    int length;

    if (!itidy_protected_temp_path(destination, "recovery_proof",
                                   evidence_path, sizeof(evidence_path)))
        return FALSE;
    staged_lock = Lock((STRPTR)staged_path, ACCESS_READ);
    if (!staged_lock ||
        !MakeLink((STRPTR)evidence_path, staged_lock, FALSE))
        goto cleanup;
    evidence_lock = Lock((STRPTR)evidence_path, ACCESS_READ);
    if (!evidence_lock ||
        SameLock(staged_lock, evidence_lock) != LOCK_SAME ||
        !itidy_protected_confirm_file(staged_path, restored_crc,
                                      restored_size,
                                      staged_protection) ||
        !itidy_protected_hex_path(destination, destination_hex,
                                  sizeof(destination_hex)) ||
        !itidy_protected_hex_path(evidence_path, evidence_hex,
                                  sizeof(evidence_hex)))
        goto cleanup;
    length = snprintf(payload, sizeof(payload),
        "RECOVERY PATH=%s EVIDENCE=%s SIZE=%lu CRC=%08lx PROTECTION=%ld",
        destination_hex, evidence_hex,
        (unsigned long)restored_size, (unsigned long)restored_crc,
        (long)restored_protection);
    if (length <= 0 || (size_t)length >= sizeof(payload) ||
        !itidy_protected_append_recovery_record(run_directory, payload))
        goto cleanup;
    success = TRUE;

cleanup:
    if (evidence_lock)
        UnLock(evidence_lock);
    if (staged_lock)
        UnLock(staged_lock);
    if (!success)
        (void)itidy_protected_delete_unless_missing(evidence_path);
    return success;
}

static BOOL itidy_protected_record_restore_hold(
    const char *run_directory, const char *destination,
    const char *hold_path, const char *owned_evidence,
    ULONG owned_size, ULONG owned_crc, LONG owned_protection)
{
    char destination_hex[ITIDY_PROTECTED_NAME_LIMIT * 2 + 1];
    char hold_hex[ITIDY_PROTECTED_NAME_LIMIT * 2 + 1];
    char evidence_hex[ITIDY_PROTECTED_NAME_LIMIT * 2 + 1];
    char payload[ITIDY_PROTECTED_RECORD_CAPACITY];
    int length;

    if (!itidy_protected_hex_path(destination, destination_hex,
                                  sizeof(destination_hex)) ||
        !itidy_protected_hex_path(hold_path, hold_hex, sizeof(hold_hex)) ||
        !itidy_protected_hex_path(owned_evidence, evidence_hex,
                                  sizeof(evidence_hex)))
        return FALSE;
    length = snprintf(payload, sizeof(payload),
        "RESTORE_HOLD PATH=%s HOLD=%s EVIDENCE=%s SIZE=%lu CRC=%08lx "
        "PROTECTION=%ld",
        destination_hex, hold_hex, evidence_hex, (unsigned long)owned_size,
        (unsigned long)owned_crc, (long)owned_protection);
    return length > 0 && (size_t)length < sizeof(payload) &&
        itidy_protected_append_recovery_record(run_directory, payload);
}

static BOOL itidy_protected_parse_recovery_journal(
    const char *run_directory, iTidy_ProtectedRestoreRecord *records,
    ULONG record_count)
{
    char progress_path[ITIDY_PROTECTED_NAME_LIMIT];
    char protected_path[ITIDY_PROTECTED_NAME_LIMIT];
    char line[ITIDY_PROTECTED_RECORD_CAPACITY];
    char crc_text[9];
    char encoded[520];
    char decoded[ITIDY_PROTECTED_NAME_LIMIT];
    char evidence[ITIDY_PROTECTED_NAME_LIMIT];
    BPTR progress = 0;
    ULONG expected_crc;
    ULONG declared_length;
    ULONG recovered_size;
    ULONG recovered_crc;
    LONG recovered_protection;
    char *length_text;
    char *end;
    char *payload;
    size_t line_length;
    BOOL header_seen = FALSE;
    BOOL success = FALSE;
    iTidy_ProtectedRestoreRecord *record;

    if (!itidy_join_path(run_directory, "protected", protected_path,
                         sizeof(protected_path)) ||
        !itidy_join_path(protected_path, "recovery.txt", progress_path,
                         sizeof(progress_path)))
        return FALSE;
    progress = Open((STRPTR)progress_path, MODE_OLDFILE);
    if (!progress)
        return IoErr() == ERROR_OBJECT_NOT_FOUND;
    while (FGets(progress, line, sizeof(line)))
    {
        line_length = strlen(line);
        if (line_length == 0 || line_length >= sizeof(line) - 1)
            goto cleanup;
        if (line[line_length - 1] != '\n')
        {
            break;
        }
        line[--line_length] = '\0';
        if (strncmp(line, "REC ", 4) != 0 || line_length <= 13 ||
            line[12] != ' ' ||
            line_length >= ITIDY_PROTECTED_RECORD_CAPACITY)
            goto cleanup;
        memcpy(crc_text, line + 4, 8);
        crc_text[8] = '\0';
        expected_crc = strtoul(crc_text, &end, 16);
        if (end != crc_text + 8)
            goto cleanup;
        length_text = line + 13;
        declared_length = strtoul(length_text, &end, 10);
        if (end == length_text || *end != ' ')
            goto cleanup;
        payload = end + 1;
        if (strlen(payload) != declared_length ||
            itidy_protected_record_crc(payload) != expected_crc)
            goto cleanup;
        if (!header_seen)
        {
            if (strcmp(payload, "ITIDYRECOVERY VERSION=2") != 0)
                goto cleanup;
            header_seen = TRUE;
            continue;
        }
        if (strncmp(payload, "RECOVERY ", 9) != 0 &&
            strncmp(payload, "RESTORE_HOLD ", 13) != 0)
            goto cleanup;
        if (!itidy_protected_copy_token(payload, "PATH", encoded,
                                        sizeof(encoded)) ||
            !itidy_protected_decode_hex(encoded, decoded, sizeof(decoded)))
            goto cleanup;
        record = itidy_protected_restore_find(records, record_count, decoded);
        if (!record ||
            !itidy_protected_copy_token(payload, "EVIDENCE", encoded,
                                        sizeof(encoded)) ||
            !itidy_protected_decode_hex(encoded, evidence,
                                        sizeof(evidence)) ||
            !itidy_protected_parse_ulong_token(payload, "SIZE", 10,
                                               &recovered_size) ||
            !itidy_protected_parse_ulong_token(payload, "CRC", 16,
                                               &recovered_crc) ||
            !itidy_protected_parse_long_token(payload, "PROTECTION",
                                              &recovered_protection))
            goto cleanup;
        if (strncmp(payload, "RESTORE_HOLD ", 13) == 0)
        {
            char hold_path[ITIDY_PROTECTED_NAME_LIMIT];

            if (!itidy_protected_copy_token(payload, "HOLD", encoded,
                                            sizeof(encoded)) ||
                !itidy_protected_decode_hex(encoded, hold_path,
                                            sizeof(hold_path)) ||
                !itidy_protected_private_evidence_in_scope(
                    record->destination, evidence) ||
                !itidy_protected_private_evidence_in_scope(
                    record->destination, hold_path) ||
                !itidy_protected_copy_path(record->recovery_hold,
                    sizeof(record->recovery_hold), hold_path) ||
                !itidy_protected_copy_path(record->hold_evidence,
                    sizeof(record->hold_evidence), evidence))
                goto cleanup;
            record->hold_size = recovered_size;
            record->hold_crc = recovered_crc;
            record->hold_protection = recovered_protection;
            record->has_hold_intent = TRUE;
        }
        else
        {
            if (!itidy_protected_private_evidence_in_scope(
                    record->destination, evidence) ||
                !itidy_protected_copy_path(record->recovered_evidence,
                    sizeof(record->recovered_evidence), evidence))
                goto cleanup;
            record->recovered_size = recovered_size;
            record->recovered_crc = recovered_crc;
            record->recovered_protection = recovered_protection;
            record->has_recovery_intent = TRUE;
        }
    }
    if (!header_seen || IoErr() != 0)
        goto cleanup;
    success = TRUE;

cleanup:
    if (progress && !Close(progress))
        success = FALSE;
    return success;
}

static BOOL itidy_protected_rollback_hold(
    const char *hold_path, const char *destination,
    const char *owned_evidence, ULONG expected_crc,
    ULONG expected_size, LONG expected_protection)
{
    if (itidy_protected_path_exists(destination) ||
        !Rename((STRPTR)hold_path, (STRPTR)destination))
        return FALSE;
    return SetProtection((STRPTR)destination, expected_protection) &&
        itidy_protected_same_object(destination, owned_evidence) &&
        itidy_protected_confirm_file(destination, expected_crc,
                                     expected_size, expected_protection);
}

BOOL itidy_protected_run_restore(RestoreContext *restore,
                                 const char *run_directory,
                                 BOOL restore_windows)
{
    char journal_path[ITIDY_PROTECTED_NAME_LIMIT];
    char verify_directory[ITIDY_PROTECTED_NAME_LIMIT];
    char extracted[ITIDY_PROTECTED_NAME_LIMIT];
    char stage_path[ITIDY_PROTECTED_NAME_LIMIT];
    char hold_path[ITIDY_PROTECTED_NAME_LIMIT];
    char destination_base[ITIDY_PROTECTED_NAME_LIMIT];
    char extracted_base[ITIDY_PROTECTED_NAME_LIMIT];
    char icon_output_base[ITIDY_PROTECTED_NAME_LIMIT];
    char icon_output_info[ITIDY_PROTECTED_NAME_LIMIT];
    iTidy_ProtectedRestoreRecord *records = NULL;
    iTidy_ProtectedRestoreRecord *record;
    ULONG record_count = 0;
    ULONG restored = 0;
    ULONG conflicts = 0;
    ULONG i;
    struct DiskObject *current_icon = NULL;
    struct DiskObject *original_icon = NULL;
    BPTR current_lock = 0;
    BOOL current_exists;
    BOOL current_is_after;
    BOOL current_is_after_temporary;
    BOOL current_is_before;
    BOOL current_is_before_temporary;
    BOOL current_is_before_mutable;
    BOOL current_is_previous_after;
    BOOL current_is_previous_after_temporary;
    BOOL current_is_previous_after_mutable;
    BOOL current_is_recovered;
    BOOL current_is_recovered_temporary;
    BOOL need_restore;
    BOOL hold_created;
    const char *owned_evidence;
    LONG owned_protection;
    LONG restore_publication_protection;
    ULONG check_crc;
    ULONG check_size;
    LONG check_protection;
    ULONG restored_crc;
    ULONG restored_size;
    BOOL use_before_link;

    if (!restore || !run_directory)
        return FALSE;
    if (!itidy_join_path(run_directory, "protected/restore.txt",
                         journal_path, sizeof(journal_path)))
    {
        restore->stats.archivesFailed++;
        itidy_protected_set_error(
            restore->lastError, sizeof(restore->lastError),
            ITIDY_PROTECTED_ERROR_STORAGE,
            "Protected journal path is too long");
        return FALSE;
    }
    if (!itidy_protected_parse_restore_journal(
            run_directory, journal_path, &records, &record_count))
    {
        restore->stats.archivesFailed++;
        strncpy(restore->lastError,
                "Protected journal is missing, invalid or incomplete",
                sizeof(restore->lastError) - 1);
        restore->lastError[sizeof(restore->lastError) - 1] = '\0';
        return FALSE;
    }
    if (!itidy_protected_parse_recovery_journal(run_directory, records,
                                                record_count))
    {
        whd_free(records);
        restore->stats.archivesFailed++;
        strncpy(restore->lastError,
                "Protected recovery journal is invalid",
                sizeof(restore->lastError) - 1);
        restore->lastError[sizeof(restore->lastError) - 1] = '\0';
        return FALSE;
    }
    if (record_count == 0)
    {
        whd_free(records);
        restore->stats.archivesFailed++;
        itidy_protected_set_error(
            restore->lastError, sizeof(restore->lastError),
            ITIDY_PROTECTED_ERROR_FILESYSTEM_UNVERIFIED,
            "Protected journal contains no restorable destinations");
        return FALSE;
    }
    for (i = 0; i < record_count; i++)
    {
        if (!itidy_protected_filesystem_validated(
                records[i].destination))
        {
            whd_free(records);
            restore->stats.archivesFailed++;
            itidy_protected_set_error(
                restore->lastError, sizeof(restore->lastError),
                ITIDY_PROTECTED_ERROR_FILESYSTEM_UNVERIFIED,
                "No protected filesystem identity validation is available");
            return FALSE;
        }
    }
    if (!restore->environment_quiescent)
    {
        whd_free(records);
        restore->stats.archivesFailed++;
        itidy_protected_set_error(
            restore->lastError, sizeof(restore->lastError),
            ITIDY_PROTECTED_ERROR_RESTORE_NOT_QUIESCENT,
            "Protected restore requires explicit quiescent-environment proof");
        return FALSE;
    }
    if (!itidy_join_path(run_directory, "protected/restore-stage",
                         verify_directory, sizeof(verify_directory)) ||
        !itidy_protected_create_directory(verify_directory))
    {
        whd_free(records);
        restore->stats.archivesFailed++;
        itidy_protected_set_error(
            restore->lastError, sizeof(restore->lastError),
            ITIDY_PROTECTED_ERROR_STORAGE,
            "Unable to create protected restore staging directory");
        return FALSE;
    }
#ifdef ITIDY_TEST_FAULTS
    if (itidy_protected_test_fault("RESTORE_PARSED"))
    {
        whd_free(records);
        restore->stats.archivesFailed++;
        strncpy(restore->lastError,
                "Protected restore fault after journal validation",
                sizeof(restore->lastError) - 1);
        restore->lastError[sizeof(restore->lastError) - 1] = '\0';
        return FALSE;
    }
#endif

    for (i = 0; i < record_count; i++)
    {
        record = &records[i];
        extracted[0] = '\0';
        stage_path[0] = '\0';
        icon_output_info[0] = '\0';
        current_icon = NULL;
        original_icon = NULL;
        if (!record->has_intent)
            continue;
        hold_created = FALSE;
        current_is_after = FALSE;
        current_is_after_temporary = FALSE;
        current_is_before = FALSE;
        current_is_before_temporary = FALSE;
        current_is_before_mutable = FALSE;
        current_is_previous_after = FALSE;
        current_is_previous_after_temporary = FALSE;
        current_is_previous_after_mutable = FALSE;
        current_is_recovered = FALSE;
        current_is_recovered_temporary = FALSE;
        current_lock = Lock((STRPTR)record->destination, ACCESS_READ);
        current_exists = current_lock != 0;
        if (current_lock)
        {
            UnLock(current_lock);
            current_lock = 0;
            if (itidy_protected_same_object(record->destination,
                                            record->evidence) &&
                itidy_protected_confirm_file(record->destination,
                    record->after_crc, record->after_size,
                    record->after_protection))
                current_is_after = TRUE;
            else if (itidy_protected_same_object(record->destination,
                                                 record->evidence) &&
                     itidy_protected_confirm_file(record->destination,
                         record->after_crc, record->after_size,
                         record->after_protection & ~FIBF_DELETE))
                current_is_after_temporary = TRUE;
            if (record->original_present &&
                itidy_protected_same_object(record->destination,
                                            record->before_evidence) &&
                itidy_protected_confirm_file(record->destination,
                    record->original_crc, record->original_size,
                    record->original_protection))
                current_is_before = TRUE;
            else if (record->original_present &&
                     itidy_protected_same_object(record->destination,
                                                 record->before_evidence) &&
                     itidy_protected_confirm_file(record->destination,
                         record->original_crc, record->original_size,
                         record->original_protection & ~FIBF_DELETE))
                current_is_before_temporary = TRUE;
            else if (record->original_present &&
                     itidy_protected_same_object(record->destination,
                                                 record->before_evidence) &&
                     itidy_protected_confirm_file(record->destination,
                         record->original_crc, record->original_size,
                         record->original_protection &
                         ~(FIBF_WRITE | FIBF_DELETE)))
                current_is_before_mutable = TRUE;
            if (record->has_previous_intent &&
                !record->published &&
                itidy_protected_same_object(record->destination,
                                            record->previous_evidence) &&
                itidy_protected_confirm_file(record->destination,
                    record->previous_after_crc,
                    record->previous_after_size,
                    record->previous_after_protection))
                current_is_previous_after = TRUE;
            else if (record->has_previous_intent &&
                     !record->published &&
                     itidy_protected_same_object(record->destination,
                                                 record->previous_evidence) &&
                     itidy_protected_confirm_file(record->destination,
                         record->previous_after_crc,
                         record->previous_after_size,
                         record->previous_after_protection & ~FIBF_DELETE))
                current_is_previous_after_temporary = TRUE;
            else if (record->has_previous_intent &&
                     !record->published &&
                     itidy_protected_same_object(record->destination,
                                                 record->previous_evidence) &&
                     itidy_protected_confirm_file(record->destination,
                         record->previous_after_crc,
                         record->previous_after_size,
                         record->previous_after_protection &
                         ~(FIBF_WRITE | FIBF_DELETE)))
                current_is_previous_after_mutable = TRUE;
            if (record->has_recovery_intent &&
                itidy_protected_same_object(record->destination,
                                            record->recovered_evidence) &&
                itidy_protected_confirm_file(record->destination,
                    record->recovered_crc, record->recovered_size,
                    record->recovered_protection))
                current_is_recovered = TRUE;
            else if (record->has_recovery_intent &&
                     itidy_protected_same_object(record->destination,
                                                 record->recovered_evidence) &&
                     itidy_protected_confirm_file(record->destination,
                         record->recovered_crc, record->recovered_size,
                         record->recovered_protection & ~FIBF_DELETE))
                current_is_recovered_temporary = TRUE;
        }
        else if (IoErr() != ERROR_OBJECT_NOT_FOUND)
        {
            conflicts++;
            continue;
        }

        if (!current_exists && record->has_hold_intent &&
            itidy_protected_path_exists(record->recovery_hold))
        {
            if (!itidy_protected_same_object(record->recovery_hold,
                                             record->hold_evidence) ||
                !itidy_protected_confirm_file(record->recovery_hold,
                    record->hold_crc, record->hold_size,
                    record->hold_protection & ~FIBF_DELETE) ||
                !itidy_protected_copy_path(hold_path, sizeof(hold_path),
                                           record->recovery_hold))
            {
                conflicts++;
                continue;
            }
            owned_evidence = record->hold_evidence;
            owned_protection = record->hold_protection;
            hold_created = TRUE;
        }

        if (!record->original_present && !current_exists)
        {
            if (hold_created &&
                !itidy_protected_delete_unless_missing(hold_path))
            {
                conflicts++;
                continue;
            }
            restored++;
            continue;
        }
        if (record->original_present && current_is_before)
        {
            restored++;
            continue;
        }
        if (record->original_present &&
            (current_is_before_temporary || current_is_before_mutable))
        {
            if (!SetProtection((STRPTR)record->destination,
                               record->original_protection) ||
                !itidy_protected_confirm_file(record->destination,
                    record->original_crc, record->original_size,
                    record->original_protection))
            {
                conflicts++;
                continue;
            }
            restored++;
            continue;
        }
        if (current_is_recovered)
        {
            restored++;
            continue;
        }
        if (current_is_recovered_temporary)
        {
            if (!SetProtection((STRPTR)record->destination,
                               record->recovered_protection) ||
                !itidy_protected_confirm_file(record->destination,
                    record->recovered_crc, record->recovered_size,
                    record->recovered_protection))
            {
                conflicts++;
                continue;
            }
            restored++;
            continue;
        }
        if (current_exists && !current_is_after &&
            !current_is_after_temporary &&
            !current_is_previous_after &&
            !current_is_previous_after_temporary &&
            !current_is_previous_after_mutable)
        {
            conflicts++;
            continue;
        }

        current_icon = NULL;
        original_icon = NULL;
        icon_output_info[0] = '\0';
        if (record->original_present &&
            !restore_windows &&
            strlen(record->destination) > 5 &&
            strcmp(record->destination +
                   strlen(record->destination) - 5, ".info") == 0)
        {
            if (!itidy_protected_copy_path(destination_base,
                                           sizeof(destination_base),
                                           record->destination))
            {
                conflicts++;
                continue;
            }
            destination_base[strlen(destination_base) - 5] = '\0';
            current_icon = GetDiskObject((STRPTR)destination_base);
        }
        if (current_exists)
        {
            owned_evidence = current_is_after ||
                             current_is_after_temporary
                ? record->evidence : record->previous_evidence;
            owned_protection = current_is_after ||
                               current_is_after_temporary
                ? record->after_protection
                : record->previous_after_protection;
            if (!itidy_protected_temp_path(record->destination,
                                           "restore_hold", hold_path,
                                           sizeof(hold_path)) ||
                !itidy_protected_same_object(record->destination,
                                             owned_evidence) ||
                !itidy_protected_record_restore_hold(
                    run_directory, record->destination, hold_path,
                    owned_evidence,
                    current_is_after ||
                    current_is_after_temporary
                        ? record->after_size
                        : record->previous_after_size,
                    current_is_after ||
                    current_is_after_temporary
                        ? record->after_crc
                        : record->previous_after_crc,
                    owned_protection))
            {
                conflicts++;
                if (current_icon)
                    FreeDiskObject(current_icon);
                continue;
            }
            if (!SetProtection((STRPTR)record->destination,
                               owned_protection & ~FIBF_DELETE) ||
                !itidy_protected_confirm_file(
                    record->destination,
                    current_is_after || current_is_after_temporary
                        ? record->after_crc : record->previous_after_crc,
                    current_is_after || current_is_after_temporary
                        ? record->after_size : record->previous_after_size,
                    owned_protection & ~FIBF_DELETE))
            {
                conflicts++;
                if (!SetProtection((STRPTR)record->destination,
                                   owned_protection) ||
                    !itidy_protected_confirm_file(
                        record->destination,
                        current_is_after || current_is_after_temporary
                            ? record->after_crc
                            : record->previous_after_crc,
                        current_is_after || current_is_after_temporary
                            ? record->after_size
                            : record->previous_after_size,
                        owned_protection))
                    conflicts++;
                if (current_icon)
                    FreeDiskObject(current_icon);
                continue;
            }
#ifdef ITIDY_TEST_FAULTS
            if (itidy_protected_test_fault(
                    "RESTORE_PROTECTION_CLEARED"))
            {
                if (current_icon)
                    FreeDiskObject(current_icon);
                conflicts++;
                break;
            }
#endif
            if (!Rename((STRPTR)record->destination, (STRPTR)hold_path))
            {
                conflicts++;
                if (!SetProtection((STRPTR)record->destination,
                                   owned_protection) ||
                    !itidy_protected_confirm_file(
                        record->destination,
                        current_is_after ||
                        current_is_after_temporary
                            ? record->after_crc
                            : record->previous_after_crc,
                        current_is_after ||
                        current_is_after_temporary
                            ? record->after_size
                            : record->previous_after_size,
                        owned_protection))
                    conflicts++;
                if (current_icon)
                    FreeDiskObject(current_icon);
                continue;
            }
            hold_created = TRUE;
            if (!itidy_protected_same_object(hold_path, owned_evidence))
            {
                conflicts++;
                if (current_icon)
                    FreeDiskObject(current_icon);
                if (!itidy_protected_rollback_hold(
                        hold_path, record->destination, owned_evidence,
                        current_is_after || current_is_after_temporary
                            ? record->after_crc
                            : record->previous_after_crc,
                        current_is_after || current_is_after_temporary
                            ? record->after_size
                            : record->previous_after_size,
                        owned_protection))
                    conflicts++;
                continue;
            }
#ifdef ITIDY_TEST_FAULTS
            if (itidy_protected_test_fault("RESTORE_AFTER_HOLD"))
            {
                if (!itidy_protected_rollback_hold(
                        hold_path, record->destination, owned_evidence,
                        current_is_after || current_is_after_temporary
                            ? record->after_crc
                            : record->previous_after_crc,
                        current_is_after || current_is_after_temporary
                            ? record->after_size
                            : record->previous_after_size,
                        owned_protection))
                    conflicts++;
                if (current_icon)
                    FreeDiskObject(current_icon);
                conflicts++;
                continue;
            }
#endif
        }

        if (!record->original_present)
        {
            if (!itidy_protected_delete_unless_missing(hold_path))
            {
                conflicts++;
                continue;
            }
            restored++;
            continue;
        }

        restored_crc = record->original_crc;
        restored_size = record->original_size;
        use_before_link = restore_windows ||
            strlen(record->destination) <= 5 ||
            strcmp(record->destination +
                   strlen(record->destination) - 5, ".info") != 0 ||
            current_icon && !current_icon->do_DrawerData;
        if (use_before_link &&
            !itidy_protected_confirm_file(record->before_evidence,
                                          record->original_crc,
                                          record->original_size,
                                          record->original_protection))
            use_before_link = FALSE;
        if (!itidy_protected_temp_path(record->destination, "restore_stage",
                                       stage_path, sizeof(stage_path)))
        {
            conflicts++;
            if (current_icon)
                FreeDiskObject(current_icon);
            if (hold_created &&
                !itidy_protected_rollback_hold(
                    hold_path, record->destination, owned_evidence,
                    current_is_after || current_is_after_temporary
                        ? record->after_crc : record->previous_after_crc,
                    current_is_after || current_is_after_temporary
                        ? record->after_size : record->previous_after_size,
                    owned_protection))
                conflicts++;
            continue;
        }

        need_restore = FALSE;
        if (use_before_link)
        {
            if (itidy_protected_copy_bytes(record->before_evidence,
                                           stage_path))
                need_restore = itidy_protected_crc32_file(
                    stage_path, &restored_crc, &restored_size) &&
                    restored_crc == record->original_crc &&
                    restored_size == record->original_size;
        }
        else
        {
            if (itidy_join_path(verify_directory, record->member, extracted,
                                sizeof(extracted)) &&
                !itidy_protected_path_exists(extracted) &&
                TestLhaArchive(restore->lhaPath, record->archive) &&
                ExtractFileFromArchive(restore->lhaPath, record->archive,
                                        record->member, verify_directory) &&
                itidy_protected_crc32_file(extracted, &check_crc,
                                           &check_size) &&
                check_crc == record->original_crc &&
                check_size == record->original_size)
            {
                strcpy(extracted_base, extracted);
                extracted_base[strlen(extracted_base) - 5] = '\0';
                original_icon = GetDiskObject((STRPTR)extracted_base);
                if (current_icon && original_icon &&
                    current_icon->do_DrawerData &&
                    original_icon->do_DrawerData)
                {
                    struct DrawerData *current_drawer =
                        (struct DrawerData *)current_icon->do_DrawerData;
                    struct DrawerData *original_drawer =
                        (struct DrawerData *)original_icon->do_DrawerData;
                    original_drawer->dd_NewWindow =
                        current_drawer->dd_NewWindow;
                    original_drawer->dd_ViewModes =
                        current_drawer->dd_ViewModes;
                    original_drawer->dd_Flags = current_drawer->dd_Flags;
                    if (itidy_protected_format(icon_output_base,
                            sizeof(icon_output_base), "%s.restore",
                            extracted_base) &&
                        itidy_build_info_path(icon_output_base,
                                              icon_output_info,
                                              sizeof(icon_output_info)) &&
                        !itidy_protected_path_exists(icon_output_info) &&
                        PutDiskObject((STRPTR)icon_output_base,
                                      original_icon) &&
                        itidy_protected_copy_bytes(icon_output_info,
                                                   stage_path) &&
                        itidy_protected_crc32_file(stage_path, &restored_crc,
                                                   &restored_size))
                        need_restore = TRUE;
                }
                else if (original_icon &&
                         (!current_icon || !original_icon->do_DrawerData) &&
                         itidy_protected_copy_bytes(extracted, stage_path))
                    need_restore = itidy_protected_crc32_file(
                        stage_path, &restored_crc, &restored_size);
                else if (!current_icon || !original_icon)
                    need_restore = FALSE;
            }
        }
        if (!need_restore)
        {
            conflicts++;
            if (current_icon)
                FreeDiskObject(current_icon);
            if (original_icon)
                FreeDiskObject(original_icon);
            if (icon_output_info[0])
                (void)itidy_protected_delete_private_copy(
                    icon_output_info);
            if (extracted[0])
                (void)itidy_protected_delete_private_copy(extracted);
            (void)itidy_protected_delete_private_copy(stage_path);
            if (hold_created &&
                (!itidy_protected_rollback_hold(
                    hold_path, record->destination, owned_evidence,
                    current_is_after || current_is_after_temporary
                        ? record->after_crc : record->previous_after_crc,
                    current_is_after || current_is_after_temporary
                        ? record->after_size : record->previous_after_size,
                    owned_protection)))
                conflicts++;
            continue;
        }
        if (current_icon)
            FreeDiskObject(current_icon);
        if (original_icon)
            FreeDiskObject(original_icon);
        if (icon_output_info[0] &&
            !itidy_protected_delete_private_copy(icon_output_info))
            conflicts++;
        if (extracted[0] &&
            !itidy_protected_delete_private_copy(extracted))
            conflicts++;
        restore_publication_protection =
            record->original_protection & ~FIBF_DELETE;
        if (!SetProtection((STRPTR)stage_path,
                           restore_publication_protection) ||
            !itidy_protected_confirm_file(stage_path, restored_crc,
                                          restored_size,
                                          restore_publication_protection))
        {
            conflicts++;
            (void)itidy_protected_delete_private_copy(stage_path);
            if (hold_created &&
                !itidy_protected_rollback_hold(
                    hold_path, record->destination, owned_evidence,
                    current_is_after || current_is_after_temporary
                        ? record->after_crc : record->previous_after_crc,
                    current_is_after || current_is_after_temporary
                        ? record->after_size : record->previous_after_size,
                    owned_protection))
                conflicts++;
            continue;
        }
        if (!itidy_protected_record_recovery_intent(
                run_directory, record->destination, stage_path,
                restored_size, restored_crc,
                restore_publication_protection,
                record->original_protection))
        {
            conflicts++;
            (void)itidy_protected_delete_private_copy(stage_path);
            if (hold_created &&
                !itidy_protected_rollback_hold(
                    hold_path, record->destination, owned_evidence,
                    current_is_after || current_is_after_temporary
                        ? record->after_crc : record->previous_after_crc,
                    current_is_after || current_is_after_temporary
                        ? record->after_size : record->previous_after_size,
                    owned_protection))
                conflicts++;
            continue;
        }
        if (!Rename((STRPTR)stage_path, (STRPTR)record->destination) ||
            !SetProtection((STRPTR)record->destination,
                           record->original_protection) ||
            !itidy_protected_confirm_file(record->destination, restored_crc,
                                          restored_size,
                                          record->original_protection))
        {
            conflicts++;
            if (hold_created &&
                !itidy_protected_path_exists(record->destination) &&
                !itidy_protected_rollback_hold(
                    hold_path, record->destination, owned_evidence,
                    current_is_after || current_is_after_temporary
                        ? record->after_crc : record->previous_after_crc,
                    current_is_after || current_is_after_temporary
                        ? record->after_size : record->previous_after_size,
                    owned_protection))
                conflicts++;
            continue;
        }
#ifdef ITIDY_TEST_FAULTS
        if (itidy_protected_test_fault("RESTORE_AFTER_PUBLICATION"))
            conflicts++;
#endif
        if (hold_created &&
            !itidy_protected_delete_unless_missing(hold_path))
        {
            conflicts++;
            continue;
        }
        restored++;
    }

    whd_free(records);
    restore->stats.archivesRestored += (UWORD)restored;
    if (conflicts)
    {
        restore->stats.archivesFailed += (UWORD)conflicts;
        strncpy(restore->lastError,
                "Protected restore preserved conflicting occupants",
                sizeof(restore->lastError) - 1);
        restore->lastError[sizeof(restore->lastError) - 1] = '\0';
        return FALSE;
    }
    return TRUE;
}
