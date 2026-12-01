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

static thread_local const LIBRARYPUBLICATIONIO *lpIO;
const LIBRARYPUBLICATIONIO                     &LibraryPublicationIO() noexcept {
    static const LIBRARYPUBLICATIONIO io;
    return lpIO ? *lpIO : io;
}
LIBRARYPUBLICATIONIOSCOPE::LIBRARYPUBLICATIONIOSCOPE(const LIBRARYPUBLICATIONIO &io) noexcept : io(io), lpPrev(lpIO) { lpIO = &this->io; }
LIBRARYPUBLICATIONIOSCOPE::~LIBRARYPUBLICATIONIOSCOPE() noexcept { lpIO = lpPrev; }

LIBRARYFILEINSPECTRESULT FInspectSavedFile(std::string_view szPath, DtFileType dt, int iplr, LIBRARYFILEINSPECTREQUEST request) {
    NATIVEFILEOWNER file(PfOpenSaveImage(szPath), ICloseNativeFile);
    return file ? FInspectImportStream(file.get(), dt, iplr, request) : LIBRARYFILEINSPECTRESULT{};
}
