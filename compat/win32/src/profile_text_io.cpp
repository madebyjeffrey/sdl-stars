#include <algorithm>
#include <array>
#include <cerrno>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <string_view>
#include <type_traits>
#include <variant>
import stars.win32;

static thread_local const PROFILETEXTIO *lpIO;
const PROFILETEXTIO                     &ProfileTextIO() noexcept {
    static const PROFILETEXTIO io;
    return lpIO ? *lpIO : io;
}
PROFILETEXTIOSCOPE::PROFILETEXTIOSCOPE(const PROFILETEXTIO &io) noexcept : io(io), lpPrev(lpIO) { lpIO = &this->io; }
PROFILETEXTIOSCOPE::~PROFILETEXTIOSCOPE() noexcept { lpIO = lpPrev; }
