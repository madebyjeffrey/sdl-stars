module;
#include <algorithm>
#include <array>
#include <cerrno>
#include <climits>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <variant>
#include <vector>
#include "../../src/platform/windowtypes.h"
#include "../../src/platform/ui_values.h"
#include "../../src/platform/errors.h"
#include "../../src/platform/callbackcontext.h"
#include "../../src/platform/encoding.h"
#include "../../src/platform/value.h"
#include "../../src/platform/fileio.h"
#include "../../src/platform/filesession.h"
#include "../../src/platform/filesystem.h"
#include "../../src/platform/native_publish.h"
#include "../../src/platform/native_process.h"
#include "../../src/platform/path_utf8.h"

export module stars.native;
export import stars.ui_types;
export import stars.errors;
export import stars.filesystem;

#define STARS_MODULE_INTERFACE
// Preserve C++ linkage for the Objective-C++ and independent header consumers.
export extern "C++" {
#include "../../src/platform/native.h"
#include "../../src/platform/file_guard.h"
}
