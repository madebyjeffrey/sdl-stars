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
#include "acutest.h"
import stars.core;
#ifdef STARS_UI_SDL
import stars.ui;
#endif
import stars.errors;

#include "stars_test.h"

constexpr auto iplrCyber = 1;
static void test_cyber_packet_respects_diplomacy(void) {
#ifdef STARS_UI_SDL
    APPSESSION &app = ui::app;
#else
    APPSESSION &app = host::app;
#endif
    char szDir[cbTestPath];
    const char *rgszAi[] = {"#5 4"};

    COMPATCALLBACKCONTEXTSCOPE callbackContext(&app);
    TEST_ASSERT(FStarsTestInit(app));
    TEST_ASSERT(FStarsTestDir("cyber_packet_diplomacy", szDir, sizeof(szDir)));
    TEST_ASSERT(FStarsTestNewGame(app, szDir, 2089, rgszAi, 1));
    TEST_ASSERT(FStarsTestLoadHost(app));
    auto *source = LpplStarsTestHomeworld(app, iplrCyber);
    auto *target = LpplStarsTestHomeworld(app, 0);
    TEST_ASSERT(source && target);
    app.state.idPlayer = iplrCyber;
    app.state.rgptPlan[target->id] = app.state.rgptPlan[source->id];
    ++app.state.rgptPlan[target->id].x;
    target->fStarbase = false;
    target->uPopGuess = 10;
    target->uDefGuess = 0;
    app.state.vlpbAiData = LpAlloc<std::uint8_t>(app, 8192, htMisc);
    TEST_ASSERT(app.state.vlpbAiData);
    std::fill_n(app.state.vlpbAiData, 8192, 0);
    MivFromLp(app, app.state.vlpbAiData + 4 * app.state.game.cPlanMax + 2).SetValue(12000);

    const struct { std::int8_t mdSrc; std::int8_t mdDst; bool fEligible; const char *psz; } rgCases[] = {
        {2, 0, true, "enemy colony qualifies"},
        {0, 1, true, "incoming Friend declaration leaves a neutral colony eligible"},
        {1, 2, false, "sender's Friend declaration excludes the colony"},
        {1, 1, false, "mutual Friend colony is excluded"},
    };
    for (const auto &cs : rgCases) {
        app.state.rgplr[iplrCyber].rgmdRelation[0] = cs.mdSrc;
        app.state.rgplr[0].rgmdRelation[iplrCyber] = cs.mdDst;
        TEST_CHECK_(bool(FEnumPktAttack(app, source, target)) == cs.fEligible, "%s", cs.psz);
    }
    FreeLp(app, app.state.vlpbAiData, htMisc);
    app.state.vlpbAiData = nullptr;
}

TEST_LIST = {{"Cybertron excludes friendly colonies from offensive packet targets", test_cyber_packet_respects_diplomacy}, {NULL, NULL}};
