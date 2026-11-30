#include <SDL3/SDL.h>
#include <algorithm>
#include <array>
#include <cerrno>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <limits>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>
import stars.win32;

static thread_local const COMPATCHOOSERIO *lpIO;
const COMPATCHOOSERIO                     &CompatChooserIO() noexcept {
    static const COMPATCHOOSERIO io;
    return lpIO ? *lpIO : io;
}
COMPATCHOOSERIOSCOPE::COMPATCHOOSERIOSCOPE(const COMPATCHOOSERIO &io) noexcept : io(io), lpPrev(lpIO) { lpIO = &this->io; }
COMPATCHOOSERIOSCOPE::~COMPATCHOOSERIOSCOPE() noexcept { lpIO = lpPrev; }
