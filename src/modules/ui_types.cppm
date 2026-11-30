module;
#include <cstdint>

export module stars.ui_types;

#define STARS_MODULE_INTERFACE
// Preserve C++ linkage for the Objective-C++ and independent header consumers.
export extern "C++" {
#include "../../src/platform/windowtypes.h"
#include "../../src/platform/ui_values.h"
}
