module;
#include <cstdint>
#include <string_view>
#include "../../src/platform/fileio.h"
#include "../../src/platform/filesession.h"
#include "../../src/platform/filesystem.h"
#include "../../src/platform/native_publish.h"
#include "../../src/platform/native_process.h"
#include "../../src/platform/path_utf8.h"

export module stars.archive;
export import stars.filesystem;

#define STARS_MODULE_INTERFACE
// Preserve C++ linkage for the Objective-C++ and independent header consumers.
export extern "C++" {
#include "../../src/platform/libraryzip.h"
}
