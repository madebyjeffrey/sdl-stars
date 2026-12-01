module;
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>
#include "../../compat/win32/include/windows.h"
#include "../../compat/win32/include/commctrl.h"

export module stars.controls;
export import stars.win32;

#define STARS_MODULE_INTERFACE
export extern "C++" {
#include "../../src/ui/controls.h"
}
