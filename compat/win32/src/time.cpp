#include <algorithm>
#include <array>
#include <cerrno>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <string_view>
#include <type_traits>
#include <variant>
/* GetTickCount's 32-bit monotonic millisecond conversion adapted from
 * Free API src/winbase.cpp. Copyright (c) 2026 Robert Vokac.
 * MIT license: ../LICENSE.free-api. Stars C++20/SDL3 adaptation, October 10, 2026.
 */
import stars.win32;
#include <SDL3/SDL.h>

DWORD win32::GetTickCount(void) {
    // SDL owns the monotonic clock; truncation preserves Win32's 49.7-day wrap.
    return static_cast<DWORD>(CompatTimeIO().pfnGetTicks());
}
