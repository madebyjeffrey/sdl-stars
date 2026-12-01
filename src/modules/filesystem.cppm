module;
#include <algorithm>
#include <array>
#include <cerrno>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <limits>
#include <memory>
#include <mutex>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>
#include "../../src/platform/ownership.h"
#include "../../src/platform/byteview.h"
#include "../../src/platform/value.h"
#include "../../src/platform/wire.h"
#include "../../src/platform/locking.h"
#include "../../src/platform/nativeobject.h"
#include "../../src/platform/encoding.h"
#include "../../src/platform/nativeformat.h"

export module stars.filesystem;
export import stars.foundation;
export import stars.encoding;
export import stars.format;

#define STARS_MODULE_INTERFACE
// Preserve C++ linkage for the Objective-C++ and independent header consumers.
export extern "C++" {
#include "../../src/platform/fileio.h"
#include "../../src/platform/filefamily.h"
#include "../../src/platform/filesession.h"
#include "../../src/platform/filesystem.h"
#include "../../src/platform/native_publish.h"
#include "../../src/platform/native_process.h"
#include "../../src/platform/path_utf8.h"
}
