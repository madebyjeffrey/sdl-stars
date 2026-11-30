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
#include <memory>
#include <new>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <variant>
#include <vector>
import stars.core;

static thread_local const PLAYERCHOICEIO *lpIO;
const PLAYERCHOICEIO                     &PlayerChoiceIO() noexcept {
    static const PLAYERCHOICEIO io;
    return lpIO ? *lpIO : io;
}
PLAYERCHOICEIOSCOPE::PLAYERCHOICEIOSCOPE(const PLAYERCHOICEIO &io) noexcept : io(io), lpPrev(lpIO) { lpIO = &this->io; }
PLAYERCHOICEIOSCOPE::~PLAYERCHOICEIOSCOPE() noexcept { lpIO = lpPrev; }
