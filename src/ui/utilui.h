#ifndef STARS_DECOMPILED_UTILUI_H
#define STARS_DECOMPILED_UTILUI_H

#include "win.h"
#ifndef STARS_MODULE_INTERFACE
#include <cstdint>
#endif
#include "windows.h"

void SelectOursAtObject(APPSESSION &app, POINT16 *ppt);
void DrawABunchOfStars(APPSESSION &app, HDC hdc, RECT *prc);

#endif
