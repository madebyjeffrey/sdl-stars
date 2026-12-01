#ifndef STARS_FILEDIALOG_WINDOWS_SDK_H
#define STARS_FILEDIALOG_WINDOWS_SDK_H
#include "filedialog_windows_bridge.h"
#include <windows.h>
#include <commdlg.h>

struct WINDOWSCHOOSERSDK {
    decltype(&GetOpenFileNameW) pfnGetOpenFileNameW;
    decltype(&GetSaveFileNameW) pfnGetSaveFileNameW;
    decltype(&CommDlgExtendedError) pfnCommDlgExtendedError;
};

win32::files::FILESELECTIONRESULT IChooseWindowsFileWithSdk(
    void *lpWindow, const win32::files::FILESELECTIONREQUEST &request,
    const win32::files::FILESELECTIONPUMP &pfnPump, const WINDOWSCHOOSERSDK &sdk);
#endif
