#include <algorithm>
#include <array>
#include <cerrno>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <variant>
#include <vector>
/* Logoff rejection must not strand the legacy game's exit branches. */
#include <limits>
import stars.win32;
#include <stdio.h>

#define CHECK(f) do { if (!(f)) { fprintf(stderr, "line %d: %s\n", __LINE__, #f); return 1; } } while (0)
int main(void) {
    win32::MSG msg;
    CHECK(!win32::ExitWindowsEx(win32::EWX_LOGOFF, std::numeric_limits<std::uint32_t>::max()));
    CHECK(win32::GetLastError() == win32::ERROR_NOT_SUPPORTED);
    CHECK(!win32::PeekMessageA(&msg, NULL, 0, 0, win32::PM_REMOVE));
    CHECK(!win32::ExitWindowsEx(1, 0));
    CHECK(win32::GetLastError() == win32::ERROR_NOT_SUPPORTED);
    CHECK(!win32::PeekMessageA(&msg, NULL, 0, 0, win32::PM_REMOVE));
    CHECK(!ui::RequestQuit(77));
    CHECK(win32::GetLastError() == win32::ERROR_NOT_SUPPORTED);
    CHECK(win32::PeekMessageA(&msg, NULL, 0, 0, win32::PM_REMOVE));
    CHECK(msg.message == win32::WM_QUIT && msg.wParam == 77);
    CHECK(!win32::PeekMessageA(&msg, NULL, 0, 0, win32::PM_REMOVE));
    StarsCompatShutdown();
    return 0;
}
