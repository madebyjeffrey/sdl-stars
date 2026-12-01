module;
#include <SDL3/SDL.h>
#include <algorithm>
#include <array>
#include <bit>
#include <cerrno>
#include <climits>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <limits>
#include <memory>
#include <new>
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
#include "../../src/platform/windowtypes.h"
#include "../../src/platform/ui_values.h"
#include "../../src/platform/errors.h"
#include "../../src/platform/callbackcontext.h"
#include "../../src/platform/fileio.h"
#include "../../src/platform/filesession.h"
#include "../../src/platform/filesystem.h"
#include "../../src/platform/native_publish.h"
#include "../../src/platform/native_process.h"
#include "../../src/platform/path_utf8.h"

export module stars.win32;
export import stars.foundation;
export import stars.ui_types;
export import stars.errors;
export import stars.filesystem;

#define STARS_MODULE_INTERFACE
// Preserve C++ linkage for the Objective-C++ and independent header consumers.
export extern "C++" {
#include "../../compat/win32/include/commctrl.h"
#include "../../compat/win32/include/file_selection.h"
#include "../../compat/win32/include/file_selection_types.h"
#include "../../compat/win32/include/messagepayload.h"
#include "../../compat/win32/include/resourcecodec.h"
#include "../../compat/win32/include/stars_compat.h"
#include "../../compat/win32/include/wincompat_api.h"
#include "../../compat/win32/include/wincompat_calls.h"
#include "../../compat/win32/include/wincompat_constants.h"
#include "../../compat/win32/include/wincompat_structs.h"
#include "../../compat/win32/include/wincompat_types.h"
#include "../../compat/win32/include/wincompat_values.h"
#include "../../compat/win32/include/windows.h"
#include "../../compat/win32/src/internal.h"
#include "../../compat/win32/src/audio_io.h"
#include "../../compat/win32/src/choice_io.h"
#include "../../compat/win32/src/chooser_io.h"
#include "../../compat/win32/src/cleanup.h"
#include "../../compat/win32/src/display_io.h"
#include "../../compat/win32/src/external_io.h"
#include "../../compat/win32/src/file_read.h"
#include "../../compat/win32/src/filedialog_backend.h"
#include "../../compat/win32/src/filedialog_cocoa_bridge.h"
#include "../../compat/win32/src/filedialog_windows_bridge.h"
#include "../../compat/win32/src/folder_io.h"
#include "../../compat/win32/src/input_io.h"
#include "../../compat/win32/src/message_alloc_io.h"
#include "../../compat/win32/src/path_io.h"
#include "../../compat/win32/src/platform.h"
#include "../../compat/win32/src/profile_io.h"
#include "../../compat/win32/src/profile_text_io.h"
#include "../../compat/win32/src/render_io.h"
#include "../../compat/win32/src/time_io.h"
#include "../../compat/win32/src/window_io.h"
#include "../../compat/win32/src/windows_chooser_io.h"
}
