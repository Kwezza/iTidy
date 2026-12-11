/* Forward genuine ARexx messages only to the dedicated test host. */
#include <exec/types.h>
#include <exec/ports.h>
#include <rexx/storage.h>
#include <rexx/rxslib.h>
#include <proto/exec.h>
#include <proto/rexxsyslib.h>
#include <stdio.h>
#include <string.h>

static const char host_name[] = "ITIDY.PHASE4";
static const char client_name[] = "ITIDY.PHASE4TEST";

static int send_host(struct Message *message)
{
    struct MsgPort *port;
    Forbid();
    port = FindPort((STRPTR)host_name);
    if (port)
        PutMsg(port, message);
    Permit();
    return port != NULL;
}

int main(void)
{
    struct RxsLib *RexxSysBase;
    struct MsgPort *input;
    struct MsgPort *reply;
    struct RexxMsg *rx;
    int done = 0;
    int failed = 0;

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
    input->mp_Node.ln_Name = (STRPTR)client_name;
    Forbid();
    if (FindPort((STRPTR)client_name) || !FindPort((STRPTR)host_name))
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
    while (!done)
    {
        struct Message *message;
        WaitPort(input);
        while ((message = GetMsg(input)) != NULL)
        {
            STRPTR original;
            STRPTR replacement;
            STRPTR extra = NULL;
            LONG original_action;
            struct MsgPort *original_reply;
            char binary[] = {'V', 'E', 'R', '\0', 'X'};
            int noresult;
            if (message->mn_Length < sizeof(*rx) ||
                !IsRexxMsg((struct RexxMsg *)message))
            {
                ReplyMsg(message);
                continue;
            }
            rx = (struct RexxMsg *)message;
            original = rx->rm_Args[0];
            original_action = rx->rm_Action;
            original_reply = rx->rm_Node.mn_ReplyPort;
            if (strcmp(original, "STOP") == 0)
            {
                rx->rm_Result1 = 0;
                rx->rm_Result2 = 0;
                ReplyMsg(message);
                done = 1;
                continue;
            }
            if (strcmp(original, "GENERIC") == 0)
            {
                struct Message generic;
                memset(&generic, 0, sizeof(generic));
                generic.mn_Node.ln_Type = NT_MESSAGE;
                generic.mn_Length = sizeof(generic);
                generic.mn_ReplyPort = reply;
                if (!send_host(&generic))
                    rx->rm_Result1 = 20;
                else
                {
                    WaitPort(reply);
                    rx->rm_Result1 = GetMsg(reply) == &generic ? 0 : 20;
                }
                rx->rm_Result2 = 0;
                ReplyMsg(message);
                continue;
            }
            noresult = strcmp(original, "NORESULT") == 0;
            if (strcmp(original, "EMBEDDED") == 0)
                replacement = (STRPTR)CreateArgstring((UBYTE *)binary, sizeof(binary));
            else
                replacement = (STRPTR)CreateArgstring((UBYTE *)"VERSION", 7);
            if (strcmp(original, "EXTRA") == 0)
                extra = (STRPTR)CreateArgstring((UBYTE *)"extra", 5);
            if (!replacement || (strcmp(original, "EXTRA") == 0 && !extra))
            {
                if (replacement) DeleteArgstring((UBYTE *)replacement);
                if (extra) DeleteArgstring((UBYTE *)extra);
                rx->rm_Result1 = 20;
                rx->rm_Result2 = 0;
                ReplyMsg(message);
                continue;
            }
            rx->rm_Args[0] = strcmp(original, "NULLARG") == 0 ? NULL : replacement;
            rx->rm_Args[1] = extra;
            rx->rm_Node.mn_ReplyPort = reply;
            if (strcmp(original, "BADACTION") == 0)
                rx->rm_Action = RXFUNC | RXFF_RESULT;
            else if (strcmp(original, "BADFLAGS") == 0)
                rx->rm_Action = RXCOMM | RXFF_NONRET;
            else if (strcmp(original, "BADCOUNT") == 0)
                rx->rm_Action = RXCOMM | 2;
            else if (noresult)
                rx->rm_Action = RXCOMM;
            if (!send_host(message))
            {
                rx->rm_Result1 = 20;
                rx->rm_Result2 = 0;
            }
            else
            {
                WaitPort(reply);
                if (GetMsg(reply) != message)
                {
                    rx->rm_Result1 = 20;
                    rx->rm_Result2 = 0;
                }
                if (noresult && rx->rm_Result2 != 0)
                {
                    if (rx->rm_Result1 == 0)
                        DeleteArgstring((UBYTE *)rx->rm_Result2);
                    rx->rm_Result1 = 20;
                    rx->rm_Result2 = 0;
                }
            }
            rx->rm_Args[0] = original;
            rx->rm_Args[1] = NULL;
            rx->rm_Action = original_action;
            rx->rm_Node.mn_ReplyPort = original_reply;
            DeleteArgstring((UBYTE *)replacement);
            if (extra) DeleteArgstring((UBYTE *)extra);
            ReplyMsg(message);
        }
    }
    Forbid();
    RemPort(input);
    Permit();
    {
        struct Message *queued;
        while ((queued = GetMsg(input)) != NULL)
        {
            if (queued->mn_Length >= sizeof(*rx) &&
                IsRexxMsg((struct RexxMsg *)queued))
            {
                rx = (struct RexxMsg *)queued;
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
    printf("Phase 4 test proxy: %s\n", failed ? "FAIL" : "PASS");
    return failed ? 20 : 0;
}
