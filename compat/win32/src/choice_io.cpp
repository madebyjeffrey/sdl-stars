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

static thread_local const COMPATCHOICEIO *lpIO;
const COMPATCHOICEIO                     &CompatChoiceIO() noexcept {
    static const COMPATCHOICEIO io;
    return lpIO ? *lpIO : io;
}
COMPATCHOICEIOSCOPE::COMPATCHOICEIOSCOPE(const COMPATCHOICEIO &io) noexcept : io(io), lpPrev(lpIO) { lpIO = &this->io; }
COMPATCHOICEIOSCOPE::~COMPATCHOICEIOSCOPE() noexcept { lpIO = lpPrev; }
