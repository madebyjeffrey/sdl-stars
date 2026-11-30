#ifndef STARS_NATIVE_FILESESSION_H
#define STARS_NATIVE_FILESESSION_H
#include "fileio.h"
#ifndef STARS_MODULE_INTERFACE
#include <array>
#include <limits>
#include <memory>
#include <mutex>
#endif

struct NATIVEFILEDELETE {
    void operator()(NATIVEFILE *pf) const noexcept;
};
class NATIVEFILESESSION {
    std::mutex lock;
    std::array<std::unique_ptr<NATIVEFILE, NATIVEFILEDELETE>, std::numeric_limits<std::int16_t>::max() + 1> rg;
    friend NATIVEFILE *LegacyFile(std::int16_t hf);
    friend std::int16_t HfNativeTemporaryLegacy();
    friend NATIVEFILEOWNER NfoTakeNativeLegacy(std::int16_t);
    friend NATIVEFILEOPENRESULT HfNativeOpenLegacy(std::string_view, NATIVEFILEOPENOPTIONS);
    friend std::optional<std::size_t> CbNativeReadLegacy(std::int16_t, std::span<std::byte>);
    friend std::optional<std::size_t> CbNativeWriteLegacy(std::int16_t, std::span<const std::byte>);
    friend std::int32_t LNativeSeekLegacy(std::int16_t, std::int32_t, NATIVESEEKORIGIN);
    friend std::optional<std::int64_t> CbNativeSizeLegacy(std::int16_t);
    friend void CloseNativeLegacy(std::int16_t);
public:
    NATIVEFILESESSION() noexcept = default;
    ~NATIVEFILESESSION() noexcept;
    NATIVEFILESESSION(const NATIVEFILESESSION &) = delete;
    NATIVEFILESESSION &operator=(const NATIVEFILESESSION &) = delete;
    void Close() noexcept;
};
// Bind only before admitting file work; stop all borrowers before restoring.
NATIVEFILESESSION *PBindNativeFileSession(NATIVEFILESESSION *session) noexcept;
#endif
