#include <dos/dos.h>
#include <exec/types.h>
#include <proto/dos.h>
#include <proto/exec.h>

#include <stdio.h>
#include <string.h>

#define ITIDY_PROBE_PATH_LIMIT 512
#define ITIDY_PROBE_TOKEN "ITIDY_DISPOSABLE"

static BOOL itidy_probe_join(const char *directory, const char *name,
                             char *path, UWORD path_size)
{
    int length;
    const char *separator = "/";

    if (!directory || !name || !path || path_size == 0)
        return FALSE;
    if (directory[strlen(directory) ? strlen(directory) - 1 : 0] == ':' ||
        directory[strlen(directory) ? strlen(directory) - 1 : 0] == '/')
        separator = "";
    length = snprintf(path, path_size, "%s%s%s",
                      directory, separator, name);
    return length > 0 && (size_t)length < path_size;
}

static BOOL itidy_probe_write_one(const char *path, UBYTE value)
{
    BPTR file = Open((STRPTR)path, MODE_NEWFILE);
    BOOL success;

    if (!file)
        return FALSE;
    success = Write(file, (APTR)&value, 1) == 1 && Flush(file);
    if (!Close(file))
        success = FALSE;
    return success;
}

static BOOL itidy_probe_absent(const char *path)
{
    BPTR lock = Lock((STRPTR)path, ACCESS_READ);

    if (lock)
    {
        UnLock(lock);
        return FALSE;
    }
    return IoErr() == ERROR_OBJECT_NOT_FOUND;
}

static BOOL itidy_probe_delete(const char *path)
{
    if (DeleteFile((STRPTR)path))
        return TRUE;
    return IoErr() == ERROR_OBJECT_NOT_FOUND;
}

static BOOL itidy_probe_same(const char *first, const char *second)
{
    BPTR first_lock = Lock((STRPTR)first, ACCESS_READ);
    BPTR second_lock = 0;
    BOOL same = FALSE;

    if (!first_lock)
    {
        Printf("Lock failed for %s, IoErr=%ld\n",
               (ULONG)first, IoErr());
        return FALSE;
    }
    second_lock = Lock((STRPTR)second, ACCESS_READ);
    if (!second_lock)
    {
        Printf("Lock failed for %s, IoErr=%ld\n",
               (ULONG)second, IoErr());
        UnLock(first_lock);
        return FALSE;
    }
    same = SameLock(first_lock, second_lock) == LOCK_SAME;
    Printf("SameLock %s / %s -> %s\n", (ULONG)first, (ULONG)second,
           same ? (ULONG)"SAME" : (ULONG)"DIFFERENT");
    UnLock(second_lock);
    UnLock(first_lock);
    return same;
}

static BOOL itidy_probe_read_one(const char *path, UBYTE expected)
{
    BPTR file = Open((STRPTR)path, MODE_OLDFILE);
    UBYTE value = 0;
    BOOL success;

    if (!file)
        return FALSE;
    success = Read(file, &value, 1) == 1 && value == expected;
    if (!Close(file))
        success = FALSE;
    Printf("Read %s -> %02lx, expected %02lx, %s\n",
           (ULONG)path, (ULONG)value, (ULONG)expected,
           success ? (ULONG)"OK" : (ULONG)"BAD");
    return success;
}

static BOOL itidy_probe_create(const char *directory,
                               char *object, char *proof)
{
    BPTR object_lock = 0;
    BOOL success = FALSE;

    if (!itidy_probe_join(directory, "_itidy_identity_object.tmp",
                          object, ITIDY_PROBE_PATH_LIMIT) ||
        !itidy_probe_join(directory, "_itidy_identity_proof.tmp",
                          proof, ITIDY_PROBE_PATH_LIMIT) ||
        !itidy_probe_delete(proof) || !itidy_probe_delete(object) ||
        !itidy_probe_write_one(object, 'P'))
    {
        Printf("CREATE setup failed, IoErr=%ld\n", IoErr());
        return FALSE;
    }
    object_lock = Lock((STRPTR)object, ACCESS_READ);
    if (!object_lock)
    {
        Printf("CREATE lock failed, IoErr=%ld\n", IoErr());
        return FALSE;
    }
    if (MakeLink((STRPTR)proof, object_lock, FALSE))
        success = itidy_probe_same(object, proof);
    else
        Printf("MakeLink failed, IoErr=%ld\n", IoErr());
    UnLock(object_lock);
    Printf("CREATE %s\n", success ? (ULONG)"OK" : (ULONG)"FAILED");
    return success;
}

static BOOL itidy_probe_check(const char *directory)
{
    char object[ITIDY_PROBE_PATH_LIMIT];
    char proof[ITIDY_PROBE_PATH_LIMIT];
    BOOL success;

    if (!itidy_probe_join(directory, "_itidy_identity_object.tmp",
                          object, sizeof(object)) ||
        !itidy_probe_join(directory, "_itidy_identity_proof.tmp",
                          proof, sizeof(proof)))
        return FALSE;
    success = itidy_probe_same(object, proof) &&
              itidy_probe_read_one(object, 'P') &&
              itidy_probe_read_one(proof, 'P');
    Printf("CHECK %s\n", success ? (ULONG)"OK" : (ULONG)"FAILED");
    return success;
}

static BOOL itidy_probe_rename(const char *directory)
{
    char object[ITIDY_PROBE_PATH_LIMIT];
    char proof[ITIDY_PROBE_PATH_LIMIT];
    char moved[ITIDY_PROBE_PATH_LIMIT];
    BOOL success;

    if (!itidy_probe_join(directory, "_itidy_identity_object.tmp",
                          object, sizeof(object)) ||
        !itidy_probe_join(directory, "_itidy_identity_proof.tmp",
                          proof, sizeof(proof)) ||
        !itidy_probe_join(directory, "_itidy_identity_moved.tmp",
                          moved, sizeof(moved)) ||
        !itidy_probe_delete(moved) ||
        !Rename((STRPTR)object, (STRPTR)moved))
    {
        Printf("RENAME failed, IoErr=%ld\n", IoErr());
        return FALSE;
    }
    success = itidy_probe_absent(object) &&
              itidy_probe_same(moved, proof) &&
              itidy_probe_read_one(proof, 'P');
    Printf("RENAME %s\n", success ? (ULONG)"OK" : (ULONG)"FAILED");
    return success;
}

static BOOL itidy_probe_replace(const char *directory, UBYTE replacement,
                                BOOL expect_different)
{
    char object[ITIDY_PROBE_PATH_LIMIT];
    char moved[ITIDY_PROBE_PATH_LIMIT];
    char proof[ITIDY_PROBE_PATH_LIMIT];
    BOOL success;

    if (!itidy_probe_join(directory, "_itidy_identity_object.tmp",
                          object, sizeof(object)) ||
        !itidy_probe_join(directory, "_itidy_identity_moved.tmp",
                          moved, sizeof(moved)) ||
        !itidy_probe_join(directory, "_itidy_identity_proof.tmp",
                          proof, sizeof(proof)))
        return FALSE;
    if (itidy_probe_delete(moved) &&
        itidy_probe_delete(object) &&
        itidy_probe_write_one(object, replacement))
    {
        BPTR proof_lock = Lock((STRPTR)proof, ACCESS_READ);
        BPTR object_lock = Lock((STRPTR)object, ACCESS_READ);
        LONG same = LOCK_SAME;

        if (proof_lock && object_lock)
            same = SameLock(proof_lock, object_lock);
        if (object_lock)
            UnLock(object_lock);
        if (proof_lock)
            UnLock(proof_lock);
        success = (same != LOCK_SAME) == expect_different &&
                  itidy_probe_read_one(proof, 'P') &&
                  itidy_probe_read_one(object, replacement);
    }
    else
        success = FALSE;
    Printf("REPLACE %s\n", success ? (ULONG)"OK" : (ULONG)"FAILED");
    return success;
}

static BOOL itidy_probe_edit(const char *directory)
{
    char object[ITIDY_PROBE_PATH_LIMIT];
    char proof[ITIDY_PROBE_PATH_LIMIT];
    BPTR file = 0;
    UBYTE replacement = 'E';
    BOOL success;

    if (!itidy_probe_join(directory, "_itidy_identity_object.tmp",
                          object, sizeof(object)) ||
        !itidy_probe_join(directory, "_itidy_identity_proof.tmp",
                          proof, sizeof(proof)))
        return FALSE;
    file = Open((STRPTR)object, MODE_READWRITE);
    if (!file)
        return FALSE;
    success = Seek(file, 0, OFFSET_BEGINNING) == 0 &&
              Write(file, &replacement, 1) == 1 &&
              Flush(file);
    if (!Close(file))
        success = FALSE;
    if (!success)
    {
        return FALSE;
    }
    success = itidy_probe_same(object, proof) &&
              itidy_probe_read_one(object, 'E') &&
              itidy_probe_read_one(proof, 'E');
    Printf("EDIT %s\n", success ? (ULONG)"OK" : (ULONG)"FAILED");
    return success;
}

static BOOL itidy_probe_swap(const char *directory)
{
    char object[ITIDY_PROBE_PATH_LIMIT];
    char proof[ITIDY_PROBE_PATH_LIMIT];
    char moved[ITIDY_PROBE_PATH_LIMIT];
    char other[ITIDY_PROBE_PATH_LIMIT];
    BOOL success = FALSE;

    if (!itidy_probe_join(directory, "_itidy_identity_object.tmp",
                          object, sizeof(object)) ||
        !itidy_probe_join(directory, "_itidy_identity_proof.tmp",
                          proof, sizeof(proof)) ||
        !itidy_probe_join(directory, "_itidy_identity_moved.tmp",
                          moved, sizeof(moved)) ||
        !itidy_probe_join(directory, "_itidy_identity_other.tmp",
                          other, sizeof(other)) ||
        !itidy_probe_delete(moved) ||
        !itidy_probe_delete(other) ||
        !itidy_probe_write_one(other, 'Q') ||
        !Rename((STRPTR)object, (STRPTR)moved) ||
        !Rename((STRPTR)other, (STRPTR)object) ||
        !Rename((STRPTR)moved, (STRPTR)other))
        return FALSE;
    success = itidy_probe_same(other, proof) &&
              itidy_probe_read_one(other, 'P') &&
              itidy_probe_read_one(object, 'Q') &&
              itidy_probe_read_one(proof, 'P');
    Printf("SWAP %s\n", success ? (ULONG)"OK" : (ULONG)"FAILED");
    return success;
}

static BOOL itidy_probe_clean(const char *directory)
{
    char object[ITIDY_PROBE_PATH_LIMIT];
    char proof[ITIDY_PROBE_PATH_LIMIT];
    char moved[ITIDY_PROBE_PATH_LIMIT];
    char other[ITIDY_PROBE_PATH_LIMIT];
    BOOL success;

    success = itidy_probe_join(directory, "_itidy_identity_object.tmp",
                               object, sizeof(object)) &&
              itidy_probe_join(directory, "_itidy_identity_proof.tmp",
                               proof, sizeof(proof)) &&
              itidy_probe_join(directory, "_itidy_identity_moved.tmp",
                               moved, sizeof(moved)) &&
              itidy_probe_join(directory, "_itidy_identity_other.tmp",
                               other, sizeof(other)) &&
              itidy_probe_delete(object) &&
              itidy_probe_delete(proof) &&
              itidy_probe_delete(moved) &&
              itidy_probe_delete(other);
    Printf("CLEAN %s\n", success ? (ULONG)"OK" : (ULONG)"FAILED");
    return success;
}

static BOOL itidy_probe_hold_guard(const char *directory, BOOL present)
{
    char object[ITIDY_PROBE_PATH_LIMIT];
    char stage[ITIDY_PROBE_PATH_LIMIT];
    char displaced[ITIDY_PROBE_PATH_LIMIT];
    char replacement[ITIDY_PROBE_PATH_LIMIT];
    const char *result_path = present
        ? "T:iTidy-guard-present-result.txt"
        : "T:iTidy-guard-absent-result.txt";
    const char *ready_path = present
        ? "T:iTidy-guard-present-ready.txt"
        : "T:iTidy-guard-absent-ready.txt";
    BPTR result_file = 0;
    BPTR target_lock = 0;
    BOOL success = FALSE;
    BOOL conflict = FALSE;

    (void)itidy_probe_delete(result_path);
    (void)itidy_probe_delete(ready_path);
    if (!itidy_probe_join(directory,
                          present
                              ? "_itidy_guard_object.tmp"
                              : "_itidy_guard_absent.tmp",
                          object, sizeof(object)) ||
        !itidy_probe_join(directory,
                          present
                              ? "_itidy_guard_stage.tmp"
                              : "_itidy_guard_absent_stage.tmp",
                          stage, sizeof(stage)) ||
        !itidy_probe_join(directory, "_itidy_guard_displaced.tmp",
                          displaced, sizeof(displaced)) ||
        !itidy_probe_join(directory, "_itidy_guard_competitor.tmp",
                          replacement, sizeof(replacement)))
        return FALSE;
    if (present)
        (void)itidy_probe_delete(object);
    (void)itidy_probe_delete(stage);
    (void)itidy_probe_delete(displaced);
    (void)itidy_probe_delete(replacement);
    if (present && !itidy_probe_write_one(object, 'O'))
        return FALSE;
    if (!itidy_probe_write_one(stage, 'S'))
        return FALSE;
    if (!itidy_probe_write_one(replacement, 'C'))
        return FALSE;
    if (present)
    {
        target_lock = Lock((STRPTR)object, ACCESS_WRITE);
        if (!target_lock)
        {
            Printf("Guard target lock failed, IoErr=%ld\n", IoErr());
            return FALSE;
        }
    }
    Printf("GUARD_READY %s\n",
           present ? (ULONG)"PRESENT" : (ULONG)"ABSENT");
    result_file = Open((STRPTR)ready_path, MODE_NEWFILE);
    if (!result_file)
        return FALSE;
    FPrintf(result_file, "READY\n");
    if (!Close(result_file))
        return FALSE;
    Delay(500);
    if (present)
    {
        success = Rename((STRPTR)object, (STRPTR)displaced) &&
                  Rename((STRPTR)stage, (STRPTR)object) &&
                  itidy_probe_read_one(object, 'S') &&
                  itidy_probe_read_one(displaced, 'O');
    }
    else
    {
        if (itidy_probe_absent(object))
            success = Rename((STRPTR)stage, (STRPTR)object) &&
                      itidy_probe_read_one(object, 'S');
        else
        {
            conflict = TRUE;
            success = itidy_probe_read_one(object, 'C');
        }
    }
    if (target_lock)
        UnLock(target_lock);
    if (!conflict)
        (void)itidy_probe_delete(object);
    (void)itidy_probe_delete(stage);
    (void)itidy_probe_delete(displaced);
    (void)itidy_probe_delete(replacement);
    Printf("GUARD_%s %s\n",
           present ? (ULONG)"PRESENT" : (ULONG)"ABSENT",
           conflict ? (ULONG)"CONFLICT" :
               (success ? (ULONG)"OK" : (ULONG)"FAILED"));
    result_file = Open((STRPTR)result_path, MODE_NEWFILE);
    if (!result_file)
        return FALSE;
    FPrintf(result_file, "GUARD_%s %s\n",
            present ? (ULONG)"PRESENT" : (ULONG)"ABSENT",
            conflict ? (ULONG)"CONFLICT" :
                (success ? (ULONG)"OK" : (ULONG)"FAILED"));
    if (!Close(result_file))
        return FALSE;
    return success;
}

static BOOL itidy_probe_compete(const char *directory, BOOL present)
{
    char object[ITIDY_PROBE_PATH_LIMIT];
    char replacement[ITIDY_PROBE_PATH_LIMIT];
    char displaced[ITIDY_PROBE_PATH_LIMIT];
    BOOL blocked = FALSE;

    if (!itidy_probe_join(directory,
                          present
                              ? "_itidy_guard_object.tmp"
                              : "_itidy_guard_absent.tmp",
                          object, sizeof(object)) ||
        !itidy_probe_join(directory, "_itidy_guard_competitor.tmp",
                          replacement, sizeof(replacement)) ||
        !itidy_probe_join(directory, "_itidy_guard_competitor_displaced.tmp",
                          displaced, sizeof(displaced)))
        return FALSE;
    (void)itidy_probe_delete(displaced);
    if (present)
    {
        if (Rename((STRPTR)object, (STRPTR)displaced))
            blocked = FALSE;
        else
            blocked = TRUE;
        if (!blocked &&
            !Rename((STRPTR)replacement, (STRPTR)object))
            (void)Rename((STRPTR)displaced, (STRPTR)object);
    }
    else
        blocked = !Rename((STRPTR)replacement, (STRPTR)object);
    if (!blocked)
    {
        Printf("COMPETE_%s writer unexpectedly succeeded, IoErr=%ld\n",
               present ? (ULONG)"PRESENT" : (ULONG)"ABSENT", IoErr());
        if (present)
        {
            (void)itidy_probe_delete(object);
            (void)itidy_probe_delete(displaced);
        }
    }
    else
        Printf("COMPETE_%s blocked with IoErr=%ld\n",
               present ? (ULONG)"PRESENT" : (ULONG)"ABSENT", IoErr());
    (void)itidy_probe_delete(replacement);
    (void)itidy_probe_delete(displaced);
    return blocked;
}

int main(int argc, char **argv)
{
    char object[ITIDY_PROBE_PATH_LIMIT];
    char proof[ITIDY_PROBE_PATH_LIMIT];
    BOOL success = FALSE;

    PutStr((STRPTR)"iTidy protected identity probe\n");
    if (argc != 4 || strcmp(argv[3], ITIDY_PROBE_TOKEN) != 0)
    {
        PutStr((STRPTR)
            "Usage: iTidyIdentityProbe CREATE|CHECK|RENAME|REPLACE|CLEAN "
            "<disposable-directory> ITIDY_DISPOSABLE\n");
        return 10;
    }
    if (strcmp(argv[1], "CREATE") == 0)
        success = itidy_probe_create(argv[2], object, proof);
    else if (strcmp(argv[1], "CHECK") == 0)
        success = itidy_probe_check(argv[2]);
    else if (strcmp(argv[1], "RENAME") == 0)
        success = itidy_probe_rename(argv[2]);
    else if (strcmp(argv[1], "REPLACE") == 0)
        success = itidy_probe_replace(argv[2], 'R', TRUE);
    else if (strcmp(argv[1], "REPLACE_IDENTICAL") == 0)
        success = itidy_probe_replace(argv[2], 'P', TRUE);
    else if (strcmp(argv[1], "EDIT") == 0)
        success = itidy_probe_edit(argv[2]);
    else if (strcmp(argv[1], "SWAP") == 0)
        success = itidy_probe_swap(argv[2]);
    else if (strcmp(argv[1], "CLEAN") == 0)
        success = itidy_probe_clean(argv[2]);
    else if (strcmp(argv[1], "HOLD_PRESENT") == 0)
        success = itidy_probe_hold_guard(argv[2], TRUE);
    else if (strcmp(argv[1], "HOLD_ABSENT") == 0)
        success = itidy_probe_hold_guard(argv[2], FALSE);
    else if (strcmp(argv[1], "COMPETE_PRESENT") == 0)
        success = itidy_probe_compete(argv[2], TRUE);
    else if (strcmp(argv[1], "COMPETE_ABSENT") == 0)
        success = itidy_probe_compete(argv[2], FALSE);
    else
    {
        PutStr((STRPTR)"Unknown probe command\n");
        return 10;
    }
    return success ? 0 : 20;
}
