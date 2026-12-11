/* Compare free memory after warm-up and after repeated host shutdowns. */
#include <exec/types.h>
#include <exec/memory.h>
#include <dos/dos.h>
#include <proto/exec.h>
#include <proto/dos.h>
#include <stdio.h>
#include <string.h>

int main(int argc, char **argv)
{
    BPTR file;
    ULONG baseline;
    ULONG current = AvailMem(MEMF_ANY);
    if (argc != 2)
        return 20;
    if (strcmp(argv[1], "SAVE") == 0)
    {
        file = Open((STRPTR)"RAM:Phase4/memory.bin", MODE_NEWFILE);
        if (!file)
            return 20;
        if (Write(file, &current, sizeof(current)) != sizeof(current))
        {
            Close(file);
            return 20;
        }
        Close(file);
        printf("Warm free memory: %lu\n", (unsigned long)current);
        return 0;
    }
    if (strcmp(argv[1], "SAMPLE") == 0)
    {
        printf("Free memory: %lu\n", (unsigned long)current);
        return 0;
    }
    if (strcmp(argv[1], "CHECK") != 0)
        return 20;
    file = Open((STRPTR)"RAM:Phase4/memory.bin", MODE_OLDFILE);
    if (!file)
        return 20;
    if (Read(file, &baseline, sizeof(baseline)) != sizeof(baseline))
    {
        Close(file);
        return 20;
    }
    Close(file);
    printf("Warm free memory: %lu; final: %lu\n",
           (unsigned long)baseline, (unsigned long)current);
    return current + 16384UL < baseline ? 20 : 0;
}
