#include "itidy_arexx_commands.h"
#include "itidy_script_rc.h"
#include "version_info.h"

#include <ctype.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    const char *name;
    const char *syntax;
    int available;
} iTidy_ArexxCommand;

static const iTidy_ArexxCommand commands[] = {
    {"VERSION", "VERSION", 1},
    {"HELP", "HELP [command|OPTION [name]]", 1},
    {"CAPABILITIES", "CAPABILITIES [COMMAND name|OPTION name [value]]", 1},
    {"GETSTATUS", "GETSTATUS", 1},
    {"GETRESULT", "GETRESULT", 1},
    {"QUIT", "QUIT", 1},
    {"GETPROGRESS", "GETPROGRESS", 0},
    {"CANCEL", "CANCEL", 0},
    {"SETOPTION", "SETOPTION name value", 0},
    {"GETOPTION", "GETOPTION name", 0},
    {"RESETOPTIONS", "RESETOPTIONS", 0},
    {"LOADPRESET", "LOADPRESET file", 0},
    {"SAVEPRESET", "SAVEPRESET file [OVERWRITE]", 0},
    {"TIDY", "TIDY drawer [PRESET=file] [NAME=value ...]", 0},
    {"SCANDEFAULTTOOLS", "SCANDEFAULTTOOLS drawer [RECURSIVE=YES|NO]", 0},
    {"LISTDEFAULTTOOLS", "LISTDEFAULTTOOLS [ALL|VALID|MISSING]", 0},
    {"GETDEFAULTTOOLFILES", "GETDEFAULTTOOLFILES tool [OFFSET=n LIMIT=n]", 0},
    {"GETSYSTEMPATH", "GETSYSTEMPATH", 0},
    {"CLEARDEFAULTTOOLCACHE", "CLEARDEFAULTTOOLCACHE", 0},
    {"LOADDEFAULTTOOLCACHE", "LOADDEFAULTTOOLCACHE file", 0},
    {"SAVEDEFAULTTOOLCACHE", "SAVEDEFAULTTOOLCACHE [file] [OVERWRITE]", 0},
    {"EXPORTDEFAULTTOOLS", "EXPORTDEFAULTTOOLS file MODE=TOOLS|FILES [OVERWRITE]", 0},
    {"REPLACEDEFAULTTOOL", "REPLACEDEFAULTTOOL oldtool newtool [BACKUP=YES|NO] CONFIRM=YES", 0},
    {"SETDEFAULTTOOL", "SETDEFAULTTOOL iconpath newtool [BACKUP=YES|NO] CONFIRM=YES", 0},
    {"REMOVEDEFAULTTOOL", "REMOVEDEFAULTTOOL ICON=path|TOOL=name CONFIRM=YES", 0},
    {"LISTBACKUPS", "LISTBACKUPS [LAYOUT|TOOLS]", 0},
    {"GETBACKUP", "GETBACKUP id [TYPE=LAYOUT|TOOLS]", 0},
    {"LISTBACKUPFOLDERS", "LISTBACKUPFOLDERS id", 0},
    {"RESTORE", "RESTORE id MODE=WINDOWS|ICONS CONFIRM=YES [LIVESYNC=AUTO|YES|NO]", 0},
    {"RESTOREDEFAULTTOOLS", "RESTOREDEFAULTTOOLS id CONFIRM=YES", 0},
    {"DELETEBACKUP", "DELETEBACKUP id TYPE=LAYOUT|TOOLS CONFIRM=YES", 0},
    {"LISTTYPES", "LISTTYPES [category]", 0},
    {"SETTYPE", "SETTYPE type YES|NO", 0},
    {"SETALLTYPES", "SETALLTYPES YES|NO", 0},
    {"GETTYPEDEFAULTTOOL", "GETTYPEDEFAULTTOOL type", 0},
    {"SETTYPEDEFAULTTOOL", "SETTYPEDEFAULTTOOL type tool CONFIRM=YES", 0},
    {"LISTEXCLUDES", "LISTEXCLUDES", 0},
    {"ADDEXCLUDE", "ADDEXCLUDE path", 0},
    {"REMOVEEXCLUDE", "REMOVEEXCLUDE path", 0},
    {"MODIFYEXCLUDE", "MODIFYEXCLUDE oldpath newpath", 0},
    {"RESETEXCLUDES", "RESETEXCLUDES", 0},
    {"LISTTEMPLATES", "LISTTEMPLATES [ALL|CUSTOM|MISSING]", 0},
    {"GETTEMPLATE", "GETTEMPLATE type", 0},
    {"VALIDATETEMPLATE", "VALIDATETEMPLATE type", 0},
    {"CREATETEMPLATE", "CREATETEMPLATE type [OVERWRITE]", 0},
    {"REVERTTEMPLATE", "REVERTTEMPLATE type CONFIRM=YES", 0},
    {"SETTEMPLATETOOLTYPE", "SETTEMPLATETOOLTYPE type key value CONFIRM=YES", 0},
    {"DELETETEMPLATETOOLTYPE", "DELETETEMPLATETOOLTYPE type key CONFIRM=YES", 0},
    {"GETLOGPATH", "GETLOGPATH", 0}
};

typedef struct {
    const char *name;
    const char *values;
    const char *default_value;
    const char *dependency;
} iTidy_ArexxOption;

static const iTidy_ArexxOption options[] = {
    {"GROUPING", "FOLDERSFIRST|FILESFIRST|MIXED|BYTYPE", "FOLDERSFIRST", "NONE"},
    {"SORTBY", "NAME|TYPE|DATE|SIZE", "NAME", "GROUPING"},
    {"RECURSIVE", "YES|NO", "NO", "NONE"},
    {"CREATEICONS", "YES|NO", "NO", "DEFICONS"},
    {"BACKUP", "YES|NO", "NO", "PROTECTED_BACKUP"},
    {"WINDOWPOSITION", "CENTER|KEEP|NEARPARENT|NOCHANGE", "CENTER", "NONE"},
    {"LAYOUTASPECT", "TALL|SQUARE|COMPACT|CLASSIC|WIDE", "WIDE", "NONE"},
    {"WHENFULL", "HORIZONTAL|VERTICAL|BOTH", "HORIZONTAL", "NONE"},
    {"ALIGNVERTICAL", "TOP|MIDDLE|BOTTOM", "MIDDLE", "NONE"},
    {"HSPACING", "0..20", "8", "NONE"},
    {"VSPACING", "0..20", "8", "NONE"},
    {"MINICONS", "0..30", "2", "MAXICONS"},
    {"MAXICONS", "AUTO|2..40", "AUTO", "MINICONS"},
    {"MAXWINDOWWIDTH", "AUTO|30|50|70|90|100", "70", "NONE"},
    {"COLUMNLAYOUT", "YES|NO", "NO", "NONE"},
    {"GROUPGAP", "SMALL|MEDIUM|LARGE", "MEDIUM", "GROUPING"},
    {"AUTOFITCOLUMNS", "YES|NO", "YES", "COLUMNLAYOUT"},
    {"REVERSESORT", "YES|NO", "NO", "NONE"},
    {"STRIPNEWICONBORDERS", "YES|NO", "NO", "ICON_LIBRARY_V44"},
    {"SKIPHIDDENFOLDERS", "YES|NO", "YES", "RECURSIVE"},
    {"SCREENWIDTH", "AUTO|1..32767", "AUTO", "NONE"},
    {"SCREENHEIGHT", "AUTO|1..32767", "AUTO", "NONE"},
    {"SCREENDEPTH", "AUTO|1..255", "AUTO", "NONE"},
    {"FONTNAME", "AUTO|<name>", "AUTO", "FONT_AVAILABLE"},
    {"FONTSIZE", "AUTO|1..255", "AUTO", "FONT_AVAILABLE"},
    {"LIVESYNC", "AUTO|YES|NO", "AUTO", "WORKBENCH"},
    {"FOLDERICONS", "SMART|ALWAYS|NEVER", "NEVER", "CREATEICONS"},
    {"SKIPWHDLOAD", "YES|NO", "NO", "CREATEICONS"},
    {"TEXTPREVIEWS", "YES|NO", "YES", "CREATEICONS"},
    {"PICTUREPREVIEWS", "YES|NO", "YES", "CREATEICONS"},
    {"PREVIEWILBM", "YES|NO", "YES", "PICTUREPREVIEWS"},
    {"PREVIEWPNG", "YES|NO", "YES", "PICTUREPREVIEWS"},
    {"PREVIEWGIF", "YES|NO", "YES", "PICTUREPREVIEWS"},
    {"PREVIEWJPEG", "YES|NO", "NO", "PICTUREPREVIEWS"},
    {"PREVIEWBMP", "YES|NO", "YES", "PICTUREPREVIEWS"},
    {"PREVIEWACBM", "YES|NO", "YES", "PICTUREPREVIEWS"},
    {"PREVIEWOTHER", "YES|NO", "YES", "PICTUREPREVIEWS"},
    {"REPLACEIMAGETHUMBNAILS", "YES|NO", "NO", "CREATEICONS"},
    {"REPLACETEXTPREVIEWS", "YES|NO", "NO", "CREATEICONS"},
    {"THUMBNAILSIZE", "SMALL|MEDIUM|LARGE|AUTO", "MEDIUM", "PICTUREPREVIEWS"},
    {"THUMBNAILBORDER", "NONE|WORKBENCHSMART|WORKBENCHALWAYS|BEVELSMART|BEVELALWAYS", "BEVELSMART", "PICTUREPREVIEWS"},
    {"UPSCALESMALLIMAGES", "YES|NO", "NO", "PICTUREPREVIEWS"},
    {"THUMBNAILCOLOURS", "4|8|16|GLOWICONS|32|64|128|256|ULTRA|AUTO", "256", "PICTUREPREVIEWS"},
    {"THUMBNAILDITHER", "NONE|ORDERED|FLOYD|AUTO", "AUTO", "THUMBNAILCOLOURS"},
    {"LOWCOLOURPALETTE", "GREYSCALE|WORKBENCH|HYBRID|AUTO", "GREYSCALE", "THUMBNAILCOLOURS"},
    {"THUMBNAILDITHERAMOUNT", "AUTO|0..100", "UNSPECIFIED", "THUMBNAILDITHER"},
    {"THUMBNAILPROFILE", "AUTO|MANUAL", "UNSPECIFIED", "PICTUREPREVIEWS"},
    {"TARGETPALETTE", "AUTO|<name>", "UNSPECIFIED", "PICTUREPREVIEWS"},
    {"ICONFORMAT", "AUTO|CLASSIC|NEWICONS|COLORICON", "UNSPECIFIED", "NONE"},
    {"DEBUGLEVEL", "0|1|2|3|4|DEBUG|INFO|WARNING|ERROR|DISABLED", "4", "NONE"},
    {"PERFLOG", "YES|NO", "NO", "NONE"}
};

static int itidy_arexx_equal(const char *a, const char *b)
{
    while (*a && *b)
    {
        if (toupper((unsigned char)*a++) != toupper((unsigned char)*b++))
            return 0;
    }
    return *a == *b;
}

static const iTidy_ArexxCommand *itidy_arexx_find_command(const char *name)
{
    size_t i;
    for (i = 0; i < sizeof(commands) / sizeof(commands[0]); ++i)
        if (itidy_arexx_equal(name, commands[i].name))
            return &commands[i];
    return NULL;
}

static const iTidy_ArexxOption *itidy_arexx_find_option(const char *name)
{
    size_t i;
    for (i = 0; i < sizeof(options) / sizeof(options[0]); ++i)
        if (itidy_arexx_equal(name, options[i].name))
            return &options[i];
    return NULL;
}

static int itidy_arexx_option_value(const iTidy_ArexxOption *option,
                                    const char *value)
{
    const char *part = option->values;
    while (*part)
    {
        const char *end = strchr(part, '|');
        char item[48];
        char *range;
        size_t length = end ? (size_t)(end - part) : strlen(part);
        if (length >= sizeof(item))
            return 0;
        memcpy(item, part, length);
        item[length] = '\0';
        range = strstr(item, "..");
        if (range)
        {
            char *tail;
            const char *digit = value;
            long number;
            while (*digit >= '0' && *digit <= '9')
                ++digit;
            errno = 0;
            number = strtol(value, &tail, 10);
            *range = '\0';
            if (*value && !*digit && !*tail && errno != ERANGE &&
                number >= strtol(item, NULL, 10) &&
                number <= strtol(range + 2, NULL, 10))
                return 1;
        }
        else if (strcmp(item, "<name>") == 0)
        {
            if (*value && strlen(value) < 256)
                return 1;
        }
        else if (itidy_arexx_equal(item, value))
            return 1;
        if (!end)
            break;
        part = end + 1;
    }
    return 0;
}

static int itidy_arexx_tokens(char *input, char **tokens, int max_tokens)
{
    char *read = input;
    char *write = input;
    int count = 0;

    while (*read)
    {
        int quoted = 0;
        while (*read == ' ' || *read == '\t')
            ++read;
        if (!*read)
            break;
        if (count < max_tokens)
            tokens[count] = write;
        ++count;
        while (*read && (quoted || (*read != ' ' && *read != '\t')))
        {
            unsigned char c = (unsigned char)*read++;
            if (c == '"')
            {
                quoted = !quoted;
                continue;
            }
            if (c == '*')
            {
                if (!*read)
                    return -1;
                c = (unsigned char)*read++;
            }
            if (c < 32 || c > 126)
                return -1;
            *write++ = (char)c;
        }
        if (quoted)
            return -1;
        while (*read == ' ' || *read == '\t')
            ++read;
        *write++ = '\0';
    }
    return count;
}

static int itidy_arexx_result(char *result, size_t size, const char *value)
{
    size_t length = strlen(value);
    if (length >= size)
        return ITIDY_CLI_RC_FAILED;
    memcpy(result, value, length + 1);
    return ITIDY_CLI_RC_OK;
}

int itidy_arexx_dispatch(const char *command, char *result,
                         size_t result_size, int *quit)
{
    char buffer[ITIDY_AREXX_COMMAND_MAX];
    char *tokens[5];
    const iTidy_ArexxCommand *entry;
    const iTidy_ArexxOption *option;
    int count;

    if (!command || !result || result_size == 0 || !quit)
        return ITIDY_CLI_RC_INVALID_ARGUMENT;
    result[0] = '\0';
    *quit = 0;
    if (strlen(command) >= sizeof(buffer))
        return ITIDY_CLI_RC_INVALID_ARGUMENT;
    strcpy(buffer, command);
    count = itidy_arexx_tokens(buffer, tokens, 5);
    if (count <= 0 || !tokens[0][0])
        return ITIDY_CLI_RC_INVALID_ARGUMENT;
    entry = itidy_arexx_find_command(tokens[0]);
    if (!entry)
        return ITIDY_CLI_RC_UNKNOWN_COMMAND;
    if (!entry->available)
        return ITIDY_CLI_RC_UNSUPPORTED;
    if (itidy_arexx_equal(entry->name, "VERSION"))
    {
        if (count != 1)
            return ITIDY_CLI_RC_INVALID_ARGUMENT;
        return itidy_arexx_result(result, result_size,
            "APPLICATION=iTidy VERSION=" ITIDY_VERSION " EDITION=iTidy2 API=" ITIDY_SCRIPT_API_VERSION);
    }
    if (itidy_arexx_equal(entry->name, "GETSTATUS"))
    {
        if (count != 1)
            return ITIDY_CLI_RC_INVALID_ARGUMENT;
        return itidy_arexx_result(result, result_size, "IDLE");
    }
    if (itidy_arexx_equal(entry->name, "GETRESULT"))
    {
        if (count != 1)
            return ITIDY_CLI_RC_INVALID_ARGUMENT;
        return itidy_arexx_result(result, result_size, "STATUS=NONE");
    }
    if (itidy_arexx_equal(entry->name, "QUIT"))
    {
        int rc;
        if (count != 1)
            return ITIDY_CLI_RC_INVALID_ARGUMENT;
        rc = itidy_arexx_result(result, result_size, "OK");
        if (rc == ITIDY_CLI_RC_OK)
            *quit = 1;
        return rc;
    }
    if (itidy_arexx_equal(entry->name, "HELP"))
    {
        if (count == 1)
            return itidy_arexx_result(result, result_size,
                "COMMANDS=VERSION,HELP,CAPABILITIES,GETSTATUS,GETRESULT,QUIT OPTIONS=NONE");
        if (count >= 2 && itidy_arexx_equal(tokens[1], "OPTION"))
        {
            size_t i;
            size_t used = 0;
            if (count == 2)
            {
                const char *prefix = "STATUS=UNAVAILABLE OPTIONS=";
                used = strlen(prefix);
                if (used + 1 > result_size)
                    return ITIDY_CLI_RC_FAILED;
                memcpy(result, prefix, used);
                for (i = 0; i < sizeof(options) / sizeof(options[0]); ++i)
                {
                    size_t length = strlen(options[i].name);
                    if (used + length + (i ? 1 : 0) + 1 > result_size)
                        return ITIDY_CLI_RC_FAILED;
                    if (i)
                        result[used++] = ',';
                    memcpy(result + used, options[i].name, length);
                    used += length;
                }
                result[used] = '\0';
                return ITIDY_CLI_RC_OK;
            }
            if (count != 3 || !(option = itidy_arexx_find_option(tokens[2])))
                return ITIDY_CLI_RC_INVALID_ARGUMENT;
            if (snprintf(result, result_size,
                         "STATUS=UNAVAILABLE VALUES=%s DEFAULT=%s DEPENDENCY=%s",
                         option->values, option->default_value,
                         option->dependency) >= (int)result_size)
                return ITIDY_CLI_RC_FAILED;
            return ITIDY_CLI_RC_OK;
        }
        if (count != 2)
            return ITIDY_CLI_RC_INVALID_ARGUMENT;
        entry = itidy_arexx_find_command(tokens[1]);
        if (!entry)
            return ITIDY_CLI_RC_INVALID_ARGUMENT;
        if (snprintf(result, result_size, "STATUS=%s SYNTAX=\"%s\"",
                     entry->available ? "AVAILABLE" : "UNAVAILABLE",
                     entry->syntax) >= (int)result_size)
            return ITIDY_CLI_RC_FAILED;
        return ITIDY_CLI_RC_OK;
    }
    if (count == 1)
        return itidy_arexx_result(result, result_size,
            "COMMANDS=VERSION,HELP,CAPABILITIES,GETSTATUS,GETRESULT,QUIT OPTIONS=NONE");
    if (count == 3 && itidy_arexx_equal(tokens[1], "COMMAND"))
    {
        entry = itidy_arexx_find_command(tokens[2]);
        if (!entry)
            return ITIDY_CLI_RC_INVALID_ARGUMENT;
        return itidy_arexx_result(result, result_size,
                                  entry->available ? "YES" : "NO");
    }
    if ((count == 3 || count == 4) &&
        itidy_arexx_equal(tokens[1], "OPTION"))
    {
        option = itidy_arexx_find_option(tokens[2]);
        if (!option || (count == 4 &&
                        !itidy_arexx_option_value(option, tokens[3])))
            return ITIDY_CLI_RC_INVALID_ARGUMENT;
        return itidy_arexx_result(result, result_size, "NO");
    }
    return ITIDY_CLI_RC_INVALID_ARGUMENT;
}
