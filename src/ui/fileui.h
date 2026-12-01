#ifndef STARS_DECOMPILED_FILEUI_H
#define STARS_DECOMPILED_FILEUI_H

#include "win.h"
#ifndef STARS_MODULE_INTERFACE
#include <cstdint>
#endif
#include "windows.h"

INT_PTR  AskSaveDialog(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam);
std::int16_t FCanLeaveCurrentGame(APPSESSION &app);


#endif
