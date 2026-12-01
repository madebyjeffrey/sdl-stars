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
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <functional>
#include <limits>
#include <memory>
#include <mutex>
#include <new>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <variant>
#include <vector>
// stars_scenario builds small games to open in Stars! by hand, for checks
// the unit tests can't make, such as a popup menu waiting for a click.
//
//   stars_scenario.exe                  list the scenarios
//   stars_scenario.exe <name> <dir>     build one into <dir> (game.xy, .hst, .mN)
//
// Run it from the build's tests directory (it needs data\humanoid.r1); the
// Makefile's scenario target does this. A Unix path for <dir> is taken as
// Wine's Z: drive. Add a scenario by writing a builder below and listing it
// in rgscen: start from FStarsTestNewGame, change the loaded host game with
// the stars_test.h helpers, and finish with FStarsTestSaveGame.

#include "stars_test.h"
import stars.core;
#ifdef STARS_UI_SDL
import stars.ui;
#endif
import stars.errors;

typedef struct {
    const char *pszName;
    const char *pszDesc;
    int16_t (*pfnBuild)(APPSESSION &, const char *szDir);
} SCENARIO;

// IshFirstDesign returns iPlr's first ship design, or -1.
static int16_t IshFirstDesign(APPSESSION &app, int16_t iPlr) {
    int16_t ish;

    for (ish = 0; ish < 16 && app.state.rglpshdef[iPlr][ish].fFree; ish++) {
    }
    return ish < 16 ? ish : -1;
}

static int16_t FBuildNewGame(APPSESSION &app, const char *szDir) {
    return FStarsTestNewGame(app, szDir, 12345, NULL, 0) && FStarsTestLoadHost(app) && FStarsTestSaveGame(app);
}

// 150 one-ship fleets orbit the homeworld. Right-click the homeworld in the
// scanner: the popup lists the planet and all 150 fleets, and choosing one
// past the hundredth selects it. Select a fleet and right-click its first
// waypoint's target in the fleet orders: the other 149 are listed.
static int16_t FBuildPopupOverload(APPSESSION &app, const char *szDir) {
    PLANET *lppl;
    int16_t ish;
    int16_t i;

    if (!FStarsTestNewGame(app, szDir, 12345, NULL, 0) || !FStarsTestLoadHost(app))
        return 0;
    lppl = LpplStarsTestHomeworld(app, 0);
    ish = IshFirstDesign(app, 0);
    if (lppl == NULL || ish < 0)
        return 0;
    for (i = 0; i < 150; i++) {
        LpflStarsTestAddFleet(app, 0, lppl->id, ish, 1);
    }
    return FStarsTestSaveGame(app);
}

static const SCENARIO rgscen[] = {
    {"new-game", "a new one-player tiny universe, unchanged", FBuildNewGame},
    {"popup-overload", "150 fleets at the homeworld, for the target popups", FBuildPopupOverload},
};

int main(int argc, char **argv) {
#ifdef STARS_UI_SDL
    APPSESSION &app = ui::app;
#else
    APPSESSION &app = host::app;
#endif
    COMPATCALLBACKCONTEXTSCOPE callbackContext(&app);

    char    szDir[cbTestPath];
    char   *pch;
    size_t  i;
    int16_t iscen;

    if (argc != 3) {
        printf("usage: stars_scenario <name> <dir>\n\nScenarios:\n");
        for (i = 0; i < sizeof(rgscen) / sizeof(rgscen[0]); i++) {
            printf("  %-16s %s\n", rgscen[i].pszName, rgscen[i].pszDesc);
        }
        return argc == 1 ? 0 : 2;
    }
    for (iscen = 0; iscen < (int16_t)(sizeof(rgscen) / sizeof(rgscen[0])) && strcmp(argv[1], rgscen[iscen].pszName) != 0; iscen++) {
    }
    if (iscen == (int16_t)(sizeof(rgscen) / sizeof(rgscen[0]))) {
        fprintf(stderr, "unknown scenario %s\n", argv[1]);
        return 2;
    }
    // Wine maps the Unix root to Z:.
    snprintf(szDir, sizeof(szDir), "%s%s", argv[2][0] == '/' ? "Z:" : "", argv[2]);
    for (pch = szDir; *pch != 0; pch++) {
        if (*pch == '/')
            *pch = '\\';
    }
    CreateNativeDir(szDir);
    if (!FStarsTestInit(app) || !rgscen[iscen].pfnBuild(app, szDir)) {
        fprintf(stderr, "%s failed%s%s\n", argv[1], cStarsTestAlert ? ": " : "", cStarsTestAlert ? szStarsTestAlert : "");
        return 1;
    }
    DestroyCurGame(app);
    printf("%s: %s\\game.xy, game.hst and game.m1\n", argv[1], szDir);
    return 0;
}
