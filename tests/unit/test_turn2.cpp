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

// AddDetonatingField adds iplr's detonating standard minefield of radius
// 100 ly centered on pt.
static void AddDetonatingField(APPSESSION &app, int16_t iplr, POINT16 pt) {
    THING *lpth;

    lpth = LpthNew(app, iplr, ithMinefield);
    lpth->pt().Set(pt);
    lpth->thm().SetCMines(10000);
    lpth->thm().SetIType(mineStandard);
    lpth->thm().SetFDetonate(1);
    lpth->thm().SetGrbitPlr(1 << iplr);
}

// AddScout adds one ship of player 0's first design at its homeworld and
// returns the fleet's id; *pish is the design.
static int16_t IdflAddScout(APPSESSION &app, int16_t *pish) {
    PLANET *lppl;
    FLEET  *lpfl;
    int16_t ish;

    lppl = LpplStarsTestHomeworld(app, 0);
    if (lppl == NULL)
        return -1;
    for (ish = 0; ish < 16 && app.state.rglpshdef[0][ish].fFree; ish++) {
    }
    if (ish == 16)
        return -1;
    lpfl = LpflStarsTestAddFleet(app, 0, lppl->id, ish, 1);
    lpfl->pt = app.state.rgptPlan[lppl->id];
    *pish = ish;
    return lpfl->id;
}

// A detonating minefield over a fleet crashed the native build:
// FTravelThroughMineFields read the travel distance through ThingDecay's
// NULL pointer, which Win16 read harmlessly from the start of its data
// segment.
static void test_ThingDecay_detonation_damages_fleet(void) {
#ifdef STARS_UI_SDL
    APPSESSION &app = ui::app;
#else
    APPSESSION &app = host::app;
#endif
    COMPATCALLBACKCONTEXTSCOPE callbackContext(&app);

    char        szDir[cbTestPath];
    const char *rgszAi[] = {"#1 4"};
    FLEET      *lpfl;
    int16_t     ish;
    int16_t     idfl;

    TEST_ASSERT(FStarsTestInit(app));
    TEST_ASSERT(FStarsTestDir("ThingDecay_detonation", szDir, sizeof(szDir)));
    TEST_ASSERT(FStarsTestNewGame(app, szDir, 12345, rgszAi, 1));
    TEST_ASSERT(FStarsTestLoadHost(app));
    idfl = IdflAddScout(app, &ish);
    TEST_ASSERT(idfl >= 0);
    lpfl = LpflFromId(app, idfl);
    AddDetonatingField(app, 1, lpfl->pt);

    ThingDecay(app);
    lpfl = LpflFromId(app, idfl);
    TEST_ASSERT(lpfl != NULL);
    TEST_CHECK_(lpfl->fDead || lpfl->rgdv[ish].dp != 0, "the detonating field did no damage");
}

// Exploding minefield dodge: a fleet is checked against one detonating field
// a turn. ThingDecay used up that check on a field the fleet is immune to
// (its owner's own field, for mine layers), so another player's field
// detonating over it did no damage.
static void test_ThingDecay_immune_field_keeps_check(void) {
#ifdef STARS_UI_SDL
    APPSESSION &app = ui::app;
#else
    APPSESSION &app = host::app;
#endif
    COMPATCALLBACKCONTEXTSCOPE callbackContext(&app);

    char        szDir[cbTestPath];
    const char *rgszAi[] = {"#1 4"};
    FLEET      *lpfl;
    int16_t     ish;
    int16_t     idfl;

    TEST_ASSERT(FStarsTestInit(app));
    TEST_ASSERT(FStarsTestDir("ThingDecay_immune_field", szDir, sizeof(szDir)));
    TEST_ASSERT(FStarsTestNewGame(app, szDir, 12345, rgszAi, 1));
    TEST_ASSERT(FStarsTestLoadHost(app));
    idfl = IdflAddScout(app, &ish);
    TEST_ASSERT(idfl >= 0);
    // A mine layer, immune to its owner's minefields. Player 0's field comes
    // first in lpThings.
    app.state.rglpshdef[0][ish].hul.ihuldef = ihuldefMiniMineLayer;
    lpfl = LpflFromId(app, idfl);
    AddDetonatingField(app, 0, lpfl->pt);
    AddDetonatingField(app, 1, lpfl->pt);

    ThingDecay(app);
    lpfl = LpflFromId(app, idfl);
    TEST_ASSERT(lpfl != NULL);
    TEST_CHECK_(lpfl->fDead || lpfl->rgdv[ish].dp != 0, "player 1's detonating field did no damage");
}

// LResourceScoreAfterLoading generates a turn in which two of player 0's
// cargo ships arrive at its homeworld, loading all the colonists they can
// there if fLoad, and returns the resources player 0's score shows.
static int32_t LResourceScoreAfterLoading(APPSESSION &app, const char *pszTest, int16_t fLoad, int32_t *pwtLoaded) {
    char    szDir[cbTestPath];
    PLANET *lppl;
    FLEET  *lpfl;
    ORDER  *lpord;
    int16_t ish;
    int16_t idfl;

    if (!FStarsTestInit(app) || !FStarsTestDir(pszTest, szDir, sizeof(szDir)) || !FStarsTestNewGame(app, szDir, 12345, NULL, 0) || !FStarsTestLoadHost(app))
        return -1;
    lppl = LpplStarsTestHomeworld(app, 0);
    for (ish = 0; ish < 16 && (app.state.rglpshdef[0][ish].fFree || WtMaxShdefStat(&app.state.rglpshdef[0][ish], 2) == 0); ish++) {
    }
    if (lppl == NULL || ish == 16)
        return -1;
    lpfl = LpflStarsTestAddFleet(app, 0, idPlanetDeepSpace, ish, 2);
    lpfl->pt.x = app.state.rgptPlan[lppl->id].x + 20;
    lpfl->pt.y = app.state.rgptPlan[lppl->id].y;
    lpfl->rgwtMin[4] = LGetFleetStat(app, lpfl, 1);
    lpord = lpfl->lpplord->rgord();
    lpord[0].pt = lpfl->pt;
    lpfl->cord = 2;
    lpfl->lpplord->iordMac = 2;
    memset(&lpord[1], 0, sizeof(ORDER));
    lpord[1].pt = app.state.rgptPlan[lppl->id];
    lpord[1].grobj = grobjPlanet;
    lpord[1].id = lppl->id;
    lpord[1].iWarp = 5;
    lpord[1].fValidTask = 1;
    lpord[1].grTask = fLoad ? grTaskXfer : grTaskNone;
    lpord[1].txp.rgia[3].SetIAction(iActionLoadAll);
    idfl = lpfl->id;
    if (!FStarsTestSaveHost(app) || !FStarsTestGenerate(app) || !FStarsTestLoadPlayer(app, 0))
        return -1;
    lpfl = LpflFromId(app, idfl);
    *pwtLoaded = lpfl ? lpfl->rgwtMin[3] : -1;
    return app.state.vlprgScoreX[0].score.cResources;
}

// False public scores: production uses the planets' populations, but the
// score was taken from them at the end of the turn, after waypoint 1
// orders. Loading colonists onto ships after production lowered the
// published resources, and unloading them at waypoint 0 next turn restored
// them before production.
static void test_UpdatePlayerScores_ignores_loading_after_production(void) {
#ifdef STARS_UI_SDL
    APPSESSION &app = ui::app;
#else
    APPSESSION &app = host::app;
#endif
    COMPATCALLBACKCONTEXTSCOPE callbackContext(&app);

    int32_t cResPlain;
    int32_t cResLoaded;
    int32_t wtLoaded;

    cResPlain = LResourceScoreAfterLoading(app, "UpdatePlayerScores_plain", 0, &wtLoaded);
    TEST_ASSERT(cResPlain > 0);
    TEST_ASSERT(wtLoaded == 0);
    cResLoaded = LResourceScoreAfterLoading(app, "UpdatePlayerScores_loaded", 1, &wtLoaded);
    TEST_ASSERT_(wtLoaded > 0, "the ships loaded no colonists");
    TEST_CHECK_(cResLoaded == cResPlain, "score shows %ld resources after loading %ld, %ld without", (long)cResLoaded, (long)wtLoaded, (long)cResPlain);
}

// Resolve a post-movement rendezvous with a real trader and a freighter fleet.
static void test_trader_encounters(void) {
#ifdef STARS_UI_SDL
    APPSESSION &app = ui::app;
#else
    APPSESSION &app = host::app;
#endif
    COMPATCALLBACKCONTEXTSCOPE callbackContext(&app);
    struct OFFER { GrbitTrader gift; int cargo, tech, expectedGain; bool visited; };
    constexpr OFFER offers[] = {
        {grbitTraderHull, 4999, 3, 0, false}, {grbitTraderHull, 5000, 3, 0, true},
        {grbitTraderHull, 5000, 3, 0, false}, {grbitTraderGenesis, 5000, 3, 0, false},
        {grbitTraderLifeboat, 5000, 3, 0, false}, {grbitTraderNone, 5000, 3, 6, false},
        {grbitTraderNone, 11000, 3, 10, false}, {grbitTraderNone, 5000, 10, 5, false},
        {grbitTraderNone, 5000, 12, 4, false}, {grbitTraderNone, 5000, 14, 3, false},
        {grbitTraderNone, 5000, 16, 2, false}, {grbitTraderNone, 5000, 18, 1, false}};
    char szDir[cbTestPath];
    constexpr POINT16 ptMeeting{1205, 1205};
    TEST_ASSERT(FStarsTestInit(app));
    TEST_ASSERT(FStarsTestDir("trader_encounters", szDir, sizeof(szDir)));
    TEST_ASSERT(FStarsTestNewGame(app, szDir, 12345, nullptr, 0));
    for (const auto &offer : offers) {
        TEST_CASE_("gift %x, payment %d, tech %d, visited %d", offer.gift, offer.cargo, offer.tech, offer.visited);
        TEST_ASSERT(FStarsTestLoadHost(app));
        int ish = 0;
        while (ish < 16 && (app.state.rglpshdef[0][ish].fFree || WtMaxShdefStat(&app.state.rglpshdef[0][ish], 2) == 0)) ++ish;
        TEST_ASSERT(ish < 16);
        const int capacity = WtMaxShdefStat(&app.state.rglpshdef[0][ish], 2);
        auto *fleet = LpflStarsTestAddFleet(app, 0, idPlanetDeepSpace, ish, (offer.cargo + capacity - 1) / capacity);
        const auto id = fleet->id;
        fleet->pt = ptMeeting;
        fleet->fHereAllTurn = 0;
        fleet->rgwtMin[0] = 1000;
        fleet->rgwtMin[1] = offer.cargo - 1000;
        auto *trader = LpthNew(app, 0, ithMysteryTrader);
        TEST_ASSERT(trader);
        trader->pt().Set(ptMeeting);
        trader->tht().SetGrbitTrader(offer.gift);
        trader->tht().SetGrbitPlr(offer.visited ? 1 : 0);
        auto &plr = app.state.rgplr[0];
        std::fill_n(plr.rgTech, 6, offer.tech);
        std::fill_n(plr.rgResSpent, 6, 0);
        const auto cFleet = app.state.cFleet;
        DoThingInteractions(app, 1);
        fleet = LpflFromId(app, id);
        TEST_ASSERT(fleet);
        const bool accepted = !offer.visited && offer.cargo >= 5000;
        TEST_CHECK(fleet->fDead == accepted);
        TEST_CHECK(bool(trader->tht().grbitPlr() & 1) == (accepted || offer.visited));
        int gain = 0;
        for (int level : plr.rgTech) {
            TEST_CHECK(level >= offer.tech && level <= 26);
            gain += level - offer.tech;
        }
        TEST_CHECK_(gain == offer.expectedGain, "gained %d levels, expected %d", gain, offer.expectedGain);
        if (offer.gift == grbitTraderHull || offer.gift == grbitTraderGenesis)
            TEST_CHECK(bool(plr.grbitTrader & offer.gift) == accepted);
        if (offer.gift == grbitTraderLifeboat) {
            TEST_ASSERT(app.state.cFleet == cFleet + 1);
            auto it = std::find_if(app.state.rglpfl, app.state.rglpfl + app.state.cFleet, [&](const FLEET *f) {
                return f && !f->fDead && f->pt.x == ptMeeting.x && f->pt.y == ptMeeting.y;
            });
            TEST_ASSERT(it != app.state.rglpfl + app.state.cFleet);
            TEST_CHECK((*it)->iPlayer == 0 && (*it)->rgwtMin[4] == LGetFleetStat(app, *it, 1));
        } else {
            TEST_CHECK(app.state.cFleet == cFleet);
        }
    }
}

static std::span<const std::int16_t> rgTraderRoll;

static std::int16_t RollTraderOffer(APPSESSION &, std::int16_t cMax) {
    TEST_CHECK(!rgTraderRoll.empty());
    if (rgTraderRoll.empty()) {
        return 0;
    }
    const auto iRoll = rgTraderRoll.front();
    rgTraderRoll = rgTraderRoll.subspan(1);
    TEST_CHECK(iRoll >= 0 && iRoll < cMax);
    return iRoll;
}

static void test_trader_offer_windows(void) {
#ifdef STARS_UI_SDL
    APPSESSION &app = ui::app;
#else
    APPSESSION &app = host::app;
#endif
    COMPATCALLBACKCONTEXTSCOPE callbackContext(&app);
    char szDir[cbTestPath];
    TEST_ASSERT(FStarsTestInit(app));
    TEST_ASSERT(FStarsTestDir("trader-offer-windows", szDir, sizeof(szDir)));
    TEST_ASSERT(FStarsTestNewGame(app, szDir, 12345, nullptr, 0));

    struct OFFER {
        std::int16_t turn;
        GrbitTrader grbit;
        bool fReroll;
        bool fAllowed;
    };
    constexpr OFFER rgOffer[] = {
        {118, grbitTraderBeam, true, false}, {118, grbitTraderBeam, true, true}, {120, grbitTraderBeam, false, true},
        {148, grbitTraderGenesis, true, false}, {150, grbitTraderGenesis, false, true},
        {178, grbitTraderJumpgate, true, false}, {180, grbitTraderJumpgate, false, true},
        {250, grbitTraderJumpgate, false, true},
    };
    for (const auto &offer : rgOffer) {
        TEST_CASE_("turn %d, offer %x, allowed %d", offer.turn, offer.grbit, offer.fAllowed);
        TEST_ASSERT(FStarsTestLoadHost(app));
        const auto cThing = app.state.cThing;
        app.state.game.turn = offer.turn;
        // Spawn at warp 10, choose opposite edges, then reroll a rare offer.
        const std::array<std::int16_t, 10> rgRoll = {0, 2, 40, 60, 0, 0, 9, 6,
            static_cast<std::int16_t>(std::countr_zero(static_cast<std::uint16_t>(offer.grbit))),
            static_cast<std::int16_t>(!offer.fAllowed)};
        auto io = RandomIO();
        io.pfnRandom = RollTraderOffer;
        RANDOMIOSCOPE randomScope(io);
        rgTraderRoll = std::span{rgRoll}.first(offer.fReroll ? rgRoll.size() : rgRoll.size() - 1);
        MysteryTrader(app);
        TEST_CHECK(rgTraderRoll.empty());
        rgTraderRoll = {};
        TEST_ASSERT(app.state.cThing == cThing + 1);
        auto *lpth = std::find_if(app.state.lpThings, app.state.lpThings + app.state.cThing,
                                 [](const THING &th) { return th.ith() == ithMysteryTrader; });
        TEST_ASSERT(lpth != app.state.lpThings + app.state.cThing);
        TEST_CHECK(lpth->tht().iWarp() == 10);
        TEST_CHECK(lpth->tht().grbitTrader() == (offer.fAllowed ? offer.grbit : grbitTraderNone));
    }
}

static void test_colonist_drop_queue_capacity(void) {
    APPSESSION app{};
    const auto &rgcd = app.state.lpcd;
    FLEET fl{};
    PLANET pl{};

    fl.id = 513;
    fl.iPlayer = 1;
    pl.id = 4;
    TEST_CHECK(FQueueColonistDrop(app, &fl, &pl, 0) == 1 && rgcd.empty());
    TEST_CHECK(FQueueColonistDrop(app, &fl, &pl, 12) == 12);
    TEST_CHECK(FQueueColonistDrop(app, &fl, &pl, 20) == 20);
    TEST_ASSERT(rgcd.size() == 1);
    TEST_CHECK(rgcd[0].idPlr == 1 && rgcd[0].fCanColonize);
    TEST_CHECK(rgcd[0].idFleetSrc == 513 && rgcd[0].idPlanetDst == 4 && rgcd[0].cColonist == 32);

    // New fleets can grow the queue beyond the former 1,000-entry limit.
    pl.id = 5;
    TEST_CHECK(FQueueColonistDrop(app, &fl, &pl, 7) == 7);
    TEST_ASSERT(rgcd.size() == 2);
    TEST_CHECK(rgcd[1].idPlanetDst == 5 && rgcd[1].cColonist == 7);
    for (std::size_t i = 2; i < 1001; i++) {
        fl.id = static_cast<std::int16_t>(514 + i);
        fl.iPlayer = fl.iplr();
        TEST_ASSERT(FQueueColonistDrop(app, &fl, &pl, 1) == 1);
    }
    TEST_ASSERT(rgcd.size() == 1001);
    fl.id = 513;
    fl.iPlayer = 1;
    TEST_CHECK(FQueueColonistDrop(app, &fl, &pl, 3) == 3 && rgcd[1].cColonist == 10);
    pl.id = 6;
    TEST_CHECK(FQueueColonistDrop(app, &fl, &pl, 4) == 4);
    TEST_ASSERT(rgcd.size() == 1002);
    TEST_CHECK(rgcd[0].cColonist == 32 && rgcd[1000].cColonist == 1 && rgcd.back().cColonist == 4);
}

TEST_LIST = {{"Mystery Trader payment, prior visit, technology and rescue fleets", test_trader_encounters},
             {"Mystery Trader gates rare offers by year", test_trader_offer_windows},
             {"ThingDecay detonation damages a fleet", test_ThingDecay_detonation_damages_fleet},
             {"ThingDecay immune field keeps the fleet's check", test_ThingDecay_immune_field_keeps_check},
             {"UpdatePlayerScores ignores loading after production", test_UpdatePlayerScores_ignores_loading_after_production},
             {"colonist drop queue coalesces matching orders and grows past 1000", test_colonist_drop_queue_capacity},
             {NULL, NULL}};
