#include <algorithm>
#include <array>
#include <bit>
#include <cassert>
#include <cerrno>
#include <climits>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <memory>
#include <new>
#include <optional>
#include <span>
#include <string>
#include <type_traits>
#include <variant>
#include <vector>
import stars.file_inspection;
#include <cstdio>
#include <string_view>

#if defined(STARS_UI_SDL) || __has_include("win.h")
#error File inspection must not inherit desktop headers
#endif

int main(int argc, char **argv) {
    DtFileType dt;
    int iplr;
    LIBRARYFILEINSPECTRESULT result;
    LIBRARYFILEINSPECTREQUEST request;
    if (argc != 4) return 64;
    if (std::string_view{argv[2]} == "hdr" || std::string_view{argv[2]} == "bof") {
        NATIVEFILE *pf = PfOpenNativeFile(argv[1], NATIVEFILEMODE::read);
        bool fRead;
        std::optional<std::int64_t> ib;
        if (!pf) return 65;
        fRead = std::string_view{argv[2]} == "hdr" ? FReadLibraryHdr(pf).has_value() : FReadLibraryBof(pf).has_value();
        ib = LNativePosition(pf);
        if (ICloseNativeFile(pf) != 0 || !ib) return 66;
        std::printf("%d %lld\n", fRead, static_cast<long long>(*ib));
        return 0;
    }
    if (std::string_view{argv[2]} == "xy") { dt = dtXY; iplr = iplrNone; }
    else if (std::string_view{argv[2]} == "hst") { dt = dtHost; iplr = iplrNone; }
    else if (std::string_view{argv[2]} == "m1") { dt = dtTurn; iplr = 0; }
    else if (std::string_view{argv[2]} == "m2") { dt = dtTurn; iplr = 1; }
    else if (std::string_view{argv[2]} == "x1") { dt = dtLog; iplr = 0; }
    else if (std::string_view{argv[2]} == "h1") { dt = dtHist; iplr = 0; }
    else return 64;
    request.fTurn = std::string_view{argv[3]}.find('t') != std::string_view::npos;
    request.fGeneration = std::string_view{argv[3]}.find('g') != std::string_view::npos;
    result = FInspectImportFile(argv[1], dt, iplr, request);
    if (!result.fComplete) { std::puts("0"); return 0; }
    std::printf("1 %d %d %d %d\n", result.info.lidGame,
                result.info.turn ? static_cast<int>(*result.info.turn) : -1,
                result.info.wGen ? static_cast<int>(*result.info.wGen) : -1,
                result.info.fMulti);
    return 0;
}
