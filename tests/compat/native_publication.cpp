#include <algorithm>
#include <array>
#include <climits>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <functional>
#include <memory>
#include <span>
#include <string_view>
#include <type_traits>
#include <variant>
#include <vector>
#include <cerrno>
#include <cstdio>
#include <cstring>
#include <optional>
#include <string>
#include <thread>
import stars.filesystem;
import stars.native;

static const NATIVEPUBLISHIO ioNative;
static int                   cRemove, cRename, fReplaceObserved, fSyncObserved, fThrow;
struct PUBLICATIONFAILURE {};
static int IRemove(std::string_view szPath, bool fDirectory) {
    if (fDirectory || szPath != "file")
        return -29;
    cRemove++;
    return 17;
}
static int IRename(std::string_view szOldPath, std::string_view szNewPath, bool fReplace, bool fSync) {
    if (szOldPath != "old" || szNewPath != "new")
        return -29;
    cRename++;
    fReplaceObserved = fReplace;
    fSyncObserved = fSync;
    if (fThrow) {
        NATIVEPUBLISHIOSCOPE nested(ioNative);
        throw PUBLICATIONFAILURE{};
    }
    return 19;
}
static int FWrite(const char *psz, const char *pszText) {
    NATIVEFILE *pf = PfNativeOpen(psz, NATIVEFILEMODE::writeTruncate);
    int         fWritten;
    if (!pf)
        return 0;
    fWritten = CWriteNative(std::span{pszText, std::strlen(pszText)}, pf) == std::strlen(pszText);
    return ICloseNativeFile(pf) == 0 && fWritten;
}
#define CHECK(f)                                                                                                                                               \
    do {                                                                                                                                                       \
        if (!(f)) {                                                                                                                                            \
            std::fprintf(stderr, "publication line %d: %s\n", __LINE__, #f);                                                                                   \
            return 1;                                                                                                                                          \
        }                                                                                                                                                      \
    } while (0)
int main() {
    char            szOld[8192], szNew[8192], rgb[8] = {};
    std::optional<std::string> szDirectory;
    NATIVEFILE     *pf;
    NATIVEPUBLISHIO io;
    bool            fCaught = false, fThreadDefault = false;
    io.pfnRemove = IRemove;
    io.pfnRename = IRename;
    CHECK(NativePublishIO().pfnRename == IRenameNativePath);
    {
        NATIVEPUBLISHIOSCOPE outer(io);
        io.pfnRename = IRenameNativePath;
        CHECK(NativePublishIO().pfnRename == IRename);
        CHECK(RemoveNativeFile("file") == 17 && cRemove == 1);
        CHECK(ReplaceNativeFile("old", "new") == 19 && cRename == 1 && fReplaceObserved && !fSyncObserved);
        CHECK(RenameNativeFile("old", "new") == 19 && cRename == 2 && !fReplaceObserved && !fSyncObserved);
        {
            NATIVEPUBLISHIOSCOPE nested(ioNative);
            CHECK(NativePublishIO().pfnRename == IRenameNativePath);
        }
        CHECK(NativePublishIO().pfnRename == IRename);
        fThrow = 1;
        try {
            ReplaceNativeFile("old", "new");
        } catch (const PUBLICATIONFAILURE &) {
            fCaught = true;
        }
        fThrow = 0;
        CHECK(fCaught && NativePublishIO().pfnRename == IRename);
        CHECK(RenameNativeFile("old", "new") == 19 && cRename == 4);
        std::thread worker([&] { fThreadDefault = NativePublishIO().pfnRename == IRenameNativePath; });
        worker.join();
        CHECK(fThreadDefault);
    }
    CHECK(NativePublishIO().pfnRemove == IRemoveNativePath && NativePublishIO().pfnRename == IRenameNativePath);
    CHECK((szDirectory = SzFilesystemTempDir()));
    CHECK(std::snprintf(szOld, sizeof(szOld), "%s/café-Ω", szDirectory->c_str()) > 0);
    CHECK(std::snprintf(szNew, sizeof(szNew), "%s/target", szDirectory->c_str()) > 0);
    CHECK(FWrite(szOld, "first") && RenameNativeFile(szOld, szNew) == 0);
    CHECK(FWrite(szOld, "new") && FWrite(szNew, "old"));
    CHECK(ReplaceNativeFile(szOld, szNew) == 0);
    pf = PfNativeOpen(szNew, NATIVEFILEMODE::read);
    CHECK(pf && CbReadNativeFile(pf, std::as_writable_bytes(std::span{rgb}).first(static_cast<std::size_t>(sizeof(rgb)))) == 3 && !std::memcmp(rgb, "new", 3));
    CHECK(ICloseNativeFile(pf) == 0 && RemoveNativeFile(szNew) == 0);
    CHECK(FFilesystemRemove(*szDirectory));
    std::puts("Publication effects: exact flags/results, snapshots, nesting, failure/retry, thread isolation and real UTF-8 filesystem delegation passed");
    return 0;
}
