#include <SDL3/SDL.h>
#include <algorithm>
#include <array>
#include <cerrno>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>
/* Native Windows files must preserve the wrapper's UTF-8 and POSIX contracts. */
import stars.win32;
#include <io.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define CHECK(f) do { if (!(f)) { fprintf(stderr, "line %d: %s\n", __LINE__, #f); return 1; } } while (0)
int FTestSparseFile(const char *pszPath);

int main(void) {
    const char *pszDir = "platform-\xc3\xa9-\xce\xa9";
    char szPath[win32::files::cchPathBuffer], szOther[win32::files::cchPathBuffer], szCwd[win32::files::cchPathBuffer], sz[32];
    const char rgb[] = {'A', '\r', '\n', 0x1a, 'Z'};
    char rgbRead[sizeof(rgb)];
    HFILE hf, hfOther;
    OFSTRUCT of;
    DWORD dwHigh;
    NATIVEDIROWNER lpdir{nullptr, ICloseNativeDir};
    std::optional<std::string> szEntry;
    BOOL fFound = 0;

    CHECK(ICreateNativeDirectory(pszDir, 0700) == 0 || errno == EEXIST);
    CHECK(CchNativeCwd(std::span{szCwd}));
    CHECK(snprintf(szPath, sizeof(szPath), "%s/%s/\xe6\x9d\xb1\xe4\xba\xac.bin", szCwd, pszDir) < (int)sizeof(szPath));
    CHECK(snprintf(szOther, sizeof(szOther), "%s/%s/other.bin", szCwd, pszDir) < (int)sizeof(szOther));
    hf = win32::OpenFile(szPath, &of, win32::OF_CREATE | win32::OF_SHARE_EXCLUSIVE);
    CHECK(hf != win32::HFILE_ERROR && win32::_lwrite(hf, rgb, sizeof(rgb)) == sizeof(rgb));
    hfOther = win32::OpenFile(szOther, &of, win32::OF_CREATE | win32::OF_SHARE_EXCLUSIVE);
    CHECK(hfOther != win32::HFILE_ERROR && win32::_lclose(hfOther) == 0);
    CHECK(win32::OpenFile(szPath, &of, win32::OF_READ | win32::OF_SHARE_DENY_NONE) == win32::HFILE_ERROR && of.nErrCode == win32::ERROR_SHARING_VIOLATION);
    CHECK(win32::_llseek(hf, 0, SEEK_SET) == 0 && win32::_lread(hf, rgbRead, sizeof(rgbRead)) == sizeof(rgbRead));
    CHECK(memcmp(rgb, rgbRead, sizeof(rgb)) == 0 && win32::_lclose(hf) == 0);
    CHECK(IRenameNativePath(szPath, szOther, true, true) == 0 && IAccessNativePath(szPath, 0) != 0);
    const auto szReal = SzCanonicalNativePath(szOther);
    CHECK(szReal && *szReal == szOther);
    const auto szUri = SzCompatFileUri(szOther);
    CHECK(szUri && szUri->starts_with("file:///") && szUri->find("%C3%A9-%CE%A9") != std::string::npos);
    lpdir = PdirNativeOpen(pszDir); CHECK(lpdir);
    while ((szEntry = SzNativeReadDir(lpdir.get()))) if (*szEntry == "other.bin") fFound = 1;
    lpdir.reset(); CHECK(fFound);

    // Sparse sizing tests 64-bit metadata without writing gigabytes of data.
    CHECK(FTestSparseFile(szOther));
    hf = win32::OpenFile(szOther, &of, win32::OF_READ | win32::OF_SHARE_DENY_NONE); CHECK(hf != win32::HFILE_ERROR);
    CHECK(win32::GetFileSize((HANDLE)(INT_PTR)hf, &dwHigh) == 7 && dwHigh == 1 && win32::_lclose(hf) == 0);
    CHECK(IUnlinkNativePath(szOther) == 0);
    CHECK(SDL_setenv_unsafe("STARS_SETTINGS_DIR", pszDir, 1) == 0);
    CHECK(win32::WritePrivateProfileStringA("Probe", "Value", "first", "Stars.ini"));
    CHECK(win32::WritePrivateProfileStringA("Probe", "Value", "second", "Stars.ini"));
    CHECK(win32::GetPrivateProfileStringA("Probe", "Value", "", sz, sizeof(sz), "Stars.ini") == 6 && strcmp(sz, "second") == 0);
    puts("Windows UTF-8 paths, file identity, binary I/O, 64-bit sizes and settings replacement passed");
    return 0;
}
