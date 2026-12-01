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

static thread_local const PRESENTATIONIO *lpIO;
const PRESENTATIONIO                     &PresentationIO() noexcept {
    static const PRESENTATIONIO io;
    return lpIO ? *lpIO : io;
}
PRESENTATIONIOSCOPE::PRESENTATIONIOSCOPE(const PRESENTATIONIO &io) noexcept : io(io), lpPrev(lpIO) { lpIO = &this->io; }
PRESENTATIONIOSCOPE::~PRESENTATIONIOSCOPE() noexcept { lpIO = lpPrev; }
