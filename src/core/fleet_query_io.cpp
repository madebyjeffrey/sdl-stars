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

static thread_local const FLEETQUERYIO *lpIO;
const FLEETQUERYIO                     &FleetQueryIO() noexcept {
    static const FLEETQUERYIO io;
    return lpIO ? *lpIO : io;
}
FLEETQUERYIOSCOPE::FLEETQUERYIOSCOPE(const FLEETQUERYIO &io) noexcept : io(io), lpPrev(lpIO) { lpIO = &this->io; }
FLEETQUERYIOSCOPE::~FLEETQUERYIOSCOPE() noexcept { lpIO = lpPrev; }
