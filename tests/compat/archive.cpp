#include <cstdint>
import stars.archive;
#include <cstdio>
#include <string_view>

#if defined(STARS_UI_SDL) || __has_include("common.h") || __has_include("win.h")
#error Archive consumers must not inherit game or desktop headers
#endif

int main(int argc, char **argv) {
    std::int16_t iResult;
    if (argc != 4) return 64;
    if (std::string_view(argv[1]) == "zip")
        iResult = FZipLibraryDirectory(argv[2], argv[3]);
    else if (std::string_view(argv[1]) == "unzip")
        iResult = FUnzipLibraryArchive(argv[2], argv[3]);
    else
        return 64;
    std::printf("%d\n", iResult);
    return 0;
}
