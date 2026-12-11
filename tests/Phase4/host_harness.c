/* Native-only fault and registration tests for the production host source. */
#include <exec/types.h>
#include <exec/ports.h>
#include <rexx/storage.h>
#include <dos/dostags.h>
#include <proto/exec.h>
#include <proto/dos.h>
#include <proto/rexxsyslib.h>
#include <stdio.h>
#include <string.h>

#include "../../src/itidy_arexx_host.h"

struct RxsLib *RexxSysBase;
static const char *mode;
static int opens, closes, ports_created, ports_deleted, replies, arg_calls;
static int ownership_error;
static int barrier_failed;
static struct MsgPort *barrier_reply;

struct test_message {
    struct Message message;
    LONG stage;
    LONG success;
};

struct Library *itidy_test_open_library(const char *name, ULONG version)
{
    ++opens;
    if (strcmp(mode, "NO_LIBRARY") == 0)
        return NULL;
    return OpenLibrary((STRPTR)name, version);
}

void itidy_test_close_library(struct Library *library)
{
    ++closes;
    CloseLibrary(library);
}

struct MsgPort *itidy_test_create_port(void)
{
    struct MsgPort *port;
    if (strcmp(mode, "NO_PORT") == 0)
        return NULL;
    port = CreateMsgPort();
    if (port)
        ++ports_created;
    return port;
}

void itidy_test_delete_port(struct MsgPort *port)
{
    ++ports_deleted;
    DeleteMsgPort(port);
}

struct MsgPort *itidy_test_find_port(const char *name)
{
    if (strcmp(mode, "NO_REXX") == 0 && strcmp(name, "REXX") == 0)
        return NULL;
    return FindPort((STRPTR)name);
}

UBYTE *itidy_test_create_argstring(UBYTE *text, ULONG length)
{
    ++arg_calls;
    if (strcmp(mode, "RESULT") == 0 && arg_calls == 1)
        return NULL;
    return CreateArgstring(text, length);
}

void itidy_test_reply(struct Message *message)
{
    if (strcmp(mode, "RESULT") == 0)
    {
        struct RexxMsg *rx = (struct RexxMsg *)message;
        const char *expected = replies == 1 ? "VERSION" : "QUIT";
        ULONG length = strlen(expected);
        if (message->mn_Length < sizeof(*rx) || !rx->rm_Args[0] ||
            LengthArgstring((UBYTE *)rx->rm_Args[0]) != length ||
            memcmp(rx->rm_Args[0], expected, length) != 0 ||
            rx->rm_Result1 != (replies == 0 ? 20 : 0) ||
            (replies == 0 ? rx->rm_Result2 != 0 : rx->rm_Result2 == 0))
            ownership_error = 1;
    }
    ++replies;
    ReplyMsg(message);
}

static BOOL exchange(LONG stage, LONG success)
{
    struct test_message msg;
    struct MsgPort *coordinator;
    memset(&msg, 0, sizeof(msg));
    msg.message.mn_Node.ln_Type = NT_MESSAGE;
    msg.message.mn_Length = sizeof(msg);
    msg.message.mn_ReplyPort = barrier_reply;
    msg.stage = stage;
    msg.success = success;
    Forbid();
    coordinator = FindPort((STRPTR)"ITIDY.PHASE4.BARRIER");
    if (coordinator)
        PutMsg(coordinator, (struct Message *)&msg);
    Permit();
    if (!coordinator)
        return FALSE;
    WaitPort(barrier_reply);
    return GetMsg(barrier_reply) == (struct Message *)&msg;
}

void itidy_test_registration_barrier(void)
{
    if (strcmp(mode, "RACE") == 0 && !exchange(1, 0))
        barrier_failed = 1;
}

static int coordinate(void)
{
    struct MsgPort *port = CreateMsgPort();
    struct test_message *ready[2];
    struct test_message *outcomes[2];
    struct test_message *finished[2];
    int successes;
    int i, launched = 0, failed = 0;
    if (!port)
        return 20;
    port->mp_Node.ln_Name = (STRPTR)"ITIDY.PHASE4.BARRIER";
    Forbid();
    if (FindPort(port->mp_Node.ln_Name))
    {
        Permit();
        DeleteMsgPort(port);
        return 20;
    }
    AddPort(port);
    Permit();
    for (i = 0; i < 2; ++i)
    {
        LONG result = SystemTags((STRPTR)"RAM:Phase4/host_harness RACE",
            SYS_Asynch, TRUE, SYS_InName, (ULONG)"NIL:",
            SYS_OutName, (ULONG)"NIL:", TAG_DONE);
        if (result == -1)
            break;
        ++launched;
    }
    if (launched != 2)
        failed = 1;
    for (i = 0; i < launched; ++i)
    {
        WaitPort(port);
        ready[i] = (struct test_message *)GetMsg(port);
        if (ready[i]->stage != 1)
            failed = 1;
    }
    Forbid();
    for (i = 0; i < launched; ++i)
        ReplyMsg((struct Message *)ready[i]);
    Permit();
    successes = 0;
    for (i = 0; i < launched; ++i)
    {
        WaitPort(port);
        outcomes[i] = (struct test_message *)GetMsg(port);
        if (outcomes[i]->stage != 2)
            failed = 1;
        successes += outcomes[i]->success;
    }
    Forbid();
    if (successes != 1 || !FindPort((STRPTR)"ITIDY.PHASE4RACE"))
        failed = 1;
    for (i = 0; i < launched; ++i)
        ReplyMsg((struct Message *)outcomes[i]);
    Permit();
    for (i = 0; i < launched; ++i)
    {
        WaitPort(port);
        finished[i] = (struct test_message *)GetMsg(port);
        if (finished[i]->stage != 3 || finished[i]->success != 1)
            failed = 1;
    }
    Forbid();
    if (FindPort((STRPTR)"ITIDY.PHASE4RACE"))
        failed = 1;
    RemPort(port);
    for (i = 0; i < launched; ++i)
        ReplyMsg((struct Message *)finished[i]);
    Permit();
    DeleteMsgPort(port);
    printf("Registration workers: %d; winners: %d; cleanup: %s\n",
           launched, successes, failed ? "FAIL" : "OK");
    return failed ? 20 : 0;
}

int main(int argc, char **argv)
{
    const char *error = NULL;
    const char *expected_error = NULL;
    BOOL started;
    if (argc != 2)
        return 20;
    mode = argv[1];
    if (strcmp(mode, "COORDINATE") == 0)
        return coordinate();
    if (strcmp(mode, "NO_LIBRARY") == 0)
        expected_error = "Could not open rexxsyslib.library.";
    else if (strcmp(mode, "NO_PORT") == 0)
        expected_error = "Could not allocate an ARexx message port.";
    else if (strcmp(mode, "NO_REXX") == 0)
        expected_error = "RexxMast is not running.";
    else if (strcmp(mode, "RACE") != 0 && strcmp(mode, "RESULT") != 0)
        return 20;
    if (strcmp(mode, "RACE") == 0)
    {
        barrier_reply = CreateMsgPort();
        if (!barrier_reply)
            return 20;
    }
    RexxSysBase = (struct RxsLib *)OpenLibrary("rexxsyslib.library", 0);
    if (!RexxSysBase)
        return 20;
    started = itidy_arexx_start(
        strcmp(mode, "RACE") == 0 ? "ITIDY.PHASE4RACE" : "ITIDY.PHASE4FAULT",
        &error);
    if (strcmp(mode, "RACE") == 0)
    {
        BOOL valid = !barrier_failed && (started || (error && strcmp(error,
            "The requested ARexx port is already in use.") == 0));
        if (!barrier_failed && !exchange(2, started ? 1 : 0))
            valid = FALSE;
        if (started)
            itidy_arexx_stop();
        if (!barrier_failed && !exchange(3, valid ? 1 : 0))
            valid = FALSE;
        DeleteMsgPort(barrier_reply);
        CloseLibrary((struct Library *)RexxSysBase);
        return valid ? 0 : 20;
    }
    if (strcmp(mode, "RESULT") == 0 && started)
    {
        while (itidy_arexx_handle())
            Wait(itidy_arexx_signal());
        itidy_arexx_stop();
        CloseLibrary((struct Library *)RexxSysBase);
        printf("Replies: %d; result allocations: %d\n", replies, arg_calls);
        return replies == 3 && arg_calls == 3 && !ownership_error &&
               ports_created == ports_deleted &&
               opens == closes ? 0 : 20;
    }
    itidy_arexx_stop();
    CloseLibrary((struct Library *)RexxSysBase);
    if (started || !expected_error || !error || strcmp(error, expected_error) ||
        opens != 1 || itidy_arexx_signal() != 0 ||
        ports_created != ports_deleted || closes !=
        (strcmp(mode, "NO_LIBRARY") == 0 ? 0 : 1))
        return 20;
    printf("%s: %s\n", mode, error);
    return 0;
}
