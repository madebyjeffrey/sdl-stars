#include <algorithm>
#include <array>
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
#include <cerrno>

std::int16_t FWriteLibraryMetadataValues(std::string_view pszDir, std::string_view pszName, int iplr,
                                           long long lPlayed, std::string_view pszExchangeName) {
    char szFile[256], szTemp[256];
    NATIVEFILE *pf;
    int fWritten, fClosed, cch;

    cch = CchSnprintf(std::span{szFile, sizeof(szFile)}, "%s%s.library.tmp", pszDir, szDirSep);
    if (cch <= 0 || static_cast<std::size_t>(cch) >= sizeof(szFile)) return 0;
    pf = PfOpenNativeFile(szFile, NATIVEFILEMODE::writeTruncate);
    if (!pf) return 0;
    fWritten = CchNativePrintf(pf, "2\n%s\n%d\n%lld\n%s\n", pszName, iplr, lPlayed, pszExchangeName) > 0;
    fClosed = ICloseNativeFile(pf) == 0;
    if (!fWritten || !fClosed) { RemoveNativeFile(szFile); return 0; }
    cch = CchSnprintf(std::span{szFile, sizeof(szFile)}, "%s%s.library", pszDir, szDirSep);
    if (cch <= 0 || static_cast<std::size_t>(cch) >= sizeof(szFile)) return 0;
    /* Publish complete metadata, preserving the previous session on failure. */
    cch = CchSnprintf(std::span{szTemp, sizeof(szTemp)}, "%s%s.library.tmp", pszDir, szDirSep);
    if (cch <= 0 || static_cast<std::size_t>(cch) >= sizeof(szTemp)) return 0;
    return ReplaceNativeFile(szTemp, szFile) == 0;
}

std::int16_t FCopyNativeFileContents(NATIVEFILE *pfSource, NATIVEFILE *pfTarget) {
    char rgb[8192];
    std::size_t cb;
    int fOkay;

    fOkay = 1;
    while ((cb = LibraryFileIO().pfnRead(std::as_writable_bytes(std::span{rgb}), pfSource)) != 0) {
        if (LibraryFileIO().pfnWrite(std::as_bytes(std::span{rgb}).first(cb), pfTarget) != cb) { fOkay = 0; break; }
    }
    if (LibraryFileIO().pfnError(pfSource)) fOkay = 0;
    if (LibraryFileIO().pfnClose(pfSource) != 0) fOkay = 0;
    if (LibraryFileIO().pfnClose(pfTarget) != 0) fOkay = 0;
    return fOkay;
}

std::int16_t FCopyNativeFile(std::string_view szSource, std::string_view szTarget) {
    NATIVEFILE *pfSource, *pfTarget;
    int fOkay;

    pfSource = PfOpenNativeFile(szSource, NATIVEFILEMODE::read);
    if (!pfSource) return 0;
    pfTarget = PfOpenNativeFile(szTarget, NATIVEFILEMODE::writeTruncate);
    if (!pfTarget) { ICloseNativeFile(pfSource); return 0; }
    fOkay = FCopyNativeFileContents(pfSource, pfTarget);
    if (!fOkay) RemoveNativeFile(szTarget);
    return fOkay;
}

std::int16_t FCopyNativeFileExclusive(std::string_view szSource, std::string_view szTarget) {
    NATIVEFILE *pfSource, *pfTarget;
    int iErrno;
    int fOkay;

    pfSource = LibraryFileIO().pfnOpen(szSource, NATIVEFILEMODE::read);
    if (!pfSource) return 0;
    pfTarget = LibraryFileIO().pfnOpen(szTarget, NATIVEFILEMODE::writeExclusive);
    if (!pfTarget) {
        iErrno = errno;
        LibraryFileIO().pfnClose(pfSource);
        errno = iErrno;
        return 0;
    }
    fOkay = FCopyNativeFileContents(pfSource, pfTarget);
    if (!fOkay) RemoveNativeFile(szTarget);
    return fOkay;
}

std::int16_t FReadLibraryMetadata(std::string_view pszDirectory, std::span<char> pszName,
                                    int &iplr, long long &lPlayed, std::span<char> pszExchangeName) {
    char szFile[512], szLine[256];
    std::optional<std::size_t> cchLine;
    std::size_t cchLineContent, ichLineEnd;
    NATIVEFILE *pf;
    int iVersion, cchText, cch;
    std::int16_t fRead;
    auto trimLine = [&](std::size_t cch) {
        std::string_view szLineView{szLine, cch};
        cchLineContent = szLineView.find('\0');
        if (cchLineContent == std::string_view::npos) cchLineContent = szLineView.size();
        ichLineEnd = szLineView.substr(0, cchLineContent).find_first_of("\r\n");
        if (ichLineEnd != std::string_view::npos) cchLineContent = ichLineEnd;
        szLine[cchLineContent] = 0;
    };
    if (pszName.empty() || pszExchangeName.empty()) return 0;
    cch = CchSnprintf(std::span{szFile, sizeof(szFile)}, "%s%s.library", pszDirectory, szDirSep);
    if (cch <= 0 || static_cast<std::size_t>(cch) >= sizeof(szFile)) return 0;
    pf = PfOpenNativeFile(szFile, NATIVEFILEMODE::read);
    if (!pf) return 0;
    fRead = CNativeScan(pf, "%d\n", &iVersion) == 1 && (cchLine = CchGetNativeLine(std::span{szLine}, pf)).has_value();
    if (fRead) {
        trimLine(*cchLine);
        cchText = CchSnprintf(pszName, "%s", szLine);
        fRead = cchText > 0 && static_cast<std::size_t>(cchText) < pszName.size() &&
                CNativeScan(pf, "%d\n%lld\n", &iplr, &lPlayed) == 2;
    }
    if (fRead && iVersion == 2 && (cchLine = CchGetNativeLine(std::span{szLine}, pf)).has_value()) {
        trimLine(*cchLine);
        cchText = CchSnprintf(pszExchangeName, "%s", szLine);
        fRead = cchText > 0 && static_cast<std::size_t>(cchText) < pszExchangeName.size();
    } else if (fRead && iVersion == 1) {
        cchText = CchSnprintf(pszExchangeName, "%s",
                              std::string_view{pszName.data(), static_cast<std::size_t>(cchText)});
        fRead = cchText > 0 && static_cast<std::size_t>(cchText) < pszExchangeName.size();
    } else fRead = 0;
    ICloseNativeFile(pf);
    return fRead && (iVersion == 1 || iVersion == 2) && !pszName.empty() && pszName[0] &&
           iplr >= -1 && iplr < 16 && lPlayed >= 0 && !pszExchangeName.empty() && pszExchangeName[0];
}

static bool RemoveImportChild(std::string_view pszRoot, std::string_view pszFile) {
    char szFile[512];
    const int cch = CchSnprintf(std::span{szFile, sizeof(szFile)}, "%s%s%s", pszRoot, szDirSep, pszFile);
    if (cch <= 0 || static_cast<std::size_t>(cch) >= sizeof(szFile)) return false;
    RemoveNativePath(szFile);
    return true;
}

bool RemoveImportFile(std::string_view pszRoot, std::string_view pszFile) {
    char szFile[512];
    const int cch = CchSnprintf(std::span{szFile, sizeof(szFile)}, "%s%s%s", pszRoot, szDirSep, pszFile);
    if (cch <= 0 || static_cast<std::size_t>(cch) >= sizeof(szFile)) return false;
    if (FNativeDirectoryExists(szFile)) {
        FNativeEnumerateDirectory(szFile, [&](std::string_view pszEntry) { return RemoveImportChild(szFile, pszEntry); });
        RemoveNativePath(szFile);
    } else RemoveNativePath(szFile);
    return true;
}

bool RemoveImportTreeEntry(std::string_view pszRoot, std::string_view pszFile) {
    std::optional<NATIVEPATHINFO> npiPath;
    char szPath[512];

    const int cchPath = CchSnprintf(std::span{szPath, sizeof(szPath)}, "%s%s%s", pszRoot, szDirSep, pszFile);
    if (cchPath <= 0 || static_cast<std::size_t>(cchPath) >= sizeof(szPath) ||
        !(npiPath = FNativePathInfo(szPath))) return false;
    if (npiPath->fDirectory && !npiPath->fLink) {
        if (!FNativeEnumerateDirectory(szPath, [&](std::string_view pszEntry) { return RemoveImportTreeEntry(szPath, pszEntry); })) return false;
    }
    return RemoveNativePath(szPath) == 0;
}

struct LIBRARYGAMEREMOVE {
    std::string_view pszDirectory;
    std::int16_t fFailed;
};

static bool RemoveLibraryGameEntry(LIBRARYGAMEREMOVE *plgr, std::string_view pszName) {
    std::optional<NATIVEPATHINFO> npiPath;
    char szPath[512];

    int cch = CchSnprintf(std::span{szPath, sizeof(szPath)}, "%s%s%s", plgr->pszDirectory, szDirSep, pszName);
    if (cch <= 0 || static_cast<std::size_t>(cch) >= sizeof(szPath) || !(npiPath = FNativePathInfo(szPath))) {
        plgr->fFailed = 1;
        return false;
    }
    /* A link belongs to this tree; its target does not. */
    if (npiPath->fDirectory && !npiPath->fLink) {
        if (!RemoveLibraryGameTree(szPath)) {
            plgr->fFailed = 1;
            return false;
        }
        return true;
    }
    if ((npiPath->fDirectory || npiPath->fLink ? RemoveNativePath(szPath) : RemoveNativeFile(szPath)) != 0) {
        plgr->fFailed = 1;
        return false;
    }
    return true;
}

std::int16_t RemoveLibraryGameTree(std::string_view pszDirectory) {
    std::optional<NATIVEPATHINFO> npiPath;
    LIBRARYGAMEREMOVE lgr;

    if (!(npiPath = FNativePathInfo(pszDirectory))) return 0;
    if (npiPath->fDirectory && !npiPath->fLink) {
        lgr.pszDirectory = pszDirectory;
        lgr.fFailed = 0;
        if (!FNativeEnumerateDirectory(pszDirectory, [&](std::string_view pszName) { return RemoveLibraryGameEntry(&lgr, pszName); }) || lgr.fFailed) return 0;
    }
    return RemoveNativePath(pszDirectory) == 0;
}
