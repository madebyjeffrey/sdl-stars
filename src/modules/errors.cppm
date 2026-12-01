module;
#include <cstdint>
#include <type_traits>

export module stars.errors;

#define STARS_MODULE_INTERFACE
// Preserve C++ linkage for the Objective-C++ and independent header consumers.
export extern "C++" {
#include "../../src/platform/errors.h"
#include "../../src/platform/callbackcontext.h"
}
