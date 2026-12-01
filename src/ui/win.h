#ifndef STARS_DECOMPILED_WIN_H
#define STARS_DECOMPILED_WIN_H

// The SDL desktop interface: wrapper API, game code (common.h) and UI headers.
// The game code includes only common.h.

#include "windows.h"
#include "commctrl.h"
#ifndef STARS_MODULE_INTERFACE
#include <string_view>
#endif

#ifndef STARS_MODULE_INTERFACE
#include <io.h>
#endif

#include "common.h"

// Application messages (WM_USER + 0x64...).
inline constexpr auto WM_STARS_STARTUP = 0x0464;
inline constexpr auto WM_STARS_HOST = 0x0465;
inline constexpr auto WM_STARS_CONTINUE = 0x0466;
inline constexpr auto WM_STARS_SCAN_RESIZE = (win32::WM_APP + 2);
#include "battleui.h"
#include "buildui.h"
#include "createui.h"
#include "fileui.h"
#include "init.h"
#include "logui.h"
#include "libraryui.h"
#include "mdi.h"
#include "mineui.h"
#include "msgui.h"
#include "nativeui.h"
#include "planetui.h"
#include "popup.h"
#include "produceui.h"
#include "raceui.h"
#include "reportui.h"
#include "researchui.h"
#include "scan.h"
#include "scaninspect.h"
#include "ship2ui.h"
#include "shipui.h"
#include "stars.h"
#include "tb.h"
#include "thingui.h"
#include "tutor.h"
#include "tutor2.h"
#include "utilgenui.h"
#include "utilui.h"
#include "vcr.h"

// All window text and file paths use UTF-8.
std::optional<std::size_t> CchGetUtf8WindowText(HWND hwnd, std::span<char> psz);
bool FSetNativeWindowTitle(HWND hwnd, std::string_view psz);


#include "wincompat_calls.h"

#endif
