#include <algorithm>
#include <array>
#include <bit>
#include <cassert>
#include <cctype>
#include <cerrno>
#include <climits>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <functional>
#include <limits>
#include <memory>
#include <new>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <variant>
#include <vector>
import stars.ui;

static thread_local const DESKTOPCHOICEIO *lpIO;
const DESKTOPCHOICEIO                     &DesktopChoiceIO() noexcept {
    static const DESKTOPCHOICEIO io;
    return lpIO ? *lpIO : io;
}
DESKTOPCHOICEIOSCOPE::DESKTOPCHOICEIOSCOPE(const DESKTOPCHOICEIO &io) noexcept : io(io), lpPrev(lpIO) { lpIO = &this->io; }
DESKTOPCHOICEIOSCOPE::~DESKTOPCHOICEIOSCOPE() noexcept { lpIO = lpPrev; }
