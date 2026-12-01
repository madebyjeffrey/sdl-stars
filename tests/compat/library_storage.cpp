#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <type_traits>
#include <variant>
import stars.library_storage;
import stars.filesystem;
#include <cassert>
#include <cerrno>
#include <cstdio>
#include <string_view>

#if defined(STARS_UI_SDL) || __has_include("common.h") || __has_include("win.h")
#error Library storage consumers must not inherit game or desktop headers
#endif

static int IRemoveStoragePath(std::string_view pszPath, bool fDirectory) {
    if (pszPath.ends_with("blocked")) { errno = EACCES; return -1; }
    return IRemoveNativePath(pszPath, fDirectory);
}

static std::size_t CbWriteShort(std::span<const std::byte> rgb, NATIVEFILE *pf) {
    return CbWriteNativeStream(rgb.first(rgb.size() / 2), pf);
}

static int ICloseFailed(NATIVEFILE *pf) {
    ICloseNativeFile(pf);
    errno = EIO;
    return EOF;
}

int main(int argc, char **argv) {
    char szName[256], szExchange[256];
    int iplr = -1;
    long long lPlayed = 0;
    std::int16_t fRead;
    NATIVEPUBLISHIO io;
    if (argc != 3) return 64;
    io.pfnRemove = IRemoveStoragePath;
    NATIVEPUBLISHIOSCOPE publishScope(io);
    if (std::string_view{argv[1]} == "write") {
        std::printf("%d\n", FWriteLibraryMetadataValues(argv[2], "Caf\xc3\xa9", 15, 1234567890LL, "Original"));
    } else if (std::string_view{argv[1]} == "read") {
        fRead = FReadLibraryMetadata(argv[2], szName, iplr, lPlayed, szExchange);
        std::printf("%d\n", fRead);
        if (fRead) std::printf("%s\n%d\n%lld\n%s\n", szName, iplr, lPlayed, szExchange);
    } else if (std::string_view{argv[1]} == "small") {
        assert(!FReadLibraryMetadata(argv[2], std::span{szName, 1}, iplr, lPlayed, szExchange));
        assert(!FReadLibraryMetadata(argv[2], szName, iplr, lPlayed, std::span{szExchange, 1}));
        assert(!FReadLibraryMetadata(argv[2], {}, iplr, lPlayed, szExchange));
        assert(!FReadLibraryMetadata(argv[2], szName, iplr, lPlayed, {}));
    } else if (std::string_view{argv[1]} == "exact") {
        assert(FReadLibraryMetadata(argv[2], std::span{szName, 6}, iplr, lPlayed, std::span{szExchange, 9}));
        assert(std::string_view{szName} == "Caf\xc3\xa9" && std::string_view{szExchange} == "Original");
        assert(!FReadLibraryMetadata(argv[2], std::span{szName, 5}, iplr, lPlayed, szExchange));
        assert(!FReadLibraryMetadata(argv[2], szName, iplr, lPlayed, std::span{szExchange, 8}));
    } else if (std::string_view{argv[1]} == "copy") {
        assert(FCopyNativeFile("source", "target"));
        assert(!FCopyNativeFile("missing", "target"));
    } else if (std::string_view{argv[1]} == "copy-blocked") {
        assert(!FCopyNativeFile("source", "target"));
    } else if (std::string_view{argv[1]} == "copy-faults") {
        LIBRARYFILEIO ioShort, ioClose;
        ioShort.pfnWrite = CbWriteShort;
        ioClose.pfnClose = ICloseFailed;
        assert(LibraryFileIO().pfnWrite == CbWriteNativeStream);
        {
            LIBRARYFILEIOSCOPE shortScope(ioShort);
            assert(!FCopyNativeFile("source", "target"));
            assert(!FNativePathInfo("target"));
            {
                LIBRARYFILEIOSCOPE closeScope(ioClose);
                assert(LibraryFileIO().pfnWrite == CbWriteNativeStream);
                assert(!FCopyNativeFile("source", "target"));
                assert(!FNativePathInfo("target"));
            }
            assert(LibraryFileIO().pfnWrite == CbWriteShort);
        }
        assert(LibraryFileIO().pfnWrite == CbWriteNativeStream);
        assert(LibraryFileIO().pfnClose == ICloseNativeFile);
        assert(FCopyNativeFile("source", "target"));
    } else if (std::string_view{argv[1]} == "remove-tree") {
        std::printf("%d\n", RemoveLibraryGameTree(argv[2]));
    } else if (std::string_view{argv[1]} == "cleanup-shallow") {
        std::printf("%d\n", RemoveImportFile(argv[2], "entry"));
    } else if (std::string_view{argv[1]} == "cleanup-recursive") {
        std::printf("%d\n", RemoveImportTreeEntry(argv[2], "entry"));
    } else return 64;
    return 0;
}
