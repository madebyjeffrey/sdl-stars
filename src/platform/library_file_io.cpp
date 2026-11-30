#include <algorithm>
#include <array>
#include <cerrno>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <variant>
import stars.library_storage;

static thread_local const LIBRARYFILEIO *lpIO;
const LIBRARYFILEIO                     &LibraryFileIO() noexcept {
    static const LIBRARYFILEIO io;
    return lpIO ? *lpIO : io;
}
LIBRARYFILEIOSCOPE::LIBRARYFILEIOSCOPE(const LIBRARYFILEIO &io) noexcept : io(io), lpPrev(lpIO) { lpIO = &this->io; }
LIBRARYFILEIOSCOPE::~LIBRARYFILEIOSCOPE() noexcept { lpIO = lpPrev; }
