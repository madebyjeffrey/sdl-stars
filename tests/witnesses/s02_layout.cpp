#include <algorithm>
#include <array>
#include <bit>
#include <cassert>
#include <cctype>
#include <cerrno>
#include <climits>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <ctime>
#include <functional>
#include <limits>
#include <memory>
#include <mutex>
#include <new>
#include <optional>
#include <span>
#include <string>
#include <type_traits>
#include <variant>
#include <vector>
#include <cstdio>
import stars.core;
#ifdef STARS_UI_SDL
import stars.ui;
#endif
import stars.errors;
#include <cstring>
#include <string_view>
import stars.win32;
import stars.ui;
static const char *input;
static std::int16_t GetString(APPSESSION &, StringId, std::span<char> out) {
    return static_cast<std::int16_t>(CchCopyUtf8(out, "key"));
}
static DWORD ReadString(LPCSTR, LPCSTR, LPCSTR, LPSTR out, DWORD cap, LPCSTR) {
    size_t n = strlen(input);
    if (n >= cap)
        n = cap - 1;
    memcpy(out, input, n);
    out[n] = 0;
    return (DWORD)n;
}
static int checks;
#define CHECK(x)                                                                                                                                               \
    do {                                                                                                                                                       \
        checks++;                                                                                                                                              \
        if (!(x)) {                                                                                                                                            \
            fprintf(stderr, "witness %d failed: %s\n", checks, #x);                                                                                            \
            return 1;                                                                                                                                          \
        }                                                                                                                                                      \
    } while (0)

int main(void) {
#ifdef STARS_UI_SDL
    APPSESSION &app = ui::app;
#else
    APPSESSION &app = host::app;
#endif
    COMPATCALLBACKCONTEXTSCOPE callbackContext(&app);

    TILE                  tiles[3] = {};
    TILE                  original[3];
    WN                    wn = {};
    unsigned              i;
    static const char    *strings[] = {"", "nonnumeric", " ", "-0x10tail", "077", "0x", "4294967296", "+42x", "-1"};
    static const uint32_t expected[] = {7, 0, 0, 4294967280u, 77, 0, 0, 42, 4294967295u};
    for (i = 0; i < 3; i++) {
        tiles[i].yTop = (int16_t)(10 * (i + 1));
        tiles[i].id = i;
    }
    PROFILETEXTIO io;
    io.pfnReadString = ReadString;
    PROFILETEXTIOSCOPE profileScope(io);
    TEXTIO             text;
    text.pfnCchGetString = GetString;
    TEXTIOSCOPE textScope(text);
    memcpy(original, tiles, sizeof(tiles));
    ReadIniTileSettings(std::string_view{"?C?x"}.substr(1, 1), std::span{tiles});
    CHECK(tiles[0].id == 2 && tiles[1].id == 1 && tiles[2].id == 0);
    CHECK(tiles[0].fPopped && tiles[0].yTop == 30 && tiles[2].yTop == 10);
    memcpy(tiles, original, sizeof(tiles));
    ReadIniTileSettings("Cc", std::span{tiles});
    CHECK(tiles[0].id == 2 && tiles[0].fPopped && tiles[1].id == 1 && tiles[2].id == 0);
    memcpy(tiles, original, sizeof(tiles));
    ReadIniTileSettings("*?*b", std::span{tiles});
    CHECK(tiles[0].id == 1 && tiles[1].id == 0 && tiles[2].id == 2);
    CHECK(tiles[0].iCol == 1 && tiles[1].iCol == 1 && tiles[2].iCol == 1);
    memcpy(tiles, original, sizeof(tiles));
    tiles[2].iCol = 3;
    ReadIniTileSettings("*", std::span{tiles});
    CHECK(tiles[2].iCol == 3);
    input = "X";
    wn = GetIniWinRc(app, "Windows", "unused", idsMain);
    CHECK(wn.rc.left == -32768 && wn.rc.right == -32768 && wn.rc.top == 0 && wn.rc.bottom == 0);
    CHECK(wn.fMaximized && !wn.fMinimized && !wn.fInitalized);
    input = "R1-2-000000010002";
    wn = GetIniWinRc(app, "Windows", "unused", static_cast<StringId>(0));
    CHECK(wn.rc.left == -12 && wn.rc.top == 0 && wn.rc.right == 1 && wn.rc.bottom == 2);
    CHECK(wn.fInitalized && !wn.fMaximized && !wn.fMinimized);
    input = "M0000000010000001";
    wn = GetIniWinRc(app, "Windows", "unused", static_cast<StringId>(0));
    CHECK(wn.fMaximized && wn.fInitalized);
    input = "R0000000010000001x";
    wn = GetIniWinRc(app, "Windows", "unused", static_cast<StringId>(0));
    CHECK(!wn.fInitalized && !wn.fMaximized);
    for (i = 0; i < sizeof(expected) / sizeof(expected[0]); i++) {
        input = strings[i];
        CHECK(win32::GetPrivateProfileIntA("a", "b", 7, "unused") == expected[i]);
    }
    printf("S02 linked C witnesses: %d passed\n", checks);
    return 0;
}
