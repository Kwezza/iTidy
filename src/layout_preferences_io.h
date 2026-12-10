#ifndef LAYOUT_PREFERENCES_IO_H
#define LAYOUT_PREFERENCES_IO_H

#include <exec/types.h>
#include "layout_preferences.h"

BOOL itidy_save_preferences_to_file(const char *filepath,
                                    const LayoutPreferences *prefs,
                                    const DefIconsExcludePaths *ep);

BOOL itidy_load_preferences_from_file(const char *filepath,
                                      LayoutPreferences *prefs,
                                      DefIconsExcludePaths *ep);

#endif
