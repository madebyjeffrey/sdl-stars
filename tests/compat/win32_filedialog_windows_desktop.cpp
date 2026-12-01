/* Opt-in desktop qualification: real system pickers, automatically cancelled. */
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include "filedialog_windows_bridge.h"

using namespace win32::files;

#define CHECK(f) do { if (!(f)) { fprintf(stderr, "line %d: %s\n", __LINE__, #f); return 1; } } while (0)
struct NATIVEPICKERCHECK {
    HWND hwndOwner;
    int cDialogs, cPumps, fBad;
};

static BOOL CALLBACK FCancelNativePicker(HWND hwnd, LPARAM l) {
    auto *lp = reinterpret_cast<NATIVEPICKERCHECK *>(l);
    wchar_t wszClass[64];

    if (GetWindow(hwnd, GW_OWNER) != lp->hwndOwner || !IsWindowVisible(hwnd)) return TRUE;
    GetClassNameW(hwnd, wszClass, 64);
    if (wcscmp(wszClass, L"#32770") != 0) return TRUE;
    if (IsWindowEnabled(lp->hwndOwner)) lp->fBad = 1;
    lp->cDialogs++;
    PostMessageW(hwnd, WM_COMMAND, IDCANCEL, 0);
    return FALSE;
}

static bool FPumpNativeCheck(NATIVEPICKERCHECK &check) {
    check.cPumps++;
    if (check.cDialogs == 0)
        EnumThreadWindows(GetCurrentThreadId(), FCancelNativePicker, reinterpret_cast<LPARAM>(&check));
    return check.cPumps < 250;
}

int main(void) {
    NATIVEPICKERCHECK check = {};
    wchar_t wszCwd[32768], wszAfter[32768];
    char szFolder[32768];
    FILESELECTIONREQUEST request;

    CHECK(GetCurrentDirectoryW(32768, wszCwd));
    CHECK(WideCharToMultiByte(CP_UTF8, 0, wszCwd, -1, szFolder, sizeof(szFolder), nullptr, nullptr));
    request.szTitle = "Stars native picker check \xc3\xa9";
    request.szInitialDirectory = szFolder;
    request.szInitialPath = "\xce\xa9.m1";
    request.rgFilters = {{"Game \xc3\xa9", "*.m?;*.hst"}, {"All", "*.*"}};
    check.hwndOwner = CreateWindowExW(0, L"STATIC", L"Stars native picker check owner", WS_OVERLAPPED,
                                      0, 0, 400, 300, nullptr, nullptr, nullptr, nullptr);
    CHECK(check.hwndOwner);
    for (const auto mode : {FILESELECTIONMODE::open, FILESELECTIONMODE::save}) {
        check.cDialogs = 0;
        check.cPumps = 0;
        request.mode = mode;
        const auto result = IChooseWindowsFile(check.hwndOwner, request, [&] { return FPumpNativeCheck(check); });
        CHECK(std::holds_alternative<FILESELECTIONCANCELLED>(result));
        CHECK(check.cDialogs == 1 && check.cPumps > 0 && !check.fBad);
        CHECK(IsWindowEnabled(check.hwndOwner));
        CHECK(GetCurrentDirectoryW(32768, wszAfter) && wcscmp(wszCwd, wszAfter) == 0);
    }
    CHECK(DestroyWindow(check.hwndOwner));
    puts("Real Windows open/save pickers created, owned, pumped and cancelled successfully");
    return 0;
}
