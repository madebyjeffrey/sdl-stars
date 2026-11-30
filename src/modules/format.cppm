module;
#include <algorithm>
#include <array>
#include <cerrno>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>
#include <type_traits>
#include <variant>
#include "../../src/platform/encoding.h"

export module stars.format;
export import stars.encoding;

#define STARS_MODULE_INTERFACE
// Preserve C++ linkage for the Objective-C++ and independent header consumers.
export extern "C++" {
#include "../../src/platform/nativeformat.h"
}
