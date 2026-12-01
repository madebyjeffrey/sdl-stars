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

static thread_local const RECORDIO *lpIO;
const RECORDIO                     &RecordIO() noexcept {
    static const RECORDIO io;
    return lpIO ? *lpIO : io;
}
RECORDIOSCOPE::RECORDIOSCOPE(const RECORDIO &io) noexcept : io(io), lpPrev(lpIO) { lpIO = &this->io; }
RECORDIOSCOPE::~RECORDIOSCOPE() noexcept { lpIO = lpPrev; }
