#include "acutest.h"
#include "appstate.h"
#ifdef STARS_UI_SDL
#include "uistate.h"
#endif
#include "callbackcontext.h"
#include "stars_test.h"

#include <algorithm>
#include <array>

static void test_FGenerateTurn_long_convoy_follow(void) {
#ifdef STARS_UI_SDL
    APPSESSION &app = ui::app;
#else
    APPSESSION &app = host::app;
#endif
    COMPATCALLBACKCONTEXTSCOPE callbackContext(&app);
    constexpr int cflConvoy = 12;
    constexpr int cflCycle = 2;
    std::array<std::int16_t, cflConvoy + cflCycle> rgid;
    char szDir[cbTestPath];
    std::int16_t ish;

    TEST_ASSERT(FStarsTestInit(app));
    for (const bool fLeaderFirst : {true, false}) {
        TEST_ASSERT(FStarsTestDir(fLeaderFirst ? "convoy-leader-first" : "convoy-leader-last", szDir, sizeof(szDir)));
        TEST_ASSERT(FStarsTestNewGame(app, szDir, 12345, nullptr, 0));
        TEST_ASSERT(FStarsTestLoadHost(app));
        const PLANET *lppl = LpplStarsTestHomeworld(app, 0);
        TEST_ASSERT(lppl);
        const POINT16 ptHome = app.state.rgptPlan[lppl->id];
        const POINT16 ptStart{static_cast<std::int16_t>(ptHome.x + 15), static_cast<std::int16_t>(ptHome.y + 10)};
        const POINT16 ptFinish{static_cast<std::int16_t>(ptStart.x + 8), ptStart.y};
        for (ish = 0; ish < 16 && app.state.rglpshdef[0][ish].fFree; ++ish) {
        }
        TEST_ASSERT(ish < 16);
        for (std::int16_t &id : rgid) {
            FLEET *lpfl = LpflStarsTestAddFleet(app, 0, idPlanetDeepSpace, ish, 1);
            TEST_ASSERT(lpfl);
            id = lpfl->id;
            lpfl->pt = ptStart;
            lpfl->rgwtMin[4] = LGetFleetStat(app, lpfl, 1);
            ORDER &ord = lpfl->lpplord->rgord()[0];
            ord = {};
            ord.pt = ptStart;
            ord.grobj = grobjOther;
            ord.fValidTask = 1;
        }
        if (fLeaderFirst)
            std::reverse(rgid.begin(), rgid.begin() + cflConvoy);
        for (int ifl = 0; ifl != static_cast<int>(rgid.size()); ++ifl) {
            FLEET *lpfl = LpflFromId(app, rgid[ifl]);
            TEST_ASSERT(lpfl);
            if (ifl == cflConvoy - 1) {
                ORDER &ord = lpfl->lpplord->rgord()[1];
                ord = {};
                ord.pt = ptFinish;
                ord.grobj = grobjOther;
                ord.iWarp = 4;
                ord.fValidTask = 1;
                lpfl->cord = lpfl->lpplord->iordMac = 2;
            } else {
                ORDER &ord = lpfl->lpplord->rgord()[0];
                ord.grobj = grobjFleet;
                ord.id = rgid[ifl + 1 == static_cast<int>(rgid.size()) ? cflConvoy : ifl + 1];
            }
        }
        TEST_ASSERT(FStarsTestSaveHost(app));
        TEST_ASSERT(FStarsTestGenerate(app));
        for (const bool fPrivate : {false, true}) {
            TEST_ASSERT(fPrivate ? FStarsTestLoadPlayer(app, 0) : FStarsTestLoadHost(app));
            TEST_CHECK(app.state.game.turn == 1);
            for (int ifl = 0; ifl != static_cast<int>(rgid.size()); ++ifl) {
                const FLEET *lpfl = LpflFromId(app, rgid[ifl]);
                TEST_ASSERT(lpfl);
                const POINT16 ptExpected = ifl < cflConvoy ? ptFinish : ptStart;
                TEST_CHECK_(lpfl->pt.x == ptExpected.x && lpfl->pt.y == ptExpected.y,
                            "%s file, leader ID %d, fleet ID %d at (%d, %d), expected (%d, %d)",
                            fPrivate ? "player" : "host", rgid[cflConvoy - 1], lpfl->id,
                            lpfl->pt.x, lpfl->pt.y, ptExpected.x, ptExpected.y);
            }
        }
        DestroyCurGame(app);
    }
}

TEST_LIST = {{"turn generation resolves long convoy follow chains", test_FGenerateTurn_long_convoy_follow}, {nullptr, nullptr}};
