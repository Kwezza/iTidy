#include <platform/platform.h>
#include <platform/platform_io.h>

#include <graphics/gfx.h>
#include <graphics/rastport.h>
#include <graphics/text.h>
#include <intuition/screens.h>
#include <proto/exec.h>
#include <proto/graphics.h>
#include <proto/intuition.h>
#include <proto/diskfont.h>

#include <stdio.h>
#include <string.h>

#include "itidy_headless_environment.h"
#include "Settings/WorkbenchPrefs.h"
#include "Settings/IControlPrefs.h"
#include "window_management.h"

static BOOL itidy_headless_error(char *error, UWORD error_size,
                                 const char *message)
{
    if (error && error_size > 0)
    {
        strncpy(error, message, error_size - 1);
        error[error_size - 1] = '\0';
    }
    return FALSE;
}

static BOOL itidy_headless_font_exists(const char *font_name)
{
    char path[320];
    BPTR lock;

    if (strchr(font_name, ':'))
    {
        if (strlen(font_name) >= sizeof(path))
            return FALSE;
        strcpy(path, font_name);
    }
    else
    {
        snprintf(path, sizeof(path), "FONTS:%s", font_name);
    }

    lock = Lock((STRPTR)path, ACCESS_READ);
    if (!lock)
        return FALSE;
    UnLock(lock);
    return TRUE;
}

BOOL itidy_headless_environment_init(iTidy_HeadlessEnvironment *environment,
                                     const iTidy_ScriptOptions *options,
                                     char *error, UWORD error_size)
{
    struct Screen *screen = NULL;
    struct TextAttr font_attr;
    int auto_font_size = 8;
    char auto_font_name[256];

    if (!environment || !options)
        return itidy_headless_error(error, error_size,
                                    "Missing headless environment data");

    memset(environment, 0, sizeof(*environment));
    strcpy(auto_font_name, "topaz.font");
    if (options->font_name_source == ITIDY_TARGET_AUTO ||
        options->font_size_source == ITIDY_TARGET_AUTO)
        GetWorkbenchIconFont(auto_font_name, &auto_font_size);

    if (options->screen_width_source == ITIDY_TARGET_AUTO ||
        options->screen_height_source == ITIDY_TARGET_AUTO ||
        options->screen_depth_source == ITIDY_TARGET_AUTO)
    {
        screen = LockPubScreen((STRPTR)"Workbench");
        if (screen)
        {
            if (options->screen_width_source == ITIDY_TARGET_AUTO)
                environment->process.screen_width = screen->Width;
            if (options->screen_height_source == ITIDY_TARGET_AUTO)
                environment->process.screen_height = screen->Height;
            if (options->screen_depth_source == ITIDY_TARGET_AUTO &&
                screen->RastPort.BitMap)
                environment->process.screen_depth =
                    screen->RastPort.BitMap->Depth;
        }
    }

    if (options->screen_width_source == ITIDY_TARGET_EXPLICIT)
        environment->process.screen_width = options->screen_width;
    if (options->screen_height_source == ITIDY_TARGET_EXPLICIT)
        environment->process.screen_height = options->screen_height;
    if (options->screen_depth_source == ITIDY_TARGET_EXPLICIT)
        environment->process.screen_depth = options->screen_depth;

    if (screen)
        UnlockPubScreen((STRPTR)"Workbench", screen);
    screen = NULL;

    if (environment->process.screen_width <= 0 ||
        environment->process.screen_height <= 0)
        return itidy_headless_error(
            error, error_size,
            "AUTO screen metrics unavailable; set SCREENWIDTH and SCREENHEIGHT");
    if (environment->process.screen_depth == 0)
        return itidy_headless_error(
            error, error_size,
            "AUTO screen depth unavailable; set SCREENDEPTH");

    if (options->font_name_source == ITIDY_TARGET_EXPLICIT)
        strncpy(environment->font_name, options->font_name,
                sizeof(environment->font_name) - 1);
    else
        strncpy(environment->font_name, auto_font_name,
                sizeof(environment->font_name) - 1);

    if (options->font_size_source == ITIDY_TARGET_EXPLICIT)
        environment->font_size = options->font_size;
    else
        environment->font_size = (UWORD)auto_font_size;

    if (environment->font_name[0] == '\0' ||
        environment->font_size == 0)
        return itidy_headless_error(error, error_size,
                                    "Unable to resolve icon font");

    if (options->font_name_source == ITIDY_TARGET_EXPLICIT &&
        !itidy_headless_font_exists(environment->font_name))
        return itidy_headless_error(
            error, error_size,
            "Requested icon font is unavailable");

    fetchWorkbenchSettings(&environment->process.workbench);
    if (!fetchIControlSettings(&environment->process.icontrol))
        memset(&environment->process.icontrol, 0,
               sizeof(environment->process.icontrol));

    memset(&font_attr, 0, sizeof(font_attr));
    font_attr.ta_Name = (STRPTR)environment->font_name;
    font_attr.ta_YSize = environment->font_size;
    environment->font = OpenDiskFont(&font_attr);
    if (!environment->font)
        return itidy_headless_error(
            error, error_size,
            "Requested icon font is unavailable at the required size");
    if (environment->font->tf_YSize != environment->font_size)
    {
        CloseFont(environment->font);
        environment->font = NULL;
        return itidy_headless_error(
            error, error_size,
            "Disk font did not match the requested size");
    }

    InitBitMap(&environment->bitmap, 1, 1, 1);
    environment->plane = AllocRaster(1, 1);
    if (!environment->plane)
    {
        CloseFont(environment->font);
        environment->font = NULL;
        return itidy_headless_error(error, error_size,
                                    "Unable to allocate headless bitmap");
    }
    environment->bitmap.Planes[0] = environment->plane;
    InitRastPort(&environment->rast_port);
    environment->rast_port.BitMap = &environment->bitmap;
    SetFont(&environment->rast_port, environment->font);
    environment->process.icon_rast_port = &environment->rast_port;

    strncpy(environment->process.icontrol.iconTextFontName,
            environment->font_name,
            sizeof(environment->process.icontrol.iconTextFontName) - 1);
    environment->process.icontrol.iconTextFontSize = environment->font_size;
    environment->process.icontrol.iconTextFontCharWidth =
        environment->font->tf_XSize;

    return TRUE;
}

void itidy_headless_environment_cleanup(
    iTidy_HeadlessEnvironment *environment)
{
    if (!environment)
        return;

    if (environment->plane)
    {
        FreeRaster(environment->plane, 1, 1);
        environment->plane = NULL;
    }
    if (environment->font)
    {
        CloseFont(environment->font);
        environment->font = NULL;
    }
    environment->process.icon_rast_port = NULL;
}
