#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string_view>
#include <type_traits>
#include <utility>
#include <variant>
import stars.filesystem;
import stars.encoding;

#include <cerrno>
#include <filesystem>
#include <random>
#include <string>
#include <system_error>

namespace fs = std::filesystem;

static bool FPathValid(std::string_view szPath) {
    return !szPath.empty() && FUtf8Valid(szPath);
}

static std::optional<std::string> SzPath(const fs::path &pth) {
    std::string sz = SzFromUtf8(pth.generic_u8string());
    if (!FUtf8Valid(sz))
        return std::nullopt;
    return sz;
}

std::optional<std::string> SzFilesystemTempDir() {
    try {
        fs::path pthBase = fs::canonical(fs::temp_directory_path());
        std::random_device randDevice;
        static const char rgchHex[] = "0123456789abcdef";
        for (int iTry = 0; iTry < 64; iTry++) {
            std::string szName = "stars-";
            std::error_code ec;
            for (int iChar = 0; iChar < 32; iChar++)
                szName += rgchHex[randDevice() & 15];
            fs::path pthCandidate = pthBase / szName;
            std::optional<std::string> szCandidate = SzPath(pthCandidate);
            if (!szCandidate)
                return std::nullopt;
            if (fs::create_directory(pthCandidate, ec))
                return szCandidate;
            if (ec && ec != std::errc::file_exists)
                return std::nullopt;
        }
    } catch (...) {
        // Allocation, encoding and filesystem exceptions must preserve the service failure contract.
    }
    return std::nullopt;
}

bool FFilesystemCreateDirectory(std::string_view szPath) {
    if (!FPathValid(szPath))
        return false;
    try {
        std::error_code ec;
        return fs::create_directory(PathFromUtf8(szPath), ec) && !ec;
    } catch (...) {
        return false;
    }
}

std::optional<std::string> SzFilesystemCanonicalPath(std::string_view szPath) {
    if (!FPathValid(szPath))
        return std::nullopt;
    try {
        return SzPath(fs::canonical(PathFromUtf8(szPath)));
    } catch (...) {
        return std::nullopt;
    }
}

bool FFilesystemRemove(std::string_view szPath) {
    if (!FPathValid(szPath))
        return false;
    try {
        std::error_code ec;
        return fs::remove(PathFromUtf8(szPath), ec) && !ec;
    } catch (...) {
        return false;
    }
}

// Inspection can create transaction state beneath the private copy. Its
// descendants may exceed the fixed path buffers used by the legacy importer.
void RemoveFilesystemTempTree(std::string_view szPath) noexcept {
    if (!FPathValid(szPath)) return;
    try {
        std::error_code ec;
        fs::remove_all(PathFromUtf8(szPath), ec);
    } catch (...) {}
}
int CreateNativeDir(std::string_view pszDir) { return ICreateNativeDirectory(pszDir, 0777); }
bool FNativeEnumerateDirectory(std::string_view pszDir, const FNativePathEntryProc &pfnEntry) {
    std::optional<std::string> szEntry;
    if (!pfnEntry) return false;
    NATIVEDIROWNER directory = PdirNativeOpen(pszDir);
    if (!directory) return false;
    for (;;) {
        errno = 0;
        szEntry = SzNativeReadDir(directory.get());
        if (!szEntry) return errno == 0;
        if (!FUtf8Valid(*szEntry)) { errno = EILSEQ; return false; }
        if (!pfnEntry(*szEntry)) return true;
    }
}
std::optional<std::int64_t> FNativeFileSize(std::string_view pszFile) {
    const auto info = IGetNativeFileInfo(pszFile, NATIVELINKMODE::follow);
    if (!info || !info->fRegular) return std::nullopt;
    return info->cb;
}
bool FNativeDirectoryExists(std::string_view pszDir) {
    const auto info = IGetNativeFileInfo(pszDir, NATIVELINKMODE::follow);
    return info && info->fDirectory != 0;
}
std::optional<NATIVEPATHINFO> FNativePathInfo(std::string_view psz) {
    const auto info = IGetNativeFileInfo(psz, NATIVELINKMODE::inspect);
    if (!info) return std::nullopt;
    return NATIVEPATHINFO{static_cast<bool>(info->fDirectory), static_cast<bool>(info->fLink)};
}
NATIVEFILE *PfOpenNativeFile(std::string_view psz, NATIVEFILEMODE mode) { return PfNativeOpen(psz, mode); }
