module;
#include <algorithm>
#include <array>
#include <cerrno>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <variant>
#include "../../src/platform/fileio.h"
#include "../../src/platform/filesession.h"
#include "../../src/platform/filesystem.h"
#include "../../src/platform/native_publish.h"
#include "../../src/platform/native_process.h"
#include "../../src/platform/path_utf8.h"

export module stars.library_storage;
export import stars.filesystem;

#define STARS_MODULE_INTERFACE
// Preserve C++ linkage for the Objective-C++ and independent header consumers.
export extern "C++" {
#include "../../src/platform/library_storage.h"
#include "../../src/platform/library_file_io.h"
}
