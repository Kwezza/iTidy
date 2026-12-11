#include "itidy_arexx_host.h"
#include "itidy_arexx_commands.h"
#include "itidy_script_rc.h"

#include <exec/ports.h>
#include <rexx/storage.h>
#include <rexx/rxslib.h>
#include <proto/exec.h>
#define __NOLIBBASE__
#include <proto/rexxsyslib.h>
#undef __NOLIBBASE__
#include <ctype.h>
#include <string.h>

#ifdef ITIDY_AREXX_HOST_TEST
#include "../tests/Phase4/host_test_hooks.h"
#endif

static struct RxsLib *RexxSysBase;
static struct MsgPort *itidy_arexx_port;
static char itidy_arexx_name[ITIDY_AREXX_PORT_NAME_SIZE];

BOOL itidy_arexx_start(const char *name, const char **error)
{
    size_t i;
    struct MsgPort *port;

    *error = NULL;
    if (!name || !name[0] || strlen(name) >= sizeof(itidy_arexx_name) ||
        !((name[0] >= 'A' && name[0] <= 'Z') ||
          (name[0] >= 'a' && name[0] <= 'z')))
    {
        *error = "Invalid ARexx port name.";
        return FALSE;
    }
    for (i = 0; name[i]; ++i)
    {
        unsigned char c = (unsigned char)name[i];
        if (!((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
              (c >= '0' && c <= '9') || c == '.' || c == '_' || c == '-'))
        {
            *error = "Invalid ARexx port name.";
            return FALSE;
        }
        itidy_arexx_name[i] = (char)toupper(c);
    }
    itidy_arexx_name[i] = '\0';

    RexxSysBase = (struct RxsLib *)OpenLibrary("rexxsyslib.library", 0);
    if (!RexxSysBase)
    {
        *error = "Could not open rexxsyslib.library.";
        return FALSE;
    }
    port = CreateMsgPort();
    if (!port)
    {
        CloseLibrary((struct Library *)RexxSysBase);
        RexxSysBase = NULL;
        *error = "Could not allocate an ARexx message port.";
        return FALSE;
    }
    port->mp_Node.ln_Name = (STRPTR)itidy_arexx_name;
    port->mp_Node.ln_Pri = 0;
#ifdef ITIDY_AREXX_HOST_TEST
    itidy_test_registration_barrier();
#endif
    Forbid();
    if (!FindPort((STRPTR)"REXX"))
        *error = "RexxMast is not running.";
    else if (FindPort((STRPTR)itidy_arexx_name))
        *error = "The requested ARexx port is already in use.";
    else
    {
        AddPort(port);
        itidy_arexx_port = port;
    }
    Permit();
    if (!itidy_arexx_port)
    {
        DeleteMsgPort(port);
        CloseLibrary((struct Library *)RexxSysBase);
        RexxSysBase = NULL;
        return FALSE;
    }
    return TRUE;
}

ULONG itidy_arexx_signal(void)
{
    return itidy_arexx_port ? (1UL << itidy_arexx_port->mp_SigBit) : 0;
}

static BOOL itidy_arexx_reply(struct Message *message, BOOL shutting_down)
{
    struct RexxMsg *rx;
    LONG action;
    int quit = 0;
    int rc;
    char result[ITIDY_AREXX_RESULT_MAX];
    ULONG length;
    int i;

    if (message->mn_Node.ln_Type != NT_MESSAGE || !message->mn_ReplyPort)
        return FALSE;
    if (message->mn_Length < sizeof(struct RexxMsg) ||
        !IsRexxMsg((struct RexxMsg *)message))
    {
        ReplyMsg(message);
        return FALSE;
    }
    rx = (struct RexxMsg *)message;
    rx->rm_Result1 = ITIDY_CLI_RC_INVALID_ARGUMENT;
    rx->rm_Result2 = 0;
    action = rx->rm_Action;
    if ((action & RXCODEMASK) != RXCOMM ||
        (action & ~(RXCODEMASK | RXFF_RESULT | RXFF_NOIO | RXARGMASK)) ||
        (action & RXARGMASK) > 1 || !rx->rm_Args[0])
    {
        ReplyMsg(message);
        return FALSE;
    }
    for (i = 1; i < 16; ++i)
    {
        if (rx->rm_Args[i])
        {
            ReplyMsg(message);
            return FALSE;
        }
    }
    length = LengthArgstring((UBYTE *)rx->rm_Args[0]);
    if (length >= ITIDY_AREXX_COMMAND_MAX ||
        memchr(rx->rm_Args[0], '\0', length) ||
        rx->rm_Args[0][length] != '\0')
    {
        ReplyMsg(message);
        return FALSE;
    }
    rc = shutting_down ? ITIDY_CLI_RC_BUSY :
         itidy_arexx_dispatch(rx->rm_Args[0], result, sizeof(result), &quit);
    if (rc == ITIDY_CLI_RC_OK && (action & RXFF_RESULT) && result[0])
    {
        STRPTR value = (STRPTR)CreateArgstring((UBYTE *)result, strlen(result));
        if (!value)
        {
            rc = ITIDY_CLI_RC_FAILED;
            quit = 0;
        }
        else
            rx->rm_Result2 = (LONG)value;
    }
    rx->rm_Result1 = rc;
    ReplyMsg(message);
    return quit != 0;
}

BOOL itidy_arexx_handle(void)
{
    struct Message *message;
    while (itidy_arexx_port &&
           (message = GetMsg(itidy_arexx_port)) != NULL)
    {
        if (itidy_arexx_reply(message, FALSE))
            return FALSE;
    }
    return TRUE;
}

void itidy_arexx_stop(void)
{
    struct Message *message;
    if (itidy_arexx_port)
    {
        Forbid();
        RemPort(itidy_arexx_port);
        Permit();
        while ((message = GetMsg(itidy_arexx_port)) != NULL)
            itidy_arexx_reply(message, TRUE);
        DeleteMsgPort(itidy_arexx_port);
        itidy_arexx_port = NULL;
    }
    if (RexxSysBase)
    {
        CloseLibrary((struct Library *)RexxSysBase);
        RexxSysBase = NULL;
    }
}
