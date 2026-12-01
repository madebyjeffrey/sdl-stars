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
import stars.win32;

static thread_local DWORD dwError;

DWORD win32::GetLastError(void) { return dwError; }
void win32::SetLastError(DWORD dw) { dwError = dw; }
