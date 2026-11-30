module;
#include <atomic>
#include <bit>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <mutex>
#include <new>
#include <span>
#include <type_traits>
#include <utility>

export module stars.foundation;

#define STARS_MODULE_INTERFACE
// Preserve C++ linkage for the Objective-C++ and independent header consumers.
export extern "C++" {
#include "../../src/platform/ownership.h"
#include "../../src/platform/byteview.h"
#include "../../src/platform/value.h"
#include "../../src/platform/wire.h"
#include "../../src/platform/locking.h"
#include "../../src/platform/nativeobject.h"
}
