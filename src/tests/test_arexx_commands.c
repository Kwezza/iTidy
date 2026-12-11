#include "../itidy_arexx_commands.h"
#include "../itidy_script_rc.h"

#include <stdio.h>
#include <string.h>

static int failures;

static void check(const char *command, int expected_rc,
                  const char *expected_result, int expected_quit)
{
    char result[ITIDY_AREXX_RESULT_MAX];
    int quit = -1;
    int rc = itidy_arexx_dispatch(command, result, sizeof(result), &quit);
    if (rc != expected_rc || quit != expected_quit ||
        (expected_result && strcmp(result, expected_result) != 0))
    {
        printf("FAIL %s: rc=%d result=%s quit=%d\n", command, rc, result, quit);
        ++failures;
    }
}

int main(void)
{
    char result[4];
    char option_list[ITIDY_AREXX_RESULT_MAX];
    int quit = 0;
    check("  vErSiOn  ", 0, "APPLICATION=iTidy VERSION=2.0 EDITION=iTidy2 API=1", 0);
    check("GETSTATUS", 0, "IDLE", 0);
    check("GETRESULT", 0, "STATUS=NONE", 0);
    check("CAPABILITIES COMMAND tidy", 0, "NO", 0);
    check("CAPABILITIES COMMAND quit", 0, "YES", 0);
    check("CAPABILITIES COMMAND imaginary", 10, "", 0);
    check("CAPABILITIES OPTION CREATEICONS YES", 0, "NO", 0);
    check("CAPABILITIES OPTION MAXICONS 41", 10, "", 0);
    check("CAPABILITIES OPTION MAXICONS 40", 0, "NO", 0);
    check("CAPABILITIES OPTION MAXICONS \"+2\"", 10, "", 0);
    check("CAPABILITIES OPTION MAXICONS \" 2\"", 10, "", 0);
    check("CAPABILITIES OPTION unknown YES", 10, "", 0);
    check("HELP \"TIDY\"", 0,
          "STATUS=UNAVAILABLE SYNTAX=\"TIDY drawer [PRESET=file] [NAME=value ...]\"", 0);
    check("HELP OPTION BACKUP", 0,
          "STATUS=UNAVAILABLE VALUES=YES|NO DEFAULT=NO DEPENDENCY=PROTECTED_BACKUP", 0);
    check("TIDY RAM:test", 5, "", 0);
    check("TIDY RAM:test A=1 B=2 C=3 D=4", 5, "", 0);
    check("RESTORE 1 MODE=ICONS", 5, "", 0);
    check("nonesuch", 11, "", 0);
    check("VERSION extra", 10, "", 0);
    check("HELP \"bad", 10, "", 0);
    check("HELP *", 10, "", 0);
    check("\"\"", 10, "", 0);
    check("QUIT", 0, "OK", 1);
    if (itidy_arexx_dispatch("HELP OPTION", result, sizeof(result), &quit) != 20)
    {
        puts("FAIL bounded option list");
        ++failures;
    }
    if (itidy_arexx_dispatch("HELP OPTION", option_list, sizeof(option_list), &quit) != 0 ||
        strncmp(option_list, "STATUS=UNAVAILABLE OPTIONS=", 27) != 0)
    {
        puts("FAIL option availability");
        ++failures;
    }
    if (itidy_arexx_dispatch("VERSION", result, sizeof(result), &quit) != 20)
    {
        puts("FAIL bounded result");
        ++failures;
    }
    if (itidy_arexx_dispatch("QUIT", result, 2, &quit) != 20 || quit != 0)
    {
        puts("FAIL quit on result overflow");
        ++failures;
    }
    if (failures)
        return 1;
    puts("ARexx command tests passed");
    return 0;
}
