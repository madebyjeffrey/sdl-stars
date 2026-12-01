#include <SDL3/SDL.h>
#include <algorithm>
#include <array>
#include <cerrno>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <limits>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>
import stars.win32;

using namespace win32::files;

static bool FPumpWindowsChooser(HWND hwndOwner) {
    win32::MSG msg;

    while (win32::PeekMessageA(&msg, nullptr, 0, 0, win32::PM_REMOVE)) {
        if (msg.message == win32::WM_QUIT) { win32::PostQuitMessage(static_cast<int>(msg.wParam)); return false; }
        win32::TranslateMessage(&msg); win32::DispatchMessageA(&msg);
        if (FStarsErrorPending()) return false;
        if (hwndOwner && !win32::IsWindow(hwndOwner)) return false;
    }
    return !FStarsErrorPending() && (!hwndOwner || win32::IsWindow(hwndOwner));
}

FILESELECTIONRESULT ICompatChooseFile(HWND hwndOwner, const FILESELECTIONREQUEST &request) {
    void *lpWindow = nullptr;

    if (request.rgFilters.size() > cCompatFileFiltersMax)
        return FILESELECTIONFAILURE{FILESELECTIONERROR::invalidRequest};
    if (hwndOwner && hwndOwner->lpWindow.get())
        lpWindow = SDL_GetPointerProperty(SDL_GetWindowProperties(hwndOwner->lpWindow.get()), SDL_PROP_WINDOW_WIN32_HWND_POINTER, nullptr);
    const FILESELECTIONPUMP pfnPump = [hwndOwner] { return FPumpWindowsChooser(hwndOwner); };
    return WindowsChooserIO().pfnIChooseWindowsFile(lpWindow, request, pfnPump);
}
