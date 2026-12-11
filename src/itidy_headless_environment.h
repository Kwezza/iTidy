#ifndef ITIDY_HEADLESS_ENVIRONMENT_H
#define ITIDY_HEADLESS_ENVIRONMENT_H

#include <graphics/gfx.h>
#include <graphics/rastport.h>
#include <graphics/text.h>
#include "itidy_script_options.h"

typedef struct {
    iTidy_ProcessEnvironment process;
    struct RastPort rast_port;
    struct BitMap bitmap;
    struct TextFont *font;
    PLANEPTR plane;
    char font_name[256];
    UWORD font_size;
} iTidy_HeadlessEnvironment;

BOOL itidy_headless_environment_init(iTidy_HeadlessEnvironment *environment,
                                     const iTidy_ScriptOptions *options,
                                     char *error, UWORD error_size);

void itidy_headless_environment_cleanup(
    iTidy_HeadlessEnvironment *environment);

#endif
