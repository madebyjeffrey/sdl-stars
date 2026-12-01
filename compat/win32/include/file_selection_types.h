#ifndef STARS_FILE_SELECTION_TYPES_H
#define STARS_FILE_SELECTION_TYPES_H

#ifndef STARS_MODULE_INTERFACE
#include <climits>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <functional>
#include <optional>
#include <string>
#include <variant>
#include <vector>
#endif

namespace win32::files {

#ifdef _WIN32
inline constexpr int cchPathBuffer = _MAX_PATH;
#else
inline constexpr int cchPathBuffer = PATH_MAX;
#endif

enum class FILESELECTIONMODE : std::uint8_t { open, save };

struct FILESELECTIONFILTER {
    std::string szName;
    std::string szPattern;
};

enum class FILESELECTIONERROR : std::uint8_t {
    invalidRequest,
    invalidPath,
    unsupportedOption,
    ownerUnavailable,
    allocationFailure,
    bufferTooSmall,
    backendFailure,
};

struct FILESELECTIONREQUEST {
    FILESELECTIONMODE mode = FILESELECTIONMODE::open;
    std::string szTitle;
    std::string szInitialDirectory;
    std::string szInitialPath;
    std::string szDefaultExtension;
    std::vector<FILESELECTIONFILTER> rgFilters;
    std::size_t iFilter = 0;
    // When set, capacity includes the terminating NUL.
    std::optional<std::size_t> cbPathMax;
    bool fMustExist = false;
    bool fRequireWritable = false;
    bool fConfirmOverwrite = false;
    bool fChangeCurrentDirectory = true;
};

struct FILESELECTIONCANCELLED {};

struct FILESELECTIONSELECTED {
    std::string szPath;
    std::optional<std::size_t> iFilter;
    bool fExtensionDifferent = false;
};

struct FILESELECTIONFAILURE {
    FILESELECTIONERROR error;
    // Required path bytes include the terminating NUL for bufferTooSmall.
    std::size_t cbRequiredPath = 0;
};

using FILESELECTIONRESULT = std::variant<FILESELECTIONSELECTED, FILESELECTIONCANCELLED, FILESELECTIONFAILURE>;
using FILESELECTIONPUMP = std::function<bool()>;

} // namespace win32::files

#endif
