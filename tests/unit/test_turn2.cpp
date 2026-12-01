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
#include <algorithm>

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

static std::vector<std::pair<MessageId, std::int16_t>> rgMineNotices;

static std::int16_t CaptureMineNotice(APPSESSION &, std::int16_t, MessageId idm, MsgGoto, std::int16_t,
                                     std::int16_t cMine, std::int16_t, std::int16_t, std::int16_t, std::int16_t, std::int16_t) {
    rgMineNotices.emplace_back(idm, cMine);
    return 1;
}

static void test_mine_notices_match_each_field(void) {
#ifdef STARS_UI_SDL
    APPSESSION &app = ui::app;
#else
    APPSESSION &app = host::app;
#endif
    COMPATCALLBACKCONTEXTSCOPE callbackContext(&app);
    char szDir[cbTestPath];
    int16_t ish;
    int16_t idfl;
    FLEET *lpfl;

    TEST_ASSERT(FStarsTestInit(app));
    TEST_ASSERT(FStarsTestDir("mine_notices_match_each_field", szDir, sizeof(szDir)));
    TEST_ASSERT(FStarsTestNewGame(app, szDir, 12345, nullptr, 0));
    TEST_ASSERT(FStarsTestLoadHost(app));
    SetRaceStat(&app.state.rgplr[0], rsMajorAdv, raMines);
    idfl = IdflAddScout(app, &ish);
    TEST_ASSERT(idfl >= 0);
    lpfl = LpflFromId(app, idfl);
    TEST_ASSERT(lpfl);
    HUL &hul = app.state.rglpshdef[0][ish].hul;
    hul = LphuldefFromId(ihuldefMiniMineLayer)->hul;
    hul.rghs[1].iItem = iminesMineDispenser50;
    hul.rghs[1].cItem = 2;
    hul.rghs[2].iItem = iminesSpeedTrap20;
    hul.rghs[2].cItem = 1;
    ORDER &ord = lpfl->lpplord->rgord()[0];
    ord.grTask = grTaskLayMines;
    ord.tsell().iPlrX = 5;
    lpfl->fHereAllTurn = 1;

    TURNIO turnIO = TurnIO();
    turnIO.pfnMessage = CaptureMineNotice;
    TURNIOSCOPE turnScope(turnIO);
    rgMineNotices.clear();
    SatisfyOrders(app, 3);
    const std::vector<std::pair<MessageId, std::int16_t>> rgNew = {
        {idmHasDispersedMines, 200}, {idmHasDispersedMines, 40},
    };
    TEST_CHECK(rgMineNotices == rgNew);

    // Eight light-years is inside the standard field and outside the speed trap.
    lpfl->pt.x += 8;
    lpfl->fHereAllTurn = 0;
    rgMineNotices.clear();
    SatisfyOrders(app, 3);
    const std::vector<std::pair<MessageId, std::int16_t>> rgMixed = {
        {idmHasIncreasedMinefieldMines, 100}, {idmHasDispersedMines, 20},
    };
    TEST_CHECK(rgMineNotices == rgMixed);
    const THING *lpthStandard = LpthFromId(app, 0);
    const THING *lpthSpeed = LpthFromId(app, 2);
    TEST_CHECK(lpthStandard && lpthStandard->thm().iType() == mineStandard && lpthStandard->thm().cMines() == 300);
    TEST_CHECK(lpthSpeed && lpthSpeed->thm().iType() == mineSpeedBump && lpthSpeed->thm().cMines() == 20);
}

static void test_minefield_allocation_uses_last_slot(void) {
#ifdef STARS_UI_SDL
    APPSESSION &app = ui::app;
#else
    APPSESSION &app = host::app;
#endif
    COMPATCALLBACKCONTEXTSCOPE callbackContext(&app);
    char szDir[cbTestPath];
    THING *lpth;

    TEST_ASSERT(FStarsTestInit(app));
    TEST_ASSERT(FStarsTestDir("minefield_allocation_uses_last_slot", szDir, sizeof(szDir)));
    TEST_ASSERT(FStarsTestNewGame(app, szDir, 12345, nullptr, 0));
    TEST_ASSERT(FStarsTestLoadHost(app));
    while (app.state.cThing != 0)
        FreeLpth(app, app.state.lpThings);
    for (int16_t i = 0; i < 511; ++i) {
        lpth = LpthNew(app, 0, ithMinefield);
        TEST_ASSERT(lpth && lpth->id() == i);
    }

    for (const bool fWormhole : {false, true}) {
        if (fWormhole)
            TEST_ASSERT(LpthNew(app, 0, ithWormhole));
        lpth = LpthNew(app, 0, ithMinefield);
        TEST_ASSERT_(lpth, "slot 511 with %s", fWormhole ? "a following wormhole" : "no following object");
        TEST_CHECK(lpth->id() == 511 && lpth->ith() == ithMinefield);
        TEST_CHECK(!LpthNew(app, 0, ithMinefield));
        if (fWormhole)
            TEST_CHECK(lpth[1].ith() == ithWormhole && lpth[1].id() == 0);
        else
            FreeLpth(app, lpth);
    }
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

static void test_FBuildObject_reports_starbase_shipbuilding_capacity(void) {
#ifdef STARS_UI_SDL
    APPSESSION &app = ui::app;
#else
    APPSESSION &app = host::app;
#endif
    COMPATCALLBACKCONTEXTSCOPE callbackContext(&app);

    char szDir[cbTestPath];
    const HulDef rgihuldef[] = {ihuldefOrbitalFort, ihuldefSpaceDock, ihuldefSpaceStation};
    const MessageId rgidm[] = {idmHasBuiltNew, idmHasBuiltNewShipsKtTotalHull, idmHasBuiltNewShipsAnySizeCan};
    std::array<std::int32_t, 4> rgMinerals{};

    TEST_ASSERT(FStarsTestInit(app));
    TEST_ASSERT(FStarsTestDir("FBuildObject_shipyard_notices", szDir, sizeof(szDir)));
    TEST_ASSERT(FStarsTestNewGame(app, szDir, 12345, nullptr, 0));
    TEST_ASSERT(FStarsTestLoadHost(app));
    PLANET *lppl = LpplStarsTestHomeworld(app, 0);
    TEST_ASSERT(lppl && lppl->fStarbase);
    const auto idpl = lppl->id;
    app.state.rgplr[0].grbitAttr = static_cast<RaceTraitBits>(app.state.rgplr[0].grbitAttr | grbitRaceISB);
    for (auto &iTech : app.state.rgplr[0].rgTech) {
        iTech = 26;
    }
    ResetMessages(app);
    for (std::int16_t i = 0; i < 3; i++) {
        const std::int16_t isb = i + 1;
        SHDEF *lpshdef = app.state.rglpshdefSB[0] + isb;
        *lpshdef = {};
        lpshdef->hul = LphuldefFromId(rgihuldef[i])->hul;
        for (auto &hs : std::span(lpshdef->hul.rghs, lpshdef->hul.chs)) {
            hs.cItem = 0;
        }
        // A built design carries no cargo. The hull template holds the shipyard limit.
        lpshdef->hul.wtCargoMax = 0;
        lpshdef->det = detAll;
        lpshdef->ishdef = isb;
        TEST_ASSERT(FBuildObject(app, lppl, grobjFleet, isb + 16, 1, rgMinerals));
        TEST_CHECK(lppl->isb == isb);
    }

    TEST_ASSERT_(app.state.cMsg == 3, "before saving: %d messages", app.state.cMsg);
    TEST_ASSERT(FStarsTestSaveGame(app));
    TEST_ASSERT(FStarsTestLoadPlayer(app, 0));
    std::int16_t iNotice = 0;
    for (std::int16_t i = 0; i < app.state.cMsg; i++) {
        const auto mb = FGetNMsgbig(app, static_cast<MessageId>(i));
        TEST_ASSERT(mb);
        if (mb->iMsg != idmHasBuiltNew && mb->iMsg != idmHasBuiltNewShipsKtTotalHull && mb->iMsg != idmHasBuiltNewShipsAnySizeCan) {
            continue;
        }
        TEST_ASSERT(iNotice < 3);
        TEST_CHECK(mb->iMsg == rgidm[iNotice]);
        TEST_CHECK(mb->wGoto == static_cast<MsgGoto>(idpl));
        TEST_CHECK(mb->rgParam[0] == idpl);
        TEST_CHECK(mb->rgParam[1] == 17 + iNotice);
        if (rgidm[iNotice] == idmHasBuiltNewShipsKtTotalHull) {
            TEST_CHECK(mb->rgParam[2] == 200);
        }
        iNotice++;
    }
    TEST_CHECK_(iNotice == 3, "after loading: %d shipyard notices of %d messages", iNotice, app.state.cMsg);
}

static void test_paid_terraform_skips_a_clamped_endpoint(void) {
#ifdef STARS_UI_SDL
    APPSESSION &app = ui::app;
#else
    APPSESSION &app = host::app;
#endif
    COMPATCALLBACKCONTEXTSCOPE callbackContext(&app);

    char szDir[cbTestPath];
    std::int32_t rgMinerals[4]{};

    TEST_ASSERT(FStarsTestInit(app));
    TEST_ASSERT(FStarsTestDir("terraform_clamped_endpoint", szDir, sizeof(szDir)));
    TEST_ASSERT(FStarsTestNewGame(app, szDir, 12345, nullptr, 0));
    TEST_ASSERT(FStarsTestLoadHost(app));
    PLANET *lppl = LpplStarsTestHomeworld(app, 0);
    TEST_ASSERT(lppl);
    PLAYER &plr = app.state.rgplr[0];
    app.state.idPlayer = 0;
    for (auto &iTech : plr.rgTech) {
        iTech = 26;
    }
    plr.rgEnvVar[Temperature] = 50;
    plr.rgEnvVarMin[Temperature] = 30;
    plr.rgEnvVarMax[Temperature] = 70;
    plr.rgEnvVar[Radiation] = 50;
    plr.rgEnvVarMin[Radiation] = envImmune;
    plr.rgEnvVarMax[Radiation] = envImmune;
    lppl->rgEnvVar[Radiation] = lppl->rgEnvVarOrig[Radiation] = 50;

    for (const auto iLimit : {1, 99}) {
        lppl->rgEnvVar[Gravity] = lppl->rgEnvVarOrig[Gravity] = iLimit;
        plr.rgEnvVar[Gravity] = iLimit == 1 ? 0 : 100;
        plr.rgEnvVarMin[Gravity] = iLimit == 1 ? 0 : 99;
        plr.rgEnvVarMax[Gravity] = iLimit == 1 ? 1 : 100;
        lppl->rgEnvVar[Temperature] = lppl->rgEnvVarOrig[Temperature] = 51;

        const auto terra = FCanTerraformLppl(app, lppl, 1);
        TEST_ASSERT(terra && terra->fCan);
        TEST_CHECK(terra->rgEnvMin[Gravity] == envNone);
        TEST_CHECK(terra->rgEnvMax[Gravity] == envNone);
        TEST_CHECK(IpctCanTerraformLppl(app, lppl) == 1);
        TEST_ASSERT(FBuildObject(app, lppl, grobjPlanet, mdIdleTerraform, 1, rgMinerals));
        TEST_CHECK(lppl->rgEnvVar[Gravity] == iLimit);
        TEST_CHECK(lppl->rgEnvVar[Temperature] == 50);
    }
}

static void SetProductionTestQueue(APPSESSION &app, PLANET *lppl, std::span<const PROD> rgprod) {
    if (lppl->lpplprod) {
        FreePl(app, lppl->lpplprod);
        lppl->lpplprod = nullptr;
    }
    if (!rgprod.empty()) {
        const auto cprod = static_cast<std::uint16_t>(rgprod.size());
        lppl->lpplprod = LpplAlloc<PLPROD>(app, sizeof(PROD), cprod, htOrd);
        lppl->lpplprod->iprodMac = static_cast<std::uint8_t>(cprod);
        std::ranges::copy(rgprod, lppl->lpplprod->rgprod());
    }
}

static void test_rejected_ship_order_preserves_minerals(void) {
#ifdef STARS_UI_SDL
    APPSESSION &app = ui::app;
#else
    APPSESSION &app = host::app;
#endif
    COMPATCALLBACKCONTEXTSCOPE callbackContext(&app);

    char szDir[cbTestPath];
    std::int16_t ish;
    std::int32_t rgwtControl[3];
    std::uint32_t cBuilt;

    TEST_ASSERT(FStarsTestInit(app));
    for (const bool fStarbase : {false, true}) {
        for (const bool fOrder : {false, true}) {
            TEST_ASSERT(FStarsTestDir("rejected_ship_order", szDir, sizeof(szDir)));
            TEST_ASSERT(FStarsTestNewGame(app, szDir, 12345, nullptr, 0));
            TEST_ASSERT(FStarsTestLoadHost(app));
            PLANET *lppl = LpplStarsTestHomeworld(app, 0);
            TEST_ASSERT(lppl);
            lppl->fStarbase = fStarbase;
            std::fill_n(lppl->rgwtMin, 3, 6000);
            for (ish = 0; ish < 16 && app.state.rglpshdef[0][ish].fFree; ish++) {
            }
            TEST_ASSERT(ish < 16);
            SHDEF &shdef = app.state.rglpshdef[0][ish];
            cBuilt = shdef.cBuilt;
            if (fStarbase) {
                TEST_ASSERT(shdef.hul.chs != 0 && shdef.hul.rghs[0].grhst == hstEngine);
                // Gifted designs can contain parts the recipient cannot build.
                shdef.fGift = 1;
                shdef.hul.rghs[0].iItem = iengineTransStar10;
                TEST_ASSERT(!FCanBuildShdef(app, &shdef, 0));
            }
            PROD prod{};
            prod.grobj = grobjFleet;
            prod.iItem = ish;
            prod.cItem = 1;
            SetProductionTestQueue(app, lppl, fOrder ? std::span<const PROD>{&prod, 1} : std::span<const PROD>{});

            TEST_ASSERT(FStarsTestSaveHost(app));
            TEST_ASSERT(FStarsTestLoadHost(app));
            lppl = LpplStarsTestHomeworld(app, 0);
            TEST_ASSERT(lppl);
            TEST_CHECK(lppl->fStarbase == fStarbase);
            if (fStarbase) {
                TEST_CHECK(app.state.rglpshdef[0][ish].hul.rghs[0].iItem == iengineTransStar10);
                TEST_ASSERT(!FCanBuildShdef(app, &app.state.rglpshdef[0][ish], 0));
            }
            Randomize2(app, 12345);
            TEST_ASSERT(FStarsTestGenerate(app));
            TEST_ASSERT(FStarsTestLoadHost(app));
            lppl = LpplStarsTestHomeworld(app, 0);
            TEST_ASSERT(lppl);
            TEST_CHECK(!lppl->lpplprod);
            TEST_CHECK(app.state.rglpshdef[0][ish].cBuilt == cBuilt);
            if (fOrder) {
                TEST_CHECK_(std::equal(rgwtControl, rgwtControl + 3, lppl->rgwtMin),
                            "starbase=%d stock %d/%d/%d against %d/%d/%d", fStarbase,
                            lppl->rgwtMin[0], lppl->rgwtMin[1], lppl->rgwtMin[2], rgwtControl[0], rgwtControl[1], rgwtControl[2]);
            } else {
                std::copy_n(lppl->rgwtMin, 3, rgwtControl);
            }
        }
    }
}

static void test_unsupported_production_order_does_not_block_or_charge(void) {
#ifdef STARS_UI_SDL
    APPSESSION &app = ui::app;
#else
    APPSESSION &app = host::app;
#endif
    COMPATCALLBACKCONTEXTSCOPE callbackContext(&app);

    char szDir[cbTestPath];
    std::int32_t rgwtControl[3];
    std::uint16_t cDefenses;

    const PROD rgprodInvalid[] = {{1, 7, grobjOther, 0, 0},
                                 {1, 10, grobjPlanet, 0, 0},
                                 {1, 28, grobjPlanet, 0, 0},
                                 {1, 26, grobjFleet, 0, 0}};
    const PROD prodDefense{1, mdIdleDefense, grobjPlanet, 0, 0};
    TEST_ASSERT(FStarsTestInit(app));
    for (std::size_t i = 0; i <= std::size(rgprodInvalid); i++) {
        TEST_ASSERT(FStarsTestDir("unsupported_production_order", szDir, sizeof(szDir)));
        TEST_ASSERT(FStarsTestNewGame(app, szDir, 12345, nullptr, 0));
        TEST_ASSERT(FStarsTestLoadHost(app));
        PLANET *lppl = LpplStarsTestHomeworld(app, 0);
        TEST_ASSERT(lppl);
        cDefenses = lppl->cDefenses;
        std::fill_n(lppl->rgwtMin, 3, 6000);
        if (i == 0) {
            SetProductionTestQueue(app, lppl, std::span{&prodDefense, 1U});
        } else {
            const PROD rgprod[] = {rgprodInvalid[i - 1], prodDefense};
            SetProductionTestQueue(app, lppl, rgprod);
        }

        TEST_ASSERT(FStarsTestSaveHost(app));
        Randomize2(app, 12345);
        TEST_ASSERT(FStarsTestGenerate(app));
        TEST_ASSERT(FStarsTestLoadHost(app));
        lppl = LpplStarsTestHomeworld(app, 0);
        TEST_ASSERT(lppl);
        TEST_CHECK(!lppl->lpplprod && lppl->cDefenses == cDefenses + 1);
        if (i == 0) {
            std::copy_n(lppl->rgwtMin, 3, rgwtControl);
        } else {
            TEST_CHECK_(std::equal(rgwtControl, rgwtControl + 3, lppl->rgwtMin),
                        "invalid queue case %zu stock %d/%d/%d against %d/%d/%d", i,
                        lppl->rgwtMin[0], lppl->rgwtMin[1], lppl->rgwtMin[2], rgwtControl[0], rgwtControl[1], rgwtControl[2]);
        }
    }
}

static void test_large_fleet_sweeps_mines(void) {
#ifdef STARS_UI_SDL
    APPSESSION &app = ui::app;
#else
    APPSESSION &app = host::app;
#endif
    COMPATCALLBACKCONTEXTSCOPE callbackContext(&app);

    char szDir[cbTestPath];
    const char *rgszAi[] = {"#1 4"};
    TEST_ASSERT(FStarsTestInit(app));
    TEST_ASSERT(FStarsTestDir("large-mine-sweep", szDir, sizeof(szDir)));
    TEST_ASSERT(FStarsTestNewGame(app, szDir, 12345, rgszAi, 1));
    TEST_ASSERT(FStarsTestLoadHost(app));
    while (app.state.cThing != 0) FreeLpth(app, app.state.lpThings);

    std::int16_t ish;
    const auto idfl = IdflAddScout(app, &ish);
    TEST_ASSERT(idfl >= 0);
    auto *lpfl = LpflFromId(app, idfl);
    TEST_ASSERT(lpfl);
    lpfl->pt = {1, 1};
    HUL &hul = app.state.rglpshdef[0][ish].hul;
    hul = LphuldefFromId(ihuldefNubian)->hul;
    for (auto &hs : std::span(hul.rghs, hul.chs).subspan(1)) {
        hs.grhst = hstBeam;
        hs.iItem = ibeamBigMuthaCannon;
        hs.cItem = 3;
    }
    TEST_ASSERT(CMineSweepFromLphul(app, &hul) == 117504);
    app.state.rgplr[0].rgmdRelation[1] = 2;

    TURNIO io = TurnIO();
    io.pfnMessage = CaptureMineNotice;
    TURNIOSCOPE scope(io);
    for (const auto csh : {18000, 19000, 30000}) {
        TEST_CASE_("sweeping with %d Nubians", csh);
        lpfl->rgcsh[ish] = csh;
        auto *lpth = LpthNew(app, 1, ithMinefield);
        TEST_ASSERT(lpth);
        const auto id = lpth->idFull();
        lpth->pt().Set(lpfl->pt);
        lpth->thm().SetCMines(940);
        lpth->thm().SetIType(mineStandard);
        rgMineNotices.clear();
        SweepForMines(app);
        TEST_CHECK(LpthFromId(app, id) == nullptr);
        const std::vector<std::pair<MessageId, std::int16_t>> rgExpected = {
            {idmHasSweptMinesMineField, 940}, {idmSomeoneHasSweptMinesMineField, 940},
        };
        TEST_CHECK(rgMineNotices == rgExpected);
    }
}

static void test_UpdatePlayerScores_elimination_notices(void) {
#ifdef STARS_UI_SDL
    APPSESSION &app = ui::app;
#else
    APPSESSION &app = host::app;
#endif
    COMPATCALLBACKCONTEXTSCOPE callbackContext(&app);
    char szDir[cbTestPath];

    TEST_ASSERT(FStarsTestInit(app));
    TEST_ASSERT(FStarsTestDir("elimination-score", szDir, sizeof(szDir)));
    const std::string szRace = std::string(szDir) + chDirSep + "human.r1";
    const char *rgszPlayer[] = {szRace.c_str()};
    TEST_ASSERT(FStarsTestNewGame(app, szDir, 12345, rgszPlayer, 1));

    struct ELIMINATION {
        std::int16_t iSurvivor;
        bool fWithColony;
    };
    const ELIMINATION rgElimination[] = {{0, true}, {0, false}, {1, false}, {iplrNone, false}};
    for (const auto &elimination : rgElimination) {
        const auto [iSurvivor, fWithColony] = elimination;
        TEST_CASE_("survivor %d with colony %d", iSurvivor, fWithColony);
        TEST_ASSERT(FStarsTestLoadHost(app));
        TEST_ASSERT(app.state.game.cPlayer == 2);
        for (std::int16_t i = 0; i < app.state.game.cPlayer; ++i) {
            std::ranges::fill(app.state.rgplr[i].rgTech, fWithColony && i != iSurvivor ? 26 : 0);
        }
        for (PLANET &pl : std::span{app.state.lpPlanets, static_cast<std::size_t>(app.state.cPlanet)}) {
            if (pl.iPlayer != iplrNone && (!fWithColony || pl.iPlayer != iSurvivor))
                UninhabitPlanet(app, &pl);
        }
        bool fSurvivingFleet = false;
        for (FLEET *lpfl : std::span{app.state.rglpfl, static_cast<std::size_t>(app.state.cFleet)}) {
            if (!lpfl) break;
            lpfl->fDead = lpfl->iPlayer != iSurvivor || fSurvivingFleet;
            if (!lpfl->fDead) fSurvivingFleet = true;
        }
        TEST_ASSERT(fSurvivingFleet == (iSurvivor != iplrNone));

        UpdatePlayerScores(app);

        TEST_CHECK(app.state.gd.fGameOverMan);
        for (std::int16_t i = 0; i < app.state.game.cPlayer; ++i) {
            const bool fSurvived = i == iSurvivor;
            TEST_CHECK(app.state.rgplr[i].fDead == !fSurvived);
            const SCORE &score = app.state.vlprgScoreX[i].score;
            TEST_CHECK(score.cTechLevels == 0);
            TEST_CHECK((score.lScore > 0) == (fWithColony && fSurvived));
            TEST_CHECK(static_cast<bool>(FFindPlayerMessage(app, i, idmTracesEveryOtherRivalHaveEliminatedGalaxy, gotoScore)) == fSurvived);
            TEST_CHECK(static_cast<bool>(FFindPlayerMessage(app, i, idmDeadPlanetsHaveOverrunSpaceshipsDefeated, gotoScore)) == !fSurvived);
        }
        if (fWithColony)
            TEST_CHECK(app.state.rgplr[0].wScore == 1 && app.state.rgplr[1].wScore == 2);
    }
}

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

TEST_LIST = {{"newly eliminated empires lose score and the sole survivor wins", test_UpdatePlayerScores_elimination_notices},
             {"ThingDecay detonation damages a fleet", test_ThingDecay_detonation_damages_fleet},
             {"Mystery Trader payment, prior visit, technology and rescue fleets", test_trader_encounters},
             {"Mystery Trader gates rare offers by year", test_trader_offer_windows},
             {"ThingDecay immune field keeps the fleet's check", test_ThingDecay_immune_field_keeps_check},
             {"UpdatePlayerScores ignores loading after production", test_UpdatePlayerScores_ignores_loading_after_production},
             {"mine notices match each field", test_mine_notices_match_each_field},
             {"minefield allocation uses the last slot", test_minefield_allocation_uses_last_slot},
             {"FBuildObject reports starbase shipbuilding capacity", test_FBuildObject_reports_starbase_shipbuilding_capacity},
             {"large fleets sweep after crossing the signed power limit", test_large_fleet_sweeps_mines},
             {"paid terraforming skips clamped endpoints", test_paid_terraform_skips_a_clamped_endpoint},
             {"rejected ship construction preserves minerals", test_rejected_ship_order_preserves_minerals},
             {"unsupported production orders leave the next order and stock intact", test_unsupported_production_order_does_not_block_or_charge},
             {"colonist drop queue coalesces matching orders and grows past 1000", test_colonist_drop_queue_capacity},
             {NULL, NULL}};
