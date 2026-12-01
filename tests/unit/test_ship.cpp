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
#include <limits>
import stars.errors;

#include "stars_test.h"

static bool FGetPrevLogRtForTest(APPSESSION &app, HDR &hdr, std::span<std::uint8_t> rgbPayload) {
    const auto hdrPrev = FGetPrevLogRt(app, rgbPayload);
    if (!hdrPrev) return false;
    hdr = *hdrPrev;
    return true;
}

// FAddScoutPair loads a new one-player game and adds two fleets of one ship
// each of player 0's first design, orbiting its homeworld.
static int16_t FAddScoutPair(APPSESSION &app, const char *pszTest, FLEET **plpflDst, FLEET **plpflSrc, int16_t *pishdef) {
    char    szDir[cbTestPath];
    PLANET *lppl;
    int16_t ish;

    if (!FStarsTestInit(app) || !FStarsTestDir(pszTest, szDir, sizeof(szDir)) || !FStarsTestNewGame(app, szDir, 12345, NULL, 0) ||
        !FStarsTestLoadHost(app))
        return 0;
    lppl = LpplStarsTestHomeworld(app, 0);
    if (lppl == NULL)
        return 0;
    for (ish = 0; ish < 16 && app.state.rglpshdef[0][ish].fFree; ish++) {
    }
    if (ish == 16)
        return 0;
    *plpflDst = LpflStarsTestAddFleet(app, 0, lppl->id, ish, 1);
    *plpflSrc = LpflStarsTestAddFleet(app, 0, lppl->id, ish, 1);
    *pishdef = ish;
    return 1;
}


// Merge log IDs retain their ascending input order, duplicate entries and odd
// trailing-byte treatment. Native view sizeof is never a record prefix length.
static void test_fleet_id_log_bytes(void) {
#ifdef STARS_UI_SDL
    APPSESSION &app = ui::app;
#else
    APPSESSION &app = host::app;
#endif
    COMPATCALLBACKCONTEXTSCOPE callbackContext(&app);

    FLEET *lpflDst, *lpflSrc;
    int16_t ishdef, idDst, idSrc;
    int16_t rgifl[5];
    uint8_t rgb[16] = {};
    HDR hdr;
    bool fReplay;

    TEST_ASSERT(FAddScoutPair(app, "fleet_id_log_bytes", &lpflDst, &lpflSrc, &ishdef));
    app.state.idPlayer = 0;
    idDst = lpflDst->id; idSrc = lpflSrc->id;
    rgifl[0] = idDst; rgifl[1] = idSrc; rgifl[2] = iflNone; rgifl[3] = idSrc; rgifl[4] = idDst;
    app.state.vrgiflMerge = rgifl; app.state.vcflMerge = 5;
    app.state.gd.fGeneratingTurn = 0;
    LogMergeFleet(app, idDst);
    TEST_ASSERT(FGetPrevLogRtForTest(app, hdr, std::span{rgb}));
    TEST_CHECK(hdr.rt == rtLogFleetMerge && hdr.cb == 6);
    TEST_CHECK(rgb[0] == (uint8_t)idDst && rgb[1] == (uint8_t)((uint16_t)idDst >> 8));
    TEST_CHECK(rgb[2] == (uint8_t)idSrc && rgb[3] == (uint8_t)((uint16_t)idSrc >> 8));
    TEST_CHECK(rgb[4] == rgb[2] && rgb[5] == rgb[3]);
    rgb[6] = 0xa5;
    app.state.gd.fGeneratingTurn = 1;
    fReplay = FRunLogRecord(app, rtLogFleetMerge, 7, rgb);
    // FRunLogRecord temporarily installs its stack ID array in this global.
    app.state.vrgiflMerge = NULL; app.state.vcflMerge = 0;
    TEST_ASSERT(fReplay);
    lpflDst = LpflFromId(app, idDst);
    TEST_ASSERT(lpflDst != NULL);
    TEST_CHECK(lpflDst->rgcsh[ishdef] == 2 && LpflFromId(app, idSrc) == NULL && lpflDst->fCompChg());
    app.state.gd.fGeneratingTurn = 0;
    LogSplitFleet(app, idDst);
    TEST_ASSERT(FGetPrevLogRtForTest(app, hdr, std::span{rgb}));
    TEST_CHECK(hdr.rt == rtLogFleetSplit && hdr.cb == 2 && rgb[0] == (uint8_t)idDst && rgb[1] == (uint8_t)((uint16_t)idDst >> 8));
    app.state.gd.fGeneratingTurn = 1;
    TEST_ASSERT(FRunLogRecord(app, rtLogFleetSplit, 2, rgb));
}

static void test_ship_transfer_log_bytes(void) {
#ifdef STARS_UI_SDL
    APPSESSION &app = ui::app;
#else
    APPSESSION &app = host::app;
#endif
    COMPATCALLBACKCONTEXTSCOPE callbackContext(&app);

    FLEET *lpflDst, *lpflSrc;
    int16_t ishdef;
    LOGXFERF lxf1{}, lxf2{};
    uint8_t rgb[48] = {}, missing[] = {0xff, 0x01}; // Positive unused slot; negative IDs request write-back.
    HDR hdr;
    int16_t idDst, idSrc;

    TEST_ASSERT(FAddScoutPair(app, "ship_transfer_log_bytes", &lpflDst, &lpflSrc, &ishdef));
    app.state.idPlayer = 0;
    idDst = lpflDst->id; idSrc = lpflSrc->id;
    lpflSrc->rgcsh[ishdef] = 5;
    lxf1.grobj = grobjFleet; lxf1.id = idDst;
    lxf2.grobj = grobjFleet; lxf2.id = idSrc;
    lxf1.rgdItem[ishdef] = 2;
    app.state.gd.fGeneratingTurn = 0;
    LogMakeValidXferf(app, &lxf1, &lxf2);
    TEST_ASSERT(FGetPrevLogRtForTest(app, hdr, std::span{rgb}));
    TEST_CHECK(hdr.rt == rtLogFleetCargoXfer && hdr.cb == 9 && rgb[4] == 0x22);
    TEST_CHECK(rgb[0] == (uint8_t)idDst && rgb[1] == (uint8_t)((uint16_t)idDst >> 8) && rgb[2] == (uint8_t)idSrc && rgb[3] == (uint8_t)((uint16_t)idSrc >> 8));
    TEST_CHECK(rgb[5] == (uint8_t)(1u << ishdef) && rgb[6] == (uint8_t)((1u << ishdef) >> 8) && rgb[7] == 2 && rgb[8] == 0);
    app.state.gd.fGeneratingTurn = 1;
    TEST_ASSERT(LpflFromId(app, 0x1ff) == NULL);
    TEST_CHECK(!FRunLogRecord(app, rtLogFleetCargoXfer, 2, missing));
    TEST_CHECK(!FRunLogRecord(app, rtLogFleetMerge, 2, missing));
    TEST_ASSERT(FRunLogRecord(app, rtLogFleetCargoXfer, 9, rgb));
    TEST_CHECK(LpflFromId(app, idDst)->rgcsh[ishdef] == 3 && LpflFromId(app, idSrc)->rgcsh[ishdef] == 3);
}

// Repair after gating: a fleet that gated (or fought, or hit mines) can't
// heal this turn, but merging it by waypoint into a fleet that stayed put
// dropped its fNoHeal, so HealShips repaired the merged ships.
static void test_Merge2Fleets_keeps_no_heal(void) {
#ifdef STARS_UI_SDL
    APPSESSION &app = ui::app;
#else
    APPSESSION &app = host::app;
#endif
    COMPATCALLBACKCONTEXTSCOPE callbackContext(&app);

    FLEET  *lpflDst;
    FLEET  *lpflSrc;
    int16_t ishdef;

    TEST_ASSERT(FAddScoutPair(app, "Merge2Fleets_no_heal", &lpflDst, &lpflSrc, &ishdef));
    lpflSrc->rgdv[ishdef].SetPctSh(100);
    lpflSrc->rgdv[ishdef].SetPctDp(100);
    lpflSrc->fNoHeal = 1;
    lpflDst->fHereAllTurn = 1;

    Merge2Fleets(app, lpflDst, lpflSrc, 1);
    TEST_ASSERT(lpflDst->rgcsh[ishdef] == 2);
    TEST_CHECK(lpflDst->fNoHeal);
    HealShips(app);
    TEST_CHECK_(lpflDst->rgdv[ishdef].pctDp() == 100, "pctDp %d", lpflDst->rgdv[ishdef].pctDp());
}

// 32k ships per fleet: fleet ship counts are int16_t. A waypoint merge added
// them without a limit, so 32000 + 1000 ships became a negative count.
static void test_Merge2Fleets_caps_ship_count(void) {
#ifdef STARS_UI_SDL
    APPSESSION &app = ui::app;
#else
    APPSESSION &app = host::app;
#endif
    COMPATCALLBACKCONTEXTSCOPE callbackContext(&app);

    FLEET  *lpflDst;
    FLEET  *lpflSrc;
    int16_t ishdef;

    TEST_ASSERT(FAddScoutPair(app, "Merge2Fleets_caps", &lpflDst, &lpflSrc, &ishdef));
    lpflDst->rgcsh[ishdef] = 32000;
    lpflSrc->rgcsh[ishdef] = 1000;

    Merge2Fleets(app, lpflDst, lpflSrc, 1);
    TEST_CHECK_(lpflDst->rgcsh[ishdef] == 32767, "destination has %d", lpflDst->rgcsh[ishdef]);
    TEST_CHECK_(lpflSrc->rgcsh[ishdef] == 233, "source kept %d", lpflSrc->rgcsh[ishdef]);
    TEST_CHECK(!lpflSrc->fDead);
}

// Merging all fleets at a location clamped an overflowing count to 32766,
// losing the rest of the ships.
static void test_FFleetMergeAll_keeps_overflow_fleet(void) {
#ifdef STARS_UI_SDL
    APPSESSION &app = ui::app;
#else
    APPSESSION &app = host::app;
#endif
    COMPATCALLBACKCONTEXTSCOPE callbackContext(&app);

    FLEET   *lpflDst;
    FLEET   *lpflSrc;
    FLEET    fl;
    int16_t  ishdef;
    int16_t  idSrc;
    int16_t  rgifl[2];

    TEST_ASSERT(FAddScoutPair(app, "FFleetMergeAll_overflow", &lpflDst, &lpflSrc, &ishdef));
    lpflDst->rgcsh[ishdef] = 32000;
    lpflSrc->rgcsh[ishdef] = 1000;
    idSrc = lpflSrc->id;
    rgifl[0] = lpflDst->id;
    rgifl[1] = idSrc;
    app.state.vrgiflMerge = rgifl;
    app.state.vcflMerge = 2;
    app.state.gd.fGeneratingTurn = 1;
    fl = *lpflDst;

    FFleetMergeAll(app, &fl);
    lpflDst = LpflFromId(app, rgifl[0]);
    lpflSrc = LpflFromId(app, idSrc);
    TEST_ASSERT(lpflDst != NULL);
    TEST_CHECK_(lpflDst->rgcsh[ishdef] == 32000, "destination has %d", lpflDst->rgcsh[ishdef]);
    TEST_CHECK_(lpflSrc != NULL && lpflSrc->rgcsh[ishdef] == 1000, "the 1000-ship fleet was merged");
}

// FAddScoutLeg loads a new game, puts one of player 0's first design at its
// homeworld in sel.fl, as the scanner has a selected fleet, and gives it a
// waypoint dx light years east with lFuel mg of fuel, more than its tank
// holds if need be.
static int16_t FAddScoutLeg(APPSESSION &app, const char *pszTest, int16_t dx, int32_t lFuel) {
    FLEET  *lpflDst;
    FLEET  *lpflSrc;
    ORDER  *lpord;
    int16_t ishdef;

    if (!FAddScoutPair(app, pszTest, &lpflDst, &lpflSrc, &ishdef))
        return 0;
    app.state.idPlayer = 0;
    app.state.sel.fl = *lpflDst;
    app.state.sel.fl.rgwtMin[4] = lFuel;
    lpord = &app.state.sel.fl.lpplord->rgord()[1];
    *lpord = lpord[-1];
    lpord->pt.x += dx;
    lpord->grobj = grobjOther;
    lpord->id = 1;
    app.state.sel.fl.cord = 2;
    app.state.sel.fl.lpplord->iordMac = 2;
    return 1;
}

// LFuelAtWarp returns the fuel sel.fl uses to reach waypoint 1 at iWarp.
static int32_t LFuelAtWarp(APPSESSION &app, int16_t iWarp) {
    app.state.sel.fl.lpplord->rgord()[1].iWarp = iWarp;
    return LFuelUseToWaypoint(app, &app.state.sel.fl, 1, 1);
}

// CYearsAtWarp returns the years sel.fl takes to reach waypoint 1 at iWarp.
static int16_t CYearsAtWarp(APPSESSION &app, int16_t iWarp) {
    ORDER *lpord;
    double dbl;

    lpord = app.state.sel.fl.lpplord->rgord();
    dbl = DGetDistance(lpord[0].pt.x, lpord[0].pt.y, lpord[1].pt.x, lpord[1].pt.y);
    return (int16_t)ceil(dbl / (iWarp * iWarp));
}

// CheckFastestWarp checks the warp IWarpFastestForWaypoint picks for sel.fl's
// waypoint 1: the fuel fits, no faster warp up to 9 that fits arrives
// sooner, and a slower one arrives later. It returns the warp.
static int16_t IWarpCheckFastest(APPSESSION &app, int16_t iWarpBest) {
    int32_t lFuel;
    int16_t iWarp;
    int16_t i;

    lFuel = app.state.sel.fl.rgwtMin[4];
    iWarp = IWarpFastestForWaypoint(app, &app.state.sel.fl, &app.state.sel.fl.lpplord->rgord()[1]);
    TEST_CHECK_(iWarp >= iWarpBest && iWarp <= 9, "fastest warp %d, best warp %d", iWarp, iWarpBest);
    TEST_CHECK_(LFuelAtWarp(app, iWarp) <= lFuel, "warp %d needs %d mg of %d", iWarp, LFuelAtWarp(app, iWarp), lFuel);
    for (i = iWarp + 1; i <= 9; i++) {
        TEST_CHECK_(LFuelAtWarp(app, i) > lFuel || CYearsAtWarp(app, i) == CYearsAtWarp(app, iWarp), "warp %d fits and arrives sooner than warp %d", i,
                    iWarp);
    }
    if (iWarp > 1) {
        TEST_CHECK_(CYearsAtWarp(app, iWarp - 1) > CYearsAtWarp(app, iWarp), "warp %d arrives as soon as warp %d", iWarp - 1, iWarp);
    }
    return iWarp;
}

// Alt+click waypoints: with fuel to spare the fastest useful warp arrives
// sooner than the usual one, and nothing faster arrives sooner still.
// 150 ly takes 2 years at warp 9 and 3 at warp 8.
static void test_IWarpFastestForWaypoint_plenty_of_fuel(void) {
#ifdef STARS_UI_SDL
    APPSESSION &app = ui::app;
#else
    APPSESSION &app = host::app;
#endif
    COMPATCALLBACKCONTEXTSCOPE callbackContext(&app);

    int16_t iWarpBest;
    int16_t iWarp;

    TEST_ASSERT(FAddScoutLeg(app, "IWarpFastest_plenty", 150, 1000));
    iWarpBest = IWarpBestForWaypoint(app, &app.state.sel.fl, &app.state.sel.fl.lpplord->rgord()[1]);
    iWarp = IWarpCheckFastest(app, iWarpBest);
    TEST_CHECK_(iWarp == 9, "fastest warp %d", iWarp);
    TEST_CHECK_(CYearsAtWarp(app, iWarp) < CYearsAtWarp(app, iWarpBest), "warp %d is no sooner than warp %d", iWarp, iWarpBest);
}

// With less fuel the fastest warp is held to what the tank allows: one
// short of what two warps above the ideal needs stops it one above.
static void test_IWarpFastestForWaypoint_low_fuel(void) {
#ifdef STARS_UI_SDL
    APPSESSION &app = ui::app;
#else
    APPSESSION &app = host::app;
#endif
    COMPATCALLBACKCONTEXTSCOPE callbackContext(&app);

    int16_t iWarpIdeal;
    int16_t iWarp;

    TEST_ASSERT(FAddScoutLeg(app, "IWarpFastest_low_fuel", 300, 0));
    iWarpIdeal = IFindIdealWarp(app, NULL, 0);
    TEST_ASSERT_(iWarpIdeal <= 7, "ideal warp %d", iWarpIdeal);
    app.state.sel.fl.rgwtMin[4] = LFuelAtWarp(app, iWarpIdeal + 2) - 1;
    iWarp = IWarpCheckFastest(app, iWarpIdeal);
    TEST_CHECK_(iWarp == iWarpIdeal + 1, "fastest warp %d, ideal warp %d", iWarp, iWarpIdeal);
}

static void test_jettison_log_bytes(void) {
#ifdef STARS_UI_SDL
    APPSESSION &app = ui::app;
#else
    APPSESSION &app = host::app;
#endif
    COMPATCALLBACKCONTEXTSCOPE callbackContext(&app);

    FLEET *lpflDst, *lpflSrc;
    int16_t ishdef;
    PLANET pl{};
    uint8_t wrongObject[] = {0, 0, 0, 0, 0x11};
    uint8_t rgb[10]{};

    TEST_ASSERT(FAddScoutPair(app, "jettison_log_bytes", &lpflDst, &lpflSrc, &ishdef));
    TEST_CHECK(FEnumCalcJettison(app, {}, rtLogCargoXfer32, pl, 0));
    TEST_CHECK(FEnumCalcJettison(app, std::span(wrongObject), rtLogCargoXfer8, pl, 0));
    TEST_CHECK(FEnumCalcJettison(app, std::span(wrongObject), rtLogCargoXfer16, pl, 0));
    rgb[0] = (uint8_t)lpflSrc->id; rgb[1] = (uint8_t)((uint16_t)lpflSrc->id >> 8);
    rgb[4] = 0x42; rgb[5] = 5; rgb[6] = 0x81; rgb[7] = 0x7e;
    pl.rgwtMin[0] = 1000; pl.rgwtMin[2] = 500;
    TEST_CHECK(FEnumCalcJettison(app, std::span(rgb), rtLogCargoXfer8, pl, lpflDst->id));
    TEST_CHECK(pl.rgwtMin[0] == 1127 && pl.rgwtMin[2] == 374);
    rgb[6] = 0; rgb[7] = 0x80; rgb[8] = 0xff; rgb[9] = 0x7f;
    pl.rgwtMin[0] = 1000; pl.rgwtMin[2] = 500;
    TEST_CHECK(FEnumCalcJettison(app, std::span(rgb), rtLogCargoXfer16, pl, lpflDst->id));
    TEST_CHECK(pl.rgwtMin[0] == 33768 && pl.rgwtMin[2] == -32267);
}

static void test_EstFuelUse_under_engined_freighter(void) {
#ifdef STARS_UI_SDL
    APPSESSION &app = ui::app;
#else
    APPSESSION &app = host::app;
#endif
    COMPATCALLBACKCONTEXTSCOPE callbackContext(&app);
    FLEET *lpfl, *lpflOther;
    std::int16_t ish;

    TEST_ASSERT(FAddScoutPair(app, "fuel-under-engined", &lpfl, &lpflOther, &ish));
    auto &hul = app.state.rglpshdef[0][ish].hul;
    hul = LphuldefFromId(ihuldefLargeFreighter)->hul;
    hul.rghs[0].cItem = 1;
    hul.rghs[0].iItem = iengineLongHump6;
    hul.wtEmpty += LpengineFromId(iengineLongHump6)->cMass;

    TEST_CHECK(EstFuelUse(app, lpfl, 0, 6, 333, 0) == 223108);
    lpfl->rgcsh[ish] = 2;
    TEST_CHECK(EstFuelUse(app, lpfl, 0, 6, 333, 0) == 446216);
}

static void test_EstFuelUse_large_fleet_range_matches_cost(void) {
#ifdef STARS_UI_SDL
    APPSESSION &app = ui::app;
#else
    APPSESSION &app = host::app;
#endif
    COMPATCALLBACKCONTEXTSCOPE callbackContext(&app);
    FLEET *lpfl, *lpflOther;
    std::int16_t ish;

    TEST_ASSERT(FAddScoutPair(app, "fuel-affordable-range", &lpfl, &lpflOther, &ish));
    SetRaceGrbit(&app.state.rgplr[0], ibitRaceIFE, 0);
    auto &hul = app.state.rglpshdef[0][ish].hul;
    hul = LphuldefFromId(ihuldefMediumFreighter)->hul;
    hul.rghs[0].iItem = iengineLongHump6;
    hul.wtEmpty += LpengineFromId(iengineLongHump6)->cMass;
    lpfl->rgcsh[ish] = 100;
    lpfl->rgwtMin[0] = 1;

    TEST_CHECK(EstFuelUse(app, lpfl, 0, 8, 20, 0) == 5176);
    lpfl->rgwtMin[4] = 5175;
    TEST_CHECK(EstFuelUse(app, lpfl, 0, 8, -1, 1) == 19);
    lpfl->rgwtMin[4] = 5176;
    TEST_CHECK(EstFuelUse(app, lpfl, 0, 8, -1, 1) == 20);
}

static void test_LFuelUseToWaypoint_large_quotes(void) {
#ifdef STARS_UI_SDL
    APPSESSION &app = ui::app;
#else
    APPSESSION &app = host::app;
#endif
    COMPATCALLBACKCONTEXTSCOPE callbackContext(&app);
    FLEET *lpfl, *lpflOther;
    std::int16_t ish;
    constexpr auto lQuoteMax = std::numeric_limits<std::int32_t>::max();
    constexpr std::int16_t ishTender = 13;

    TEST_ASSERT(FAddScoutPair(app, "large-route-fuel", &lpfl, &lpflOther, &ish));
    app.state.idPlayer = 0;
    SetRaceGrbit(&app.state.rgplr[0], ibitRaceIFE, 0);
    auto &hul = app.state.rglpshdef[0][ish].hul;
    hul = LphuldefFromId(ihuldefLargeFreighter)->hul;
    hul.rghs[0].cItem = 1;
    hul.rghs[0].iItem = iengineLongHump6;
    hul.wtEmpty += LpengineFromId(iengineLongHump6)->cMass;
    auto &hulTender = app.state.rglpshdef[0][ishTender].hul;
    hulTender = LphuldefFromId(ihuldefFuelTransport)->hul;
    hulTender.rghs[0].iItem = iengineInterspace10;
    hulTender.wtEmpty += LpengineFromId(iengineInterspace10)->cMass;
    lpfl->cord = 3;
    lpfl->lpplord->iordMac = 3;
    auto *lpord = lpfl->lpplord->rgord();
    for (std::int16_t i = 1; i < lpfl->cord; ++i) {
        lpord[i] = {};
        lpord[i].pt = {static_cast<std::int16_t>(lpfl->pt.x + 333 * i), lpfl->pt.y};
        lpord[i].grobj = grobjOther;
        lpord[i].iWarp = 6;
    }

    TEST_CASE("multiple years with a fuel tender");
    lpfl->rgcsh[ish] = 10000;
    lpfl->rgcsh[ishTender] = 1;
    TEST_ASSERT(EstFuelUse(app, lpfl, 0, 6, 333, 0) == lQuoteMax);
    TEST_CHECK(LFuelUseToWaypoint(app, lpfl, 1, 1) == lQuoteMax);

    TEST_CASE("two representable legs with a larger total");
    lpfl->rgcsh[ish] = 5000;
    lpfl->rgcsh[ishTender] = 0;
    const auto lLeg = LFuelUseToWaypoint(app, lpfl, 1, 1);
    TEST_ASSERT(lQuoteMax / 2 < lLeg && lLeg < lQuoteMax);
    TEST_CHECK(LFuelUseToWaypoint(app, lpfl, 2, 1) == lQuoteMax);
}

static void test_stargate_envelope(void) {
#ifdef STARS_UI_SDL
    APPSESSION &app = ui::app;
#else
    APPSESSION &app = host::app;
#endif
    COMPATCALLBACKCONTEXTSCOPE callbackContext(&app);
    constexpr int gate = ispecialSBStargate100250;
    constexpr int any = ispecialSBStargateAnyAny;
    // Each endpoint applies its mass limit. Only the departure gate sets the range.
    struct Example { int16_t src, dst, distance, mass, status, damage; };
    constexpr Example cases[] = {
        {gate, gate, 250, 100, 1, 0}, {gate, any, 750, 100, 1, 50},
        {gate, any, 250, 300, 1, 50}, {any, gate, 250, 300, 1, 50},
        {gate, gate, 250, 300, 1, 75}, {gate, gate, 750, 300, 1, 87},
        {gate, any, 1250, 100, 0, 100}, {gate, any, 1251, 100, -1, -1},
        {gate, any, 250, 500, 0, 100}, {any, gate, 250, 500, 0, 100},
        {gate, any, 250, 501, -2, -1}, {any, gate, 250, 501, -2, -1},
        {any, any, 2000, 2000, 1, 0},
    };
    TEST_ASSERT(FStarsTestInit(app));
    for (const auto &c : cases) {
        const auto damage = MdCalcStargateDamage(app, c.src, c.dst, c.distance, c.mass);
        TEST_CASE_("src=%d dst=%d distance=%d mass=%d", c.src, c.dst, c.distance, c.mass);
        TEST_CHECK(damage.status == c.status);
        TEST_CHECK(damage.pctDmg.value_or(-1) == c.damage);
    }
}

static void test_stargate_fleet(void) {
#ifdef STARS_UI_SDL
    APPSESSION &app = ui::app;
#else
    APPSESSION &app = host::app;
#endif
    COMPATCALLBACKCONTEXTSCOPE callbackContext(&app);
    FLEET *lpfl;
    FLEET *lpflOther;
    int16_t ishdef;
    constexpr int gate = ispecialSBStargate100250;
    TEST_ASSERT(FAddScoutPair(app, "gate_fleet", &lpfl, &lpflOther, &ishdef));
    TEST_ASSERT(lpfl && lpflOther);
    lpfl->lpplord->rgord()[1] = lpfl->lpplord->rgord()[0];
    lpfl->cord = lpfl->lpplord->iordMac = 2;
    lpfl->rgcsh[ishdef] = 100;
    app.state.rglpshdef[0][ishdef].hul.wtEmpty = 80;
    TEST_CHECK(!FStargateJump(app, lpfl, gate, gate, 1251));
    TEST_CHECK(!lpfl->fDead && lpfl->rgcsh[ishdef] == 100);
    TEST_CHECK(FStargateJump(app, lpfl, gate, gate, 250));
    TEST_CHECK(lpfl->rgcsh[ishdef] == 100 && lpfl->rgdv[ishdef].dp == 0);
    app.state.rglpshdef[0][ishdef].hul.wtEmpty = 501;
    TEST_CHECK(!FStargateJump(app, lpfl, gate, gate, 250));
    TEST_CHECK(!lpfl->fDead && lpfl->rgcsh[ishdef] == 100);
    app.state.rglpshdef[0][ishdef].hul.wtEmpty = 100;
    TEST_CHECK(FStargateJump(app, lpfl, gate, gate, 750));
    TEST_CHECK(!lpfl->fDead && lpfl->fNoHeal && lpfl->rgcsh[ishdef] > 0);
    TEST_CHECK(lpfl->rgcsh[ishdef] <= 100 && lpfl->rgdv[ishdef].pctDp() > 0);
    TEST_CHECK(!FStargateJump(app, lpfl, gate, gate, 1250));
    TEST_CHECK(lpfl->fDead);
}

TEST_LIST = {{"jettison preserves signed log quantities and lookup read paths", test_jettison_log_bytes},
             {"EstFuelUse uses the actual fuel quote when finding range", test_EstFuelUse_large_fleet_range_matches_cost},
             {"EstFuelUse applies the under-engine penalty to a single light ship", test_EstFuelUse_under_engined_freighter},
             {"LFuelUseToWaypoint saturates large quotes across years and legs", test_LFuelUseToWaypoint_large_quotes},
             {"stargate mass and range envelope", test_stargate_envelope},
             {"stargate refusal, transit, damage and destruction", test_stargate_fleet},
             {"fleet ID log bytes preserve order, duplicates and prefix length", test_fleet_id_log_bytes},
             {"ship-transfer log bytes retain signed quantities and lookup order", test_ship_transfer_log_bytes},
             {"Merge2Fleets keeps no-heal", test_Merge2Fleets_keeps_no_heal},
             {"Merge2Fleets caps ship counts", test_Merge2Fleets_caps_ship_count},
             {"FFleetMergeAll keeps a fleet that would overflow", test_FFleetMergeAll_keeps_overflow_fleet},
             {"IWarpFastestForWaypoint with plenty of fuel", test_IWarpFastestForWaypoint_plenty_of_fuel},
             {"IWarpFastestForWaypoint with little fuel", test_IWarpFastestForWaypoint_low_fuel},
             {NULL, NULL}};
