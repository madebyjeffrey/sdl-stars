#ifndef STARS_FILEFAMILY_H
#define STARS_FILEFAMILY_H
#ifndef STARS_MODULE_INTERFACE
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#endif
struct NATIVEFAMILYSTATE;
// Cooperating readers hold the same OS lock as writers. A durable undo journal
// restores an interrupted transaction before any subsequent family access.
class NATIVEFAMILY {
    std::shared_ptr<NATIVEFAMILYSTATE> lpState;
    bool                               fWriter = false, fOwner = false, fComplete = false;

  public:
    explicit NATIVEFAMILY(std::string_view szBase, bool fWrite = false) noexcept;
    ~NATIVEFAMILY();
    NATIVEFAMILY(const NATIVEFAMILY &) = delete;
    NATIVEFAMILY &operator=(const NATIVEFAMILY &) = delete;
    explicit      operator bool() const noexcept { return bool(lpState); }
    bool          Commit() noexcept;
    bool          Rollback() noexcept;
};
bool                       FDiscardNativeNewGame(std::string_view szDirectory, std::string_view szName) noexcept;
bool                       FCopyNativeFileDurable(std::string_view szSource, std::string_view szTarget) noexcept;
std::optional<std::string> SzNativeFamilyBase(std::string_view szPath);
#endif
