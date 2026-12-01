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

static thread_local const ALERTIO *lpIO;
const ALERTIO                     &AlertIO() noexcept {
    static const ALERTIO io;
    return lpIO ? *lpIO : io;
}
ALERTIOSCOPE::ALERTIOSCOPE(const ALERTIO &io) noexcept : io(io), lpPrev(lpIO) { lpIO = &this->io; }
ALERTIOSCOPE::~ALERTIOSCOPE() noexcept { lpIO = lpPrev; }
