/* Collect three genuine ARexx requests and queue them atomically to the test host. */
#include <exec/types.h>
#include <exec/ports.h>
#include <rexx/storage.h>
#include <rexx/rxslib.h>
#include <proto/exec.h>
#include <proto/rexxsyslib.h>
#include <stdio.h>
#include <string.h>

int main(void)
{
    struct RxsLib *RexxSysBase;
    struct MsgPort *input;
    struct MsgPort *reply;
    struct MsgPort *host;
    struct RexxMsg *messages[3];
    struct MsgPort *original_replies[3];
    STRPTR original_args[3];
    STRPTR replacements[3] = {NULL, NULL, NULL};
    int received = 0;
    int sent = 0;
    int failed = 0;
    int i;

    RexxSysBase = (struct RxsLib *)OpenLibrary("rexxsyslib.library", 0);
    if (!RexxSysBase)
        return 20;
    input = CreateMsgPort();
    reply = CreateMsgPort();
    if (!input || !reply)
    {
        if (input) DeleteMsgPort(input);
        if (reply) DeleteMsgPort(reply);
        CloseLibrary((struct Library *)RexxSysBase);
        return 20;
    }
    input->mp_Node.ln_Name = (STRPTR)"ITIDY.PHASE4QUEUE";
    Forbid();
    if (FindPort((STRPTR)"ITIDY.PHASE4QUEUE") ||
        !FindPort((STRPTR)"ITIDY.PHASE4"))
        failed = 1;
    else
        AddPort(input);
    Permit();
    if (failed)
    {
        DeleteMsgPort(reply);
        DeleteMsgPort(input);
        CloseLibrary((struct Library *)RexxSysBase);
        return 20;
    }
    while (received < 3)
    {
        struct Message *message;
        WaitPort(input);
        while (received < 3 && (message = GetMsg(input)) != NULL)
        {
            if (message->mn_Length < sizeof(struct RexxMsg) ||
                !IsRexxMsg((struct RexxMsg *)message))
            {
                ReplyMsg(message);
                continue;
            }
            messages[received++] = (struct RexxMsg *)message;
        }
    }
    Forbid();
    RemPort(input);
    Permit();
    for (i = 0; i < 3; ++i)
    {
        const char *command = i == 0 ? "QUIT" : "VERSION";
        original_replies[i] = messages[i]->rm_Node.mn_ReplyPort;
        original_args[i] = messages[i]->rm_Args[0];
        replacements[i] = (STRPTR)CreateArgstring((UBYTE *)command, strlen(command));
        if (!replacements[i])
            failed = 1;
    }
    if (!failed)
    {
        Forbid();
        host = FindPort((STRPTR)"ITIDY.PHASE4");
        if (host)
        {
            for (i = 0; i < 3; ++i)
            {
                messages[i]->rm_Args[0] = replacements[i];
                messages[i]->rm_Node.mn_ReplyPort = reply;
                PutMsg(host, (struct Message *)messages[i]);
            }
            sent = 1;
        }
        Permit();
    }
    if (sent)
    {
        for (i = 0; i < 3; ++i)
        {
            struct RexxMsg *result;
            WaitPort(reply);
            result = (struct RexxMsg *)GetMsg(reply);
            if (result != messages[i] ||
                result->rm_Result1 != (i == 0 ? 0 : 21))
                failed = 1;
        }
    }
    else
        failed = 1;
    for (i = 0; i < 3; ++i)
    {
        if (!sent)
        {
            messages[i]->rm_Result1 = 20;
            messages[i]->rm_Result2 = 0;
        }
        messages[i]->rm_Args[0] = original_args[i];
        messages[i]->rm_Node.mn_ReplyPort = original_replies[i];
        if (replacements[i])
            DeleteArgstring((UBYTE *)replacements[i]);
        ReplyMsg((struct Message *)messages[i]);
    }
    {
        struct Message *queued;
        while ((queued = GetMsg(input)) != NULL)
        {
            if (queued->mn_Length >= sizeof(struct RexxMsg) &&
                IsRexxMsg((struct RexxMsg *)queued))
            {
                struct RexxMsg *rx = (struct RexxMsg *)queued;
                rx->rm_Result1 = 20;
                rx->rm_Result2 = 0;
            }
            ReplyMsg(queued);
            failed = 1;
        }
    }
    DeleteMsgPort(reply);
    DeleteMsgPort(input);
    CloseLibrary((struct Library *)RexxSysBase);
    printf("Phase 4 queue client: %s\n", failed ? "FAIL" : "PASS");
    return failed ? 20 : 0;
}
