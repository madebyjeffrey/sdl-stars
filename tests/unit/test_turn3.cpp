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

#include <string>

// IshColonyDesign returns iPlr's first design carrying a colonization
// module and that module's slot in *ihs, or -1.
static int16_t IshColonyDesign(APPSESSION &app, int16_t iPlr, int16_t *ihs) {
    int16_t ish;
    int16_t j;
    HUL    *lphul;

    for (ish = 0; ish < 16; ish++) {
        if (app.state.rglpshdef[iPlr][ish].fFree)
            continue;
        lphul = &app.state.rglpshdef[iPlr][ish].hul;
        for (j = 0; j < lphul->chs; j++) {
            if (lphul->rghs[j].grhst == hstSpecialM && lphul->rghs[j].iItem == ispecialMColonizationModule && lphul->rghs[j].cItem > 0) {
                *ihs = j;
                return ish;
            }
        }
    }
    return -1;
}

// FColonizeWith sends one ship of player 0's colony design, with its module
// count set to cModule, to colonize an empty planet with 100 kT of
// colonists, generates the turn, and reports whether player 0 owns the
// planet afterwards.
static int16_t FColonizeWith(APPSESSION &app, const char *pszTest, int16_t cModule) {
    char    szDir[cbTestPath];
    int16_t ish;
    int16_t ishNew;
    int16_t ihs;
    int16_t idPlanet;
    int16_t i;
    FLEET  *lpfl;
    ORDER  *lpord;

    TEST_ASSERT(FStarsTestInit(app));
    TEST_ASSERT(FStarsTestDir(pszTest, szDir, sizeof(szDir)));
    TEST_ASSERT(FStarsTestNewGame(app, szDir, 12345, NULL, 0));
    TEST_ASSERT(FStarsTestLoadHost(app));

    ish = IshColonyDesign(app, 0, &ihs);
    TEST_ASSERT(ish >= 0);
    for (ishNew = 0; ishNew < 16 && !app.state.rglpshdef[0][ishNew].fFree; ishNew++) {
    }
    TEST_ASSERT(ishNew < 16);
    app.state.rglpshdef[0][ishNew] = app.state.rglpshdef[0][ish];
    app.state.rglpshdef[0][ishNew].ishdef = ishNew;
    app.state.rglpshdef[0][ishNew].cExist = 0;
    app.state.rglpshdef[0][ishNew].cBuilt = 0;
    app.state.rglpshdef[0][ishNew].hul.rghs[ihs].cItem = cModule;

    for (idPlanet = -1, i = 0; i < app.state.cPlanet; i++) {
        if (app.state.lpPlanets[i].iPlayer == iplrNone) {
            idPlanet = app.state.lpPlanets[i].id;
            break;
        }
    }
    TEST_ASSERT(idPlanet >= 0);
    lpfl = LpflStarsTestAddFleet(app, 0, idPlanet, ishNew, 1);
    lpfl->rgwtMin[3] = 100;
    lpord = &lpfl->lpplord->rgord()[0];
    lpord->grTask = grTaskColonize;
    lpord->fValidTask = 1;
    TEST_ASSERT(FStarsTestSaveHost(app));

    TEST_ASSERT(FStarsTestGenerate(app));
    TEST_ASSERT(FStarsTestLoadHost(app));
    return app.state.lpPlanets[idPlanet].iPlayer == 0;
}

static void test_colonize(void) {
#ifdef STARS_UI_SDL
    APPSESSION &app = ui::app;
#else
    APPSESSION &app = host::app;
#endif
    COMPATCALLBACKCONTEXTSCOPE callbackContext(&app);
 TEST_CHECK(FColonizeWith(app, "colonize", 1)); }

// Colonization module check: the colonize task accepted a slot recorded as
// a colonization module even when it held none (cItem 0).
static void test_colonize_needs_module(void) {
#ifdef STARS_UI_SDL
    APPSESSION &app = ui::app;
#else
    APPSESSION &app = host::app;
#endif
    COMPATCALLBACKCONTEXTSCOPE callbackContext(&app);
 TEST_CHECK(!FColonizeWith(app, "colonize_needs_module", 0)); }

static void test_DropColonists_uses_runner_up(void) {
#ifdef STARS_UI_SDL
    APPSESSION &app = ui::app;
#else
    APPSESSION &app = host::app;
#endif
    COMPATCALLBACKCONTEXTSCOPE callbackContext(&app);
    char szDir[cbTestPath];
    int16_t idPlanet = 0;
    int16_t ihs;
    int16_t ish;
    // Each landing amount is in kT. The weakest force never determines casualties.
    const struct {
        int16_t rgcColonists[3];
        int16_t iplrWinner;
        int16_t cSurvivors;
    } rgCases[] = {
        {{25, 20, 10}, 0, 4},
        {{25, 10, 20}, 0, 4},
        {{20, 25, 10}, 1, 4},
        {{10, 25, 20}, 1, 4},
        {{20, 10, 25}, 2, 4},
        {{10, 20, 25}, 2, 4},
        {{20, 20, 25}, 2, 4},
        {{25, 20, 25}, iplrNone, 0},
    };
    int16_t rgidPlanet[std::size(rgCases)];

    TEST_ASSERT(FStarsTestInit(app));
    TEST_ASSERT(FStarsTestDir("simultaneous-colonization", szDir, sizeof(szDir)));
    const std::string szRace = std::string(szDir) + szDirSep + "human.r1";
    const char *rgszPlayer[] = {szRace.c_str(), szRace.c_str()};
    TEST_ASSERT(FStarsTestNewGame(app, szDir, 12345, rgszPlayer, 2));
    TEST_ASSERT(FStarsTestLoadHost(app));

    for (size_t i = 0; i < std::size(rgCases); i++) {
        while (idPlanet < app.state.cPlanet && app.state.lpPlanets[idPlanet].iPlayer != iplrNone) {
            idPlanet++;
        }
        TEST_ASSERT(idPlanet < app.state.cPlanet);
        rgidPlanet[i] = idPlanet;
        std::ranges::fill(app.state.lpPlanets[idPlanet].rgEnvVar, 50);
        for (int16_t iplr = 0; iplr < 3; iplr++) {
            ish = IshColonyDesign(app, iplr, &ihs);
            TEST_ASSERT(ish >= 0);
            auto *lpfl = LpflStarsTestAddFleet(app, iplr, idPlanet, ish, 1);
            lpfl->rgwtMin[3] = rgCases[i].rgcColonists[iplr];
            auto &ord = lpfl->lpplord->rgord()[0];
            ord.grTask = grTaskColonize;
            ord.fValidTask = 1;
        }
        idPlanet++;
    }
    TEST_ASSERT(FStarsTestSaveHost(app));
    TEST_ASSERT(FStarsTestGenerate(app));
    TEST_ASSERT(FStarsTestLoadHost(app));
    for (size_t i = 0; i < std::size(rgCases); i++) {
        const auto &pl = app.state.lpPlanets[rgidPlanet[i]];
        const auto &test = rgCases[i];
        TEST_CASE_("landing forces %d, %d, %d", test.rgcColonists[0], test.rgcColonists[1], test.rgcColonists[2]);
        TEST_CHECK(pl.iPlayer == test.iplrWinner);
        TEST_CHECK_(pl.rgwtMin[3] == test.cSurvivors, "%ld kT survived, expected %d", (long)pl.rgwtMin[3], test.cSurvivors);
    }

    for (int16_t iplr = 0; iplr < 3; iplr++) {
        TEST_ASSERT(FStarsTestLoadPlayer(app, iplr));
        for (size_t i = 0; i < std::size(rgCases); i++) {
            if (rgCases[i].iplrWinner == iplr) {
                const auto *lppl = LpplFromId(app, rgidPlanet[i]);
                TEST_ASSERT(lppl);
                TEST_CASE_("player %d's turn, planet %d", iplr, rgidPlanet[i]);
                TEST_CHECK(lppl->iPlayer == iplr);
                TEST_CHECK_(lppl->rgwtMin[3] == rgCases[i].cSurvivors, "%ld kT survived, expected %d",
                            (long)lppl->rgwtMin[3], rgCases[i].cSurvivors);
            }
        }
    }
}

// WtStealFromAiHomeworld puts a player-0 freighter carrying a Robber Baron
// scanner at player 1's
// homeworld with an order to load 10 kT of item j there, generates the turn,
// and returns what the ship carries of item j afterwards.
static int32_t WtStealFromAiHomeworld(APPSESSION &app, const char *pszTest, int16_t j) {
    char        szDir[cbTestPath];
    const char *rgszAi[] = {"#1 4"};
    int16_t     ish;
    int16_t     ishNew;
    int16_t     ihs;
    int16_t     ifl;
    int16_t     idfl;
    PLANET     *lppl;
    FLEET      *lpfl;
    ORDER      *lpord;

    TEST_ASSERT(FStarsTestInit(app));
    TEST_ASSERT(FStarsTestDir(pszTest, szDir, sizeof(szDir)));
    TEST_ASSERT(FStarsTestNewGame(app, szDir, 12345, rgszAi, 1));
    TEST_ASSERT(FStarsTestLoadHost(app));
    lppl = LpplStarsTestHomeworld(app, 1);
    TEST_ASSERT(lppl != NULL && lppl->rgwtMin[j] > 10);

    ish = IshColonyDesign(app, 0, &ihs);
    TEST_ASSERT(ish >= 0);
    for (ishNew = 0; ishNew < 16 && !app.state.rglpshdef[0][ishNew].fFree; ishNew++) {
    }
    TEST_ASSERT(ishNew < 16);
    // A Medium Freighter with the colony ship's engine and a Robber Baron
    // scanner in its scanner/special slot.
    app.state.rglpshdef[0][ishNew] = app.state.rglpshdef[0][ish];
    app.state.rglpshdef[0][ishNew].ishdef = ishNew;
    app.state.rglpshdef[0][ishNew].cExist = 0;
    app.state.rglpshdef[0][ishNew].cBuilt = 0;
    app.state.rglpshdef[0][ishNew].hul = LphuldefFromId(ihuldefMediumFreighter)->hul;
    app.state.rglpshdef[0][ishNew].hul.rghs[0] = app.state.rglpshdef[0][ish].hul.rghs[0];
    app.state.rglpshdef[0][ishNew].hul.rghs[1].grhst = hstScanner;
    app.state.rglpshdef[0][ishNew].hul.rghs[1].iItem = iscannerRobberBaronScanner;
    app.state.rglpshdef[0][ishNew].hul.rghs[1].cItem = 1;
    app.state.rglpshdef[0][ishNew].hul.rghs[2].cItem = 0;

    lpfl = LpflStarsTestAddFleet(app, 0, lppl->id, ishNew, 1);
    idfl = lpfl->id;
    lpord = &lpfl->lpplord->rgord()[0];
    lpord->grTask = grTaskXfer;
    lpord->fValidTask = 1;
    lpord->txp.rgia[j].SetIAction(iActionLoadExact);
    lpord->txp.rgia[j].SetCQuan(10);
    TEST_ASSERT(FStarsTestSaveHost(app));

    TEST_ASSERT(FStarsTestGenerate(app));
    TEST_ASSERT(FStarsTestLoadHost(app));
    for (ifl = 0; ifl < app.state.cFleet && app.state.rglpfl[ifl]; ifl++) {
        if (app.state.rglpfl[ifl]->iPlayer == 0 && app.state.rglpfl[ifl]->id == idfl)
            return app.state.rglpfl[ifl]->rgwtMin[j];
    }
    TEST_ASSERT_(0, "stealing fleet is gone");
    return -1;
}

// A Robber Baron scanner steals minerals from an enemy planet.
static void test_steal_minerals(void) {
#ifdef STARS_UI_SDL
    APPSESSION &app = ui::app;
#else
    APPSESSION &app = host::app;
#endif
    COMPATCALLBACKCONTEXTSCOPE callbackContext(&app);

    int32_t wt;

    wt = WtStealFromAiHomeworld(app, "steal_minerals", 0);
    TEST_CHECK_(wt == 10, "ironium %ld", (long)wt);
}

// SS pop steal: a waypoint order loaded colonists from a planet it could
// only rob. The binary has "attempted to shanghai colonists ... The attempt
// was unsuccessful" (and the same for fuel) but never sent it.
static void test_steal_colonists_refused(void) {
#ifdef STARS_UI_SDL
    APPSESSION &app = ui::app;
#else
    APPSESSION &app = host::app;
#endif
    COMPATCALLBACKCONTEXTSCOPE callbackContext(&app);

    int32_t wt;

    wt = WtStealFromAiHomeworld(app, "steal_colonists_refused", 3);
    TEST_CHECK_(wt == 0, "colonists %ld kT", (long)wt);
}

static void test_optimal_fuel_loads_next_leg(void) {
#ifdef STARS_UI_SDL
    APPSESSION &app = ui::app;
#else
    APPSESSION &app = host::app;
#endif
    COMPATCALLBACKCONTEXTSCOPE callbackContext(&app);
    char szDir[cbTestPath];

    TEST_ASSERT(FStarsTestInit(app));
    TEST_ASSERT(FStarsTestDir("optimal_fuel_loads_next_leg", szDir, sizeof(szDir)));
    TEST_ASSERT(FStarsTestNewGame(app, szDir, 12345, nullptr, 0));
    TEST_ASSERT(FStarsTestLoadHost(app));
    PLANET *home = LpplStarsTestHomeworld(app, 0);
    TEST_ASSERT(home);
    int16_t moduleSlot;
    const int16_t design = IshColonyDesign(app, 0, &moduleSlot);
    TEST_ASSERT(design >= 0);

    FLEET *receiver = LpflStarsTestAddFleet(app, 0, idPlanetDeepSpace, design, 1);
    FLEET *donor = LpflStarsTestAddFleet(app, 0, idPlanetDeepSpace, design, 1);
    TEST_ASSERT(receiver && donor);
    receiver->pt = app.state.rgptPlan[home->id];
    receiver->pt.y += 1;
    donor->pt = receiver->pt;
    ORDER *orders = receiver->lpplord->rgord();
    orders[0].pt = donor->lpplord->rgord()[0].pt = receiver->pt;
    orders[0].grobj = grobjFleet;
    orders[0].id = donor->id;
    orders[0].grTask = grTaskXfer;
    orders[0].txp.rgia[4].SetIAction(iActionLoadDunnage);
    receiver->cord = receiver->lpplord->iordMac = 2;
    orders[1] = {};
    orders[1].grobj = grobjOther;
    orders[1].iWarp = 8;
    orders[1].pt = receiver->pt;
    orders[1].pt.x += 20;

    const int32_t required = EstFuelUse(app, receiver, 0, -1, -1, 0);
    TEST_ASSERT(required > 1 && required + 10 <= LGetFleetStat(app, donor, 1));
    donor->rgwtMin[4] = required - 1;

    SatisfyOrders(app, 2);

    TEST_CHECK(receiver->rgwtMin[4] == required - 1);
    TEST_CHECK(donor->rgwtMin[4] == 0);
    TEST_CHECK(orders[0].grTask == grTaskXfer);
    TEST_CHECK(orders[0].txp.rgia[4].iAction() == iActionLoadDunnage);

    donor->rgwtMin[4] = 10;
    donor->pt.x += 1;
    SatisfyOrders(app, 2);
    TEST_CHECK(receiver->rgwtMin[4] == required - 1);
    TEST_CHECK(donor->rgwtMin[4] == 10);
    TEST_CHECK(orders[0].grTask == grTaskXfer);

    donor->pt = receiver->pt;
    SatisfyOrders(app, 2);

    TEST_CHECK(receiver->rgwtMin[4] == required);
    TEST_CHECK(donor->rgwtMin[4] == 9);
    TEST_CHECK(orders[0].grTask == grTaskNone);
}

static void test_pending_transport_keeps_named_supplier(void) {
#ifdef STARS_UI_SDL
    APPSESSION &app = ui::app;
#else
    APPSESSION &app = host::app;
#endif
    COMPATCALLBACKCONTEXTSCOPE callbackContext(&app);
    char szDir[cbTestPath];

    TEST_ASSERT(FStarsTestInit(app));
    TEST_ASSERT(FStarsTestDir("pending_transport_keeps_named_supplier", szDir, sizeof(szDir)));
    TEST_ASSERT(FStarsTestNewGame(app, szDir, 12345, nullptr, 0));
    TEST_ASSERT(FStarsTestLoadHost(app));
    PLANET *home = LpplStarsTestHomeworld(app, 0);
    TEST_ASSERT(home && home->rgwtMin[0] > 10);
    int16_t moduleSlot;
    const int16_t design = IshColonyDesign(app, 0, &moduleSlot);
    TEST_ASSERT(design >= 0);

    FLEET *receiver = LpflStarsTestAddFleet(app, 0, home->id, design, 1);
    FLEET *supplier = LpflStarsTestAddFleet(app, 0, home->id, design, 1);
    const int16_t receiverId = receiver->id;
    const int16_t supplierId = supplier->id;
    const POINT16 start = receiver->pt;
    supplier->rgwtMin[0] = 6;
    ORDER *orders = receiver->lpplord->rgord();
    orders[0].grobj = grobjFleet;
    orders[0].id = supplierId;
    orders[0].grTask = grTaskXfer;
    orders[0].txp.rgia[0].SetIAction(iActionWaitPercent);
    orders[0].txp.rgia[0].SetCQuan(100);
    receiver->cord = receiver->lpplord->iordMac = 2;
    orders[1] = {};
    orders[1].grobj = grobjOther;
    orders[1].iWarp = 4;
    orders[1].pt = start;
    orders[1].pt.x += 12;

    TEST_ASSERT(FStarsTestSaveHost(app));
    for (int year = 0; year < 2; ++year) {
        TEST_ASSERT(FStarsTestGenerate(app));
        TEST_ASSERT(FStarsTestLoadHost(app));
        receiver = LpflFromId(app, receiverId);
        supplier = LpflFromId(app, supplierId);
        TEST_ASSERT(receiver && supplier);
        TEST_CHECK(receiver->rgwtMin[0] == 6);
        TEST_CHECK(supplier->rgwtMin[0] == 0);
        TEST_CHECK(receiver->pt.x == start.x && receiver->pt.y == start.y);
        const ORDER &pending = receiver->lpplord->rgord()[0];
        TEST_CHECK(pending.grobj == grobjFleet);
        TEST_CHECK(pending.id == supplierId);
        TEST_CHECK(pending.grTask == grTaskXfer);
    }

    // Removing the freighter's onward leg must leave only its transfer task.
    // Refilling the supplier and sending it away must not make the freighter follow.
    receiver->cord = receiver->lpplord->iordMac = 1;
    const int32_t hold = LGetFleetStat(app, receiver, 2);
    supplier->rgwtMin[0] = hold - receiver->rgwtMin[0];
    supplier->lpplord = LpplReAlloc(app, supplier->lpplord, 2);
    supplier->cord = supplier->lpplord->iordMac = 2;
    ORDER &departure = supplier->lpplord->rgord()[1];
    departure = {};
    departure.grobj = grobjOther;
    departure.iWarp = 4;
    departure.pt = start;
    departure.pt.x += 12;
    const POINT16 destination = departure.pt;
    receiver->rgwtMin[4] = LGetFleetStat(app, receiver, 1);
    supplier->rgwtMin[4] = LGetFleetStat(app, supplier, 1);

    TEST_ASSERT(FStarsTestSaveHost(app));
    TEST_ASSERT(FStarsTestGenerate(app));
    TEST_ASSERT(FStarsTestLoadHost(app));
    receiver = LpflFromId(app, receiverId);
    supplier = LpflFromId(app, supplierId);
    TEST_ASSERT(receiver && supplier);
    TEST_CHECK(receiver->rgwtMin[0] == hold);
    TEST_CHECK(receiver->cord == 1);
    TEST_CHECK(receiver->pt.x == start.x && receiver->pt.y == start.y);
    TEST_CHECK(receiver->lpplord->rgord()[0].grTask == grTaskNone);
    TEST_CHECK(receiver->lpplord->rgord()[0].grobj == grobjPlanet);
    TEST_CHECK(supplier->pt.x == destination.x && supplier->pt.y == destination.y);
}

static void test_transport_rejects_destroyed_supplier(void) {
#ifdef STARS_UI_SDL
    APPSESSION &app = ui::app;
#else
    APPSESSION &app = host::app;
#endif
    COMPATCALLBACKCONTEXTSCOPE callbackContext(&app);
    char szDir[cbTestPath];

    TEST_ASSERT(FStarsTestInit(app));
    TEST_ASSERT(FStarsTestDir("transport_rejects_destroyed_supplier", szDir, sizeof(szDir)));
    TEST_ASSERT(FStarsTestNewGame(app, szDir, 12345, nullptr, 0));
    TEST_ASSERT(FStarsTestLoadHost(app));
    const PLANET *home = LpplStarsTestHomeworld(app, 0);
    TEST_ASSERT(home);
    int16_t moduleSlot;
    const int16_t design = IshColonyDesign(app, 0, &moduleSlot);
    TEST_ASSERT(design >= 0);

    FLEET *supplier = LpflStarsTestAddFleet(app, 0, home->id, design, 1);
    FLEET *receiver = LpflStarsTestAddFleet(app, 0, home->id, design, 1);
    supplier->fDead = 1;
    supplier->rgwtMin[0] = 10;
    receiver->rgwtMin[0] = 12;
    ORDER &order = receiver->lpplord->rgord()[0];
    order.grobj = grobjFleet;
    order.id = supplier->id;
    order.grTask = grTaskXfer;
    order.txp.rgia[0].SetIAction(iActionLoadExact);
    order.txp.rgia[0].SetCQuan(10);

    SatisfyOrders(app, 2);

    TEST_CHECK(receiver->rgwtMin[0] == 12);
    TEST_CHECK(supplier->rgwtMin[0] == 10);
    TEST_CHECK(order.grTask == grTaskNone);
}

static void test_set_amount_after_deliveries(void) {
#ifdef STARS_UI_SDL
    APPSESSION &app = ui::app;
#else
    APPSESSION &app = host::app;
#endif
    COMPATCALLBACKCONTEXTSCOPE callbackContext(&app);
    char szDir[cbTestPath];
    int16_t ihs;

    const struct {
        const char *pszName;
        const char *pszDir;
        bool fLate;
        int32_t wtInitial;
        bool fChain = false;
        bool fPrimaryFirst = false;
        bool fWait = false;
        bool fCycle = false;
    } rgCase[] = {{"lower-ID suppliers", "set_amount_early", false, 0},
                  {"higher-ID suppliers", "set_amount_late", true, 0},
                  {"another delivery after a Set Amount unload", "set_amount_preloaded", true, 6},
                  {"chain with the primary departing fleet first", "set_amount_chain_first", true, 4, true, true},
                  {"chain with the primary departing fleet last", "set_amount_chain_last", true, 4, true},
                  {"cycle without spare capacity at the requested amounts", "set_amount_cycle", true, 4, true, true, false, true},
                  {"Set Amount unload completes alongside a pending Wait", "set_amount_wait", true, 6, false, false, true}};
    for (const auto &[pszName, pszDir, fLate, wtInitial, fChain, fPrimaryFirst, fWait, fCycle] : rgCase) {
        TEST_CASE(pszName);
        TEST_ASSERT(FStarsTestInit(app));
        TEST_ASSERT(FStarsTestDir(pszDir, szDir, sizeof(szDir)));
        TEST_ASSERT(FStarsTestNewGame(app, szDir, 12345, nullptr, 0));
        TEST_ASSERT(FStarsTestLoadHost(app));
        const PLANET *lppl = LpplStarsTestHomeworld(app, 0);
        TEST_ASSERT(lppl);
        const int16_t ish = IshColonyDesign(app, 0, &ihs);
        TEST_ASSERT(ish >= 0);

        FLEET *rglpfl[5];
        for (FLEET *&lpfl : rglpfl) {
            lpfl = LpflStarsTestAddFleet(app, 0, idPlanetDeepSpace, ish, 1);
            TEST_ASSERT(lpfl);
        }
        const POINT16 pt = {static_cast<int16_t>(app.state.rgptPlan[lppl->id].x + 31), app.state.rgptPlan[lppl->id].y};
        for (FLEET *lpfl : rglpfl) {
            lpfl->pt = pt;
            lpfl->lpplord->rgord()[0].pt = pt;
            lpfl->rgwtMin[4] = LGetFleetStat(app, lpfl, 1);
        }
        FLEET *lpfl = rglpfl[fPrimaryFirst ? 1 : 2];
        FLEET *lpflDepot = rglpfl[fLate ? 0 : 4];
        FLEET *lpflRelay = fChain ? rglpfl[fPrimaryFirst ? 2 : 1] : lpfl;
        FLEET *rglpflSupply[] = {rglpfl[fLate ? 3 : 0], rglpfl[fLate ? 4 : 1]};
        const int16_t idFleet = lpfl->id;
        const int16_t idDepot = lpflDepot->id;
        const int16_t idRelay = lpflRelay->id;
        const int16_t rgidSupply[] = {rglpflSupply[0]->id, rglpflSupply[1]->id};

        lpfl->lpplord = LpplReAlloc(app, lpfl->lpplord, 2);
        TEST_ASSERT(lpfl->lpplord);
        lpfl->cord = lpfl->lpplord->iordMac = 2;
        ORDER *lpord = lpfl->lpplord->rgord();
        lpord[0].grobj = grobjFleet;
        lpord[0].id = fCycle ? idRelay : idDepot;
        lpord[0].grTask = grTaskXfer;
        lpord[0].txp.rgia[0].SetIAction(iActionSetAmount);
        lpord[0].txp.rgia[0].SetCQuan(4);
        if (fWait) {
            lpord[0].txp.rgia[1].SetIAction(iActionWaitPercent);
            lpord[0].txp.rgia[1].SetCQuan(100);
        }
        lpord[1] = {};
        lpord[1].grobj = grobjOther;
        lpord[1].iWarp = 4;
        lpord[1].pt = pt;
        lpord[1].pt.x += 8;
        const POINT16 ptDest = lpord[1].pt;

        lpfl->rgwtMin[0] = wtInitial;
        if (fChain) {
            lpflRelay->rgwtMin[0] = 4;
            ORDER &ord = lpflRelay->lpplord->rgord()[0];
            ord.grobj = grobjFleet;
            ord.id = idFleet;
            ord.grTask = grTaskXfer;
            ord.txp.rgia[0].SetIAction(iActionSetAmount);
            ord.txp.rgia[0].SetCQuan(4);
        }
        TEST_ASSERT(GetCargoFree(app, lpflRelay) >= 8);
        for (FLEET *lpflSupply : rglpflSupply) {
            lpflSupply->rgwtMin[0] = 5;
            ORDER &ord = lpflSupply->lpplord->rgord()[0];
            ord.grobj = grobjFleet;
            ord.id = idRelay;
            ord.grTask = grTaskXfer;
            ord.txp.rgia[0].SetIAction(iActionUnloadExact);
            ord.txp.rgia[0].SetCQuan(4);
        }
        TEST_ASSERT(FStarsTestSaveHost(app));
        TEST_ASSERT(FStarsTestGenerate(app));
        TEST_ASSERT(FStarsTestLoadHost(app));
        for (const bool fPlayerTurn : {false, true}) {
            if (fPlayerTurn) {
                TEST_ASSERT(FStarsTestLoadPlayer(app, 0));
            }
            lpfl = LpflFromId(app, idFleet);
            lpflDepot = LpflFromId(app, idDepot);
            TEST_ASSERT(lpfl && lpflDepot);
            TEST_CHECK(lpfl->pt.x == (fWait ? pt.x : ptDest.x) && lpfl->pt.y == ptDest.y);
            if (fCycle) {
                TEST_CHECK(lpflDepot->rgwtMin[0] == 0);
            } else {
                TEST_CHECK_(lpfl->rgwtMin[0] == 4, "departing fleet has %d kT", lpfl->rgwtMin[0]);
                TEST_CHECK_(lpflDepot->rgwtMin[0] == 4 + wtInitial, "depot has %d kT", lpflDepot->rgwtMin[0]);
            }
            if (fChain) {
                lpflRelay = LpflFromId(app, idRelay);
                TEST_ASSERT(lpflRelay);
                if (fCycle) {
                    TEST_CHECK(lpflRelay->rgwtMin[0] + lpfl->rgwtMin[0] == 16);
                } else {
                    TEST_CHECK(lpflRelay->rgwtMin[0] == 4);
                }
            }
            if (fWait) {
                const ORDER &ord = lpfl->lpplord->rgord()[0];
                TEST_CHECK(ord.grTask == grTaskXfer);
                TEST_CHECK(ord.txp.rgia[0].iAction() == iActionNone);
                TEST_CHECK(ord.txp.rgia[1].iAction() == iActionWaitPercent);
            }
            for (const int16_t idSupply : rgidSupply) {
                FLEET *lpflSupply = LpflFromId(app, idSupply);
                TEST_ASSERT(lpflSupply);
                TEST_CHECK(lpflSupply->rgwtMin[0] == 1);
            }
        }
    }
}

static void test_mining_supplier_loads_fleet_and_surface(void) {
#ifdef STARS_UI_SDL
    APPSESSION &app = ui::app;
#else
    APPSESSION &app = host::app;
#endif
    COMPATCALLBACKCONTEXTSCOPE callbackContext(&app);
    char szDir[cbTestPath];

    TEST_ASSERT(FStarsTestInit(app));
    TEST_ASSERT(FStarsTestDir("mining_supplier_loads_fleet_and_surface", szDir, sizeof(szDir)));
    TEST_ASSERT(FStarsTestNewGame(app, szDir, 12345, nullptr, 0));
    TEST_ASSERT(FStarsTestLoadHost(app));
    PLANET *home = LpplStarsTestHomeworld(app, 0);
    TEST_ASSERT(home);
    int16_t moduleSlot;
    const int16_t design = IshColonyDesign(app, 0, &moduleSlot);
    TEST_ASSERT(design >= 0);
    int16_t miningDesign = 0;
    while (miningDesign < 16 && !app.state.rglpshdef[0][miningDesign].fFree)
        ++miningDesign;
    TEST_ASSERT(miningDesign < 16);
    SHDEF &miner = app.state.rglpshdef[0][miningDesign];
    miner = app.state.rglpshdef[0][design];
    miner.ishdef = miningDesign;
    miner.cExist = miner.cBuilt = 0;
    miner.hul.rghs[moduleSlot].grhst = hstMining;
    miner.hul.rghs[moduleSlot].iItem = iminingRoboMidgetMiner;
    miner.hul.rghs[moduleSlot].cItem = 1;

    FLEET *receiver = LpflStarsTestAddFleet(app, 0, home->id, design, 1);
    FLEET *supplier = LpflStarsTestAddFleet(app, 0, home->id, miningDesign, 1);
    TEST_ASSERT(CMineFromLpfl(app, supplier) > 0);
    supplier->fHereAllTurn = 1;
    receiver->rgwtMin[0] = 6;
    supplier->rgwtMin[0] = 4;
    home->rgwtMin[0] = 0;
    ORDER &order = receiver->lpplord->rgord()[0];
    order.grobj = grobjFleet;
    order.id = supplier->id;
    order.grTask = grTaskXfer;
    order.txp.rgia[0].SetIAction(iActionLoadExact);
    order.txp.rgia[0].SetCQuan(8);

    SatisfyOrders(app, 2);

    TEST_CHECK(receiver->rgwtMin[0] == 10);
    TEST_CHECK(supplier->rgwtMin[0] == 0);
    TEST_CHECK(home->rgwtMin[0] == 0);

    const int32_t capacity = LGetFleetStat(app, receiver, 2);
    TEST_ASSERT(capacity > 14);
    supplier->rgwtMin[0] = 4;
    home->rgwtMin[0] = capacity - 14;
    order.grobj = grobjFleet;
    order.id = supplier->id;
    order.grTask = grTaskXfer;
    order.txp.rgia[0].SetIAction(iActionWaitPercent);
    order.txp.rgia[0].SetCQuan(100);

    SatisfyOrders(app, 2);

    TEST_CHECK(receiver->rgwtMin[0] == capacity);
    TEST_CHECK(supplier->rgwtMin[0] == 0);
    TEST_CHECK(home->rgwtMin[0] == 0);
    TEST_CHECK(order.grTask == grTaskNone);

    // Set Waypoint calculates its adjustment from the surface stock.
    receiver->rgwtMin[0] = 8;
    supplier->rgwtMin[0] = 12;
    home->rgwtMin[0] = 2;
    order.grobj = grobjFleet;
    order.id = supplier->id;
    order.grTask = grTaskXfer;
    order.txp.rgia[0].SetIAction(iActionSetWaypoint);
    order.txp.rgia[0].SetCQuan(10);

    SatisfyOrders(app, 1);

    TEST_CHECK(receiver->rgwtMin[0] == 0);
    TEST_CHECK(supplier->rgwtMin[0] == 20);
    TEST_CHECK(home->rgwtMin[0] == 2);
}

static void test_bulk_transport_uses_full_capacity_for_percentage(void) {
#ifdef STARS_UI_SDL
    APPSESSION &app = ui::app;
#else
    APPSESSION &app = host::app;
#endif
    COMPATCALLBACKCONTEXTSCOPE callbackContext(&app);
    char szDir[cbTestPath];

    TEST_ASSERT(FStarsTestInit(app));
    TEST_ASSERT(FStarsTestDir("bulk_transport_uses_full_capacity", szDir, sizeof(szDir)));
    TEST_ASSERT(FStarsTestNewGame(app, szDir, 12345, nullptr, 0));
    TEST_ASSERT(FStarsTestLoadHost(app));
    PLANET *home = LpplStarsTestHomeworld(app, 0);
    TEST_ASSERT(home);
    int16_t moduleSlot;
    const int16_t design = IshColonyDesign(app, 0, &moduleSlot);
    TEST_ASSERT(design >= 0);
    const int16_t hold = WtMaxShdefStat(&app.state.rglpshdef[0][design], 2);
    TEST_ASSERT(hold > 0);
    const int16_t ships = 65600 / hold + 1;
    FLEET *receiver = LpflStarsTestAddFleet(app, 0, home->id, design, ships);
    const int32_t capacity = LGetFleetStat(app, receiver, 2);
    TEST_ASSERT(capacity > 65536 && capacity % 100 > 1);

    ORDER &order = receiver->lpplord->rgord()[0];
    for (const auto action : {iActionFillPercent, iActionWaitPercent}) {
        receiver->rgwtMin[0] = 0;
        home->rgwtMin[0] = capacity;
        order.grTask = grTaskXfer;
        order.txp.rgia[0].SetIAction(action);
        const int16_t percent = action == iActionFillPercent ? 100 : 50;
        order.txp.rgia[0].SetCQuan(percent);

        SatisfyOrders(app, 2);

        const int32_t expected = capacity * percent / 100;
        TEST_CHECK(receiver->rgwtMin[0] == expected);
        TEST_CHECK(home->rgwtMin[0] == capacity - expected);
        TEST_CHECK(order.grTask == grTaskNone);
    }
}

static void test_planet_transport_requires_orbit(void) {
#ifdef STARS_UI_SDL
    APPSESSION &app = ui::app;
#else
    APPSESSION &app = host::app;
#endif
    COMPATCALLBACKCONTEXTSCOPE callbackContext(&app);
    char    szDir[cbTestPath];
    int16_t ihs;
    int16_t ish;
    int32_t wtColonists;
    PLANET *lppl;
    FLEET  *lpflOrbit;
    FLEET  *lpflDeep;

    TEST_ASSERT(FStarsTestInit(app));
    TEST_ASSERT(FStarsTestDir("planet_transport_requires_orbit", szDir, sizeof(szDir)));
    TEST_ASSERT(FStarsTestNewGame(app, szDir, 12345, nullptr, 0));
    TEST_ASSERT(FStarsTestLoadHost(app));
    lppl = LpplStarsTestHomeworld(app, 0);
    TEST_ASSERT(lppl);
    wtColonists = lppl->rgwtMin[3];
    ish = IshColonyDesign(app, 0, &ihs);
    TEST_ASSERT(ish >= 0);

    lpflOrbit = LpflStarsTestAddFleet(app, 0, lppl->id, ish, 1);
    TEST_ASSERT(lpflOrbit);
    lpflDeep = LpflStarsTestAddFleet(app, 0, lppl->id, ish, 1);
    TEST_ASSERT(lpflDeep);
    TEST_ASSERT(lpflOrbit->id < lpflDeep->id);
    for (FLEET *lpfl : {lpflOrbit, lpflDeep}) {
        lpfl->rgwtMin[3] = 10;
        ORDER &ord = lpfl->lpplord->rgord()[0];
        ord.grTask = grTaskXfer;
        ord.fValidTask = 1;
        ord.txp.rgia[3].SetIAction(iActionUnloadAll);
    }
    // The preceding fleet leaves a valid planet in the transport loop's scratch record.
    lpflDeep->idPlanet = idPlanetDeepSpace;
    lpflDeep->pt.x += 1;

    SatisfyOrders(app, 1);

    TEST_CHECK(lpflOrbit->rgwtMin[3] == 0);
    TEST_CHECK(lpflDeep->rgwtMin[3] == 10);
    TEST_CHECK(lppl->rgwtMin[3] == wtColonists + 10);
    TEST_CHECK(lpflDeep->lpplord->rgord()[0].grTask == grTaskNone);
}

static void test_scrap_when_salvage_roster_is_full(void) {
#ifdef STARS_UI_SDL
    APPSESSION &app = ui::app;
#else
    APPSESSION &app = host::app;
#endif
    COMPATCALLBACKCONTEXTSCOPE callbackContext(&app);

    char szDir[cbTestPath];
    std::int16_t ihs;
    TEST_ASSERT(FStarsTestInit(app));
    TEST_ASSERT(FStarsTestDir("scrap-full-salvage-roster", szDir, sizeof(szDir)));
    TEST_ASSERT(FStarsTestNewGame(app, szDir, 12345, nullptr, 0));
    TEST_ASSERT(FStarsTestLoadHost(app));
    while (app.state.cThing != 0) FreeLpth(app, app.state.lpThings);

    const auto ish = IshColonyDesign(app, 0, &ihs);
    TEST_ASSERT(ish >= 0);
    auto *lpfl = LpflStarsTestAddFleet(app, 0, idPlanetDeepSpace, ish, 1);
    TEST_ASSERT(lpfl);
    lpfl->pt = {1, 1};
    lpfl->rgwtMin[0] = 10;
    auto &ord = lpfl->lpplord->rgord()[0];
    ord.pt = lpfl->pt;
    ord.grTask = grTaskScrap;
    ord.fValidTask = 1;
    for (std::int16_t i = 0; i < 512; i++) {
        TEST_ASSERT(LpthNew(app, 0, ithMineralPacket));
    }

    ResetMessages(app);
    SatisfyOrders(app, 1);
    TEST_CHECK(FFindPlayerMessage(app, 0, idmCouldntDismantleNoSalvageSlot, static_cast<MsgGoto>(lpfl->id | 0x8000)));
    TEST_CHECK(!lpfl->fDead && lpfl->rgcsh[ish] == 1 && lpfl->rgwtMin[0] == 10);
    TEST_CHECK(ord.grTask == grTaskNone && app.state.cThing == 512);
    TEST_CHECK(app.state.idPlayer == iplrNone && !app.state.gd.fDontCalcBleed);

    // Free a slot and retry the same order as a control.
    FreeLpth(app, app.state.lpThings + 511);
    ord.grTask = grTaskScrap;
    SatisfyOrders(app, 1);
    TEST_CHECK(lpfl->fDead && app.state.cThing == 512);
    const auto &th = app.state.lpThings[511];
    TEST_CHECK(th.pt().x() == 1 && th.pt().y() == 1 && th.thp().rgwtMin(0) >= 10);
}

static void test_colonize_more_than_one_thousand_landings(void) {
#ifdef STARS_UI_SDL
    APPSESSION &app = ui::app;
#else
    APPSESSION &app = host::app;
#endif
    COMPATCALLBACKCONTEXTSCOPE callbackContext(&app);
    char szDir[cbTestPath];

    TEST_ASSERT(FStarsTestInit(app));
    TEST_ASSERT(FStarsTestDir("colonization-queue-capacity", szDir, sizeof(szDir)));
    const std::string szRace = std::string(szDir) + szDirSep + "human.r1";
    const char *rgszPlayer[] = {szRace.c_str(), szRace.c_str()};
    TEST_ASSERT(FStarsTestNewGame(app, szDir, 12345, rgszPlayer, 2));
    TEST_ASSERT(FStarsTestLoadHost(app));

    const auto rgpl = std::span{app.state.lpPlanets, static_cast<std::size_t>(app.state.cPlanet)};
    auto lppl = std::ranges::find_if(rgpl, [](const PLANET &pl) { return pl.iPlayer == iplrNone; });
    TEST_ASSERT(lppl != rgpl.end());
    const auto idPlanet = lppl->id;
    std::ranges::fill(lppl->rgEnvVar, 50);
    lppl->fArtifact = 0;
    std::int16_t rgidFleetLast[2];
    for (std::int16_t iplr = 0; iplr < 2; ++iplr) {
        std::int16_t ihs;
        const auto ish = IshColonyDesign(app, iplr, &ihs);
        TEST_ASSERT(ish >= 0);
        for (std::int16_t ifl = 0; ifl < 500 + iplr; ++ifl) {
            FLEET *lpfl = LpflStarsTestAddFleet(app, iplr, idPlanet, ish, 1);
            lpfl->rgwtMin[3] = 25;
            lpfl->lpplord->rgord()[0].grTask = grTaskColonize;
            rgidFleetLast[iplr] = lpfl->id;
        }
        TEST_CHECK(app.state.rgplr[iplr].cFleet <= 512);
    }
    TEST_ASSERT(FStarsTestSaveHost(app));
    TEST_ASSERT(FStarsTestGenerate(app));
    TEST_ASSERT(FStarsTestLoadHost(app));
    const PLANET *lpplColony = LpplFromId(app, idPlanet);
    TEST_ASSERT(lpplColony);
    TEST_CHECK(lpplColony->iPlayer == 1 && lpplColony->rgwtMin[3] > 0);
    TEST_CHECK(!LpflFromId(app, rgidFleetLast[0]) && !LpflFromId(app, rgidFleetLast[1]));

    TEST_ASSERT(FStarsTestLoadPlayer(app, 1));
    lpplColony = LpplFromId(app, idPlanet);
    TEST_ASSERT(lpplColony);
    TEST_CHECK(lpplColony->iPlayer == 1 && lpplColony->rgwtMin[3] > 0);
}

static void test_DropColonists_large_uncontested_landing(void) {
#ifdef STARS_UI_SDL
    APPSESSION &app = ui::app;
#else
    APPSESSION &app = host::app;
#endif
    COMPATCALLBACKCONTEXTSCOPE callbackContext(&app);
    char szDir[cbTestPath];
    std::int32_t cColonistsPrevious = 0;

    TEST_ASSERT(FStarsTestInit(app));
    for (const std::int16_t cShip : {1'600, 2'000, 3'000}) {
        TEST_CASE_("%d colony ships", cShip);
        const auto szCase = std::string("uncontested-landing-") + std::to_string(cShip);
        TEST_ASSERT(FStarsTestDir(szCase.c_str(), szDir, sizeof(szDir)));
        const std::string szRace = std::string(szDir) + szDirSep + "human.r1";
        const char *rgszPlayer[] = {szRace.c_str()};
        TEST_ASSERT(FStarsTestNewGame(app, szDir, 12345, rgszPlayer, 1));
        TEST_ASSERT(FStarsTestLoadHost(app));
        const auto rgpl = std::span{app.state.lpPlanets, static_cast<std::size_t>(app.state.cPlanet)};
        auto lppl = std::ranges::find_if(rgpl, [](const PLANET &pl) { return pl.iPlayer == iplrNone; });
        TEST_ASSERT(lppl != rgpl.end());
        const auto idPlanet = lppl->id;
        lppl->fArtifact = 0;
        std::ranges::fill(lppl->rgEnvVar, 50);
        std::int16_t ihs;
        const auto ish = IshColonyDesign(app, 0, &ihs);
        TEST_ASSERT(ish >= 0);
        FLEET *lpfl = LpflStarsTestAddFleet(app, 0, idPlanet, ish, cShip);
        lpfl->rgwtMin[3] = cShip * 25;
        lpfl->lpplord->rgord()[0].grTask = grTaskColonize;

        TEST_ASSERT(FStarsTestSaveHost(app));
        TEST_ASSERT(FStarsTestGenerate(app));
        TEST_ASSERT(FStarsTestLoadHost(app));
        const PLANET *lpplColony = LpplFromId(app, idPlanet);
        TEST_ASSERT(lpplColony);
        TEST_CHECK(lpplColony->iPlayer == 0);
        TEST_CHECK_(lpplColony->rgwtMin[3] > cColonistsPrevious, "%ld kT survived, previous landing left %ld kT",
                    static_cast<long>(lpplColony->rgwtMin[3]), static_cast<long>(cColonistsPrevious));
        cColonistsPrevious = lpplColony->rgwtMin[3];
    }
}

static void test_DropColonists_wide_combat_strength(void) {
#ifdef STARS_UI_SDL
    APPSESSION &app = ui::app;
#else
    APPSESSION &app = host::app;
#endif
    COMPATCALLBACKCONTEXTSCOPE callbackContext(&app);
    char szDir[cbTestPath];

    TEST_ASSERT(FStarsTestInit(app));
    TEST_ASSERT(FStarsTestDir("wide-combat-strength", szDir, sizeof(szDir)));
    const std::string szRace = std::string(szDir) + szDirSep + "human.r1";
    const char *rgszPlayer[] = {szRace.c_str(), szRace.c_str(), szRace.c_str(), szRace.c_str()};
    TEST_ASSERT(FStarsTestNewGame(app, szDir, 12345, rgszPlayer, 4));
    TEST_ASSERT(FStarsTestLoadHost(app));

    PLANET *lppl = LpplStarsTestHomeworld(app, 3);
    TEST_ASSERT(lppl);
    const auto idPlanet = lppl->id;
    lppl->rgwtMin[3] = 1000;
    lppl->cDefenses = 0;
    lppl->fStarbase = 0;
    lppl->fArtifact = 0;
    app.state.lpcd = {
        {0, 0, idPlanet, true, 0, 1'000'000'000},
        {1, 0, idPlanet, true, 0, 1'000'000'000},
        {512, 1, idPlanet, true, 0, 1'000'000'000},
        {1024, 2, idPlanet, true, 0, 1'000'000'000},
    };
    DropColonists(app);

    TEST_CHECK(lppl->iPlayer == 0);
    // Defense takes 455 kT from the winner before the runner-up halves the remainder.
    TEST_CHECK(lppl->rgwtMin[3] == 999'999'772);
}

static void test_transport_orders(void) {
#ifdef STARS_UI_SDL
    APPSESSION &app = ui::app;
#else
    APPSESSION &app = host::app;
#endif
    COMPATCALLBACKCONTEXTSCOPE callbackContext(&app);
    struct Shipment { XferActionType action; int quantity, aboard, available, expected; };
    // The starting colony design holds 25 kT. Each shipment starts in its own copy
    // of the same year so other orders cannot consume its supply or capacity.
    constexpr Shipment cases[] = {
        {iActionNone, 0, 5, 75, 5}, {iActionLoadAll, 0, 5, 7, 12},
        {iActionLoadAll, 0, 2, 100, 25}, {iActionUnloadAll, 0, 7, 50, 0},
        {iActionLoadExact, 12, 2, 100, 14}, {iActionLoadExact, 50, 20, 100, 25},
        {iActionUnloadExact, 10, 15, 75, 5}, {iActionUnloadExact, 80, 15, 75, 0},
        {iActionFillPercent, 50, 2, 90, 12}, {iActionFillPercent, 50, 15, 90, 15},
        {iActionWaitPercent, 90, 2, 100, 22}, {iActionSetAmount, 10, 15, 75, 10},
        {iActionSetAmount, 10, 5, 75, 10}, {iActionLoadDunnage, 0, 6, 100, 25},
        {iActionSetWaypoint, 50, 0, 75, 25}, {iActionSetWaypoint, 50, 15, 45, 10},
    };
    char szDir[cbTestPath];
    int16_t ihs, ish, idfl;
    TEST_ASSERT(FStarsTestInit(app));
    for (const auto &c : cases) {
        TEST_CASE_("action %d, amount %d, aboard %d, supply %d", c.action, c.quantity, c.aboard, c.available);
        TEST_ASSERT(FStarsTestDir("transport_orders", szDir, sizeof(szDir)));
        TEST_ASSERT(FStarsTestNewGame(app, szDir, 12345, nullptr, 0) && FStarsTestLoadHost(app));
        PLANET *lppl = LpplStarsTestHomeworld(app, 0);
        ish = IshColonyDesign(app, 0, &ihs);
        TEST_ASSERT(lppl && ish >= 0);
        FLEET *lpfl = LpflStarsTestAddFleet(app, 0, lppl->id, ish, 1);
        TEST_ASSERT(lpfl);
        idfl = lpfl->id;
        lpfl->rgwtMin[0] = c.aboard;
        lppl->rgwtMin[0] = c.available;
        ORDER &ord = lpfl->lpplord->rgord()[0];
        ord.grTask = grTaskXfer;
        ord.fValidTask = 1;
        ord.txp.rgia[0].SetIAction(c.action);
        ord.txp.rgia[0].SetCQuan(c.quantity);
        TEST_ASSERT(FStarsTestSaveHost(app) && FStarsTestGenerate(app) && FStarsTestLoadHost(app));
        lpfl = LpflFromId(app, idfl);
        TEST_ASSERT(lpfl);
        TEST_CHECK_(lpfl->rgwtMin[0] == c.expected, "expected %d kT after hosting, got %ld", c.expected, static_cast<long>(lpfl->rgwtMin[0]));
        DestroyCurGame(app);
    }
}

// A gift is evaluated by the host. Refusal must leave the ships and their
// cargo with the donor. A successful gift should create just one recipient fleet.

static void test_fleet_gifts(void) {
#ifdef STARS_UI_SDL
    APPSESSION &app = ui::app;
#else
    APPSESSION &app = host::app;
#endif
    COMPATCALLBACKCONTEXTSCOPE callbackContext(&app);
    struct Gift { int16_t iDonor; bool fAi, fEnemy, fColonists; };
    constexpr Gift cases[] = {{0, false, false, false}, {1, false, false, false},
                              {0, false, true, false}, {0, false, false, true}, {0, true, false, false}};
    char szDir[cbTestPath];
    TEST_ASSERT(FStarsTestInit(app));
    for (const auto &gift : cases) {
        const int16_t iRecipient = 1 - gift.iDonor;
        const bool fAccept = !gift.fAi && !gift.fEnemy && !gift.fColonists;
        int16_t idPlanet, idGift, ihs, ish, cFound = 0;
        TEST_CASE_("donor %d, AI %d, hostile %d, colonists %d", gift.iDonor, gift.fAi, gift.fEnemy, gift.fColonists);
        TEST_ASSERT(FStarsTestDir("fleet_gift", szDir, sizeof(szDir)));
        const std::string szRace = std::string(szDir) + chDirSep + "human.r1";
        const char *rgszPlayer[] = {gift.fAi ? "#1 4" : szRace.c_str()};
        TEST_ASSERT(FStarsTestNewGame(app, szDir, 12345, rgszPlayer, 1) && FStarsTestLoadHost(app));
        idPlanet = LpplStarsTestHomeworld(app, gift.iDonor)->id;
        ish = IshColonyDesign(app, gift.iDonor, &ihs);
        TEST_ASSERT(ish >= 0);
        FLEET *lpfl = LpflStarsTestAddFleet(app, gift.iDonor, idPlanet, ish, 3);
        TEST_ASSERT(lpfl);
        idGift = lpfl->id;
        lpfl->rgwtMin[0] = 17;
        lpfl->rgwtMin[3] = gift.fColonists ? 1 : 0;
        app.state.rgplr[iRecipient].rgmdRelation[gift.iDonor] = gift.fEnemy ? 2 : 0;
        ORDER &ord = lpfl->lpplord->rgord()[0];
        ord.grTask = grTaskGive;
        ord.tsell().iPlrX = 0; // The recipient selector omits the issuing player.
        ord.fValidTask = 1;
        TEST_ASSERT(FStarsTestSaveHost(app) && FStarsTestGenerate(app) && FStarsTestLoadHost(app));
        for (int ifl = 0; ifl < app.state.cFleet; ++ifl) {
            const FLEET *candidate = app.state.rglpfl[ifl];
            if (!candidate || candidate->idPlanet != idPlanet || candidate->rgwtMin[0] != 17) continue;
            ++cFound;
            TEST_CHECK(candidate->iPlayer == (fAccept ? iRecipient : gift.iDonor));
            // The recipient can already use the donor's design slot for another hull.
            int cShips = 0;
            for (int i = 0; i < 16; ++i) {
                if (candidate->rgcsh[i] == 0) continue;
                cShips += candidate->rgcsh[i];
                const HUL &hul = app.state.rglpshdef[candidate->iPlayer][i].hul;
                const HUL &original = app.state.rglpshdef[gift.iDonor][ish].hul;
                TEST_CHECK(hul.ihuldef == original.ihuldef && hul.chs == original.chs);
                for (int j = 0; j < original.chs; ++j)
                    TEST_CHECK(hul.rghs[j].cItem == original.rghs[j].cItem && hul.rghs[j].iItem == original.rghs[j].iItem);
            }
            TEST_CHECK(cShips == 3);
            TEST_CHECK(candidate->rgwtMin[3] == (gift.fColonists ? 1 : 0));
            TEST_CHECK(fAccept ? candidate->id != idGift : candidate->id == idGift);
        }
        TEST_CHECK(cFound == 1);
        DestroyCurGame(app);
    }
}

static void test_transport_rechecks_supplier(void) {
#ifdef STARS_UI_SDL
    APPSESSION &app = ui::app;
#else
    APPSESSION &app = host::app;
#endif
    COMPATCALLBACKCONTEXTSCOPE callbackContext(&app);
    char szDir[cbTestPath];

    TEST_ASSERT(FStarsTestInit(app));
    TEST_ASSERT(FStarsTestDir("transport_rejects_destroyed_supplier", szDir, sizeof(szDir)));
    TEST_ASSERT(FStarsTestNewGame(app, szDir, 12345, nullptr, 0));
    TEST_ASSERT(FStarsTestLoadHost(app));
    const PLANET *home = LpplStarsTestHomeworld(app, 0);
    TEST_ASSERT(home);
    int16_t moduleSlot;
    const int16_t design = IshColonyDesign(app, 0, &moduleSlot);
    TEST_ASSERT(design >= 0);

    FLEET *supplier = LpflStarsTestAddFleet(app, 0, home->id, design, 1);
    FLEET *receiver = LpflStarsTestAddFleet(app, 0, home->id, design, 1);
    supplier->fDead = 1;
    supplier->rgwtMin[0] = 10;
    receiver->rgwtMin[0] = 12;
    ORDER &order = receiver->lpplord->rgord()[0];
    order.grobj = grobjFleet;
    order.id = supplier->id;
    order.grTask = grTaskXfer;
    order.txp.rgia[0].SetIAction(iActionLoadExact);
    order.txp.rgia[0].SetCQuan(10);
    const ORDER pending = order;

    SatisfyOrders(app, 2);

    TEST_CHECK(receiver->rgwtMin[0] == 12);
    TEST_CHECK(supplier->rgwtMin[0] == 10);
    TEST_CHECK(order.grTask == grTaskNone);

    order = pending;
    order.id = 511;
    TEST_ASSERT(!LpflFromId(app, order.id));
    SatisfyOrders(app, 2);
    TEST_CHECK(receiver->rgwtMin[0] == 12 && order.grTask == grTaskNone);

    auto *lpth = LpthNew(app, 0, ithMineralPacket);
    TEST_ASSERT(lpth);
    const auto idWreck = lpth->idFull();
    FreeLpth(app, lpth);
    TEST_ASSERT(!LpthFromId(app, idWreck));
    order = pending;
    order.grobj = grobjThing;
    order.id = idWreck;
    SatisfyOrders(app, 2);
    TEST_CHECK(receiver->rgwtMin[0] == 12 && order.grTask == grTaskNone);

    // A supplier may move out of range before the load pass. Keep the
    // pending order and both balances until the ships rendezvous again.
    supplier->fDead = 0;
    supplier->idPlanet = idPlanetDeepSpace;
    const POINT16 ptOrbit = receiver->pt;
    for (const auto pt : {POINT16{static_cast<std::int16_t>(ptOrbit.x + 1), ptOrbit.y},
                          POINT16{ptOrbit.x, static_cast<std::int16_t>(ptOrbit.y + 1)}}) {
        supplier->pt = pt;
        order = pending;
        SatisfyOrders(app, 2);
        TEST_CHECK(order.grTask == grTaskXfer && order.id == supplier->id);
        TEST_CHECK(receiver->rgwtMin[0] == 12 && supplier->rgwtMin[0] == 10);
    }
    supplier->pt = ptOrbit;
    supplier->idPlanet = home->id;
    SatisfyOrders(app, 2);
    TEST_CHECK(receiver->rgwtMin[0] == 22 && supplier->rgwtMin[0] == 0);
}

TEST_LIST = {{"all 1001 simultaneous colonization landings are counted", test_colonize_more_than_one_thousand_landings},
             {"larger uncontested colony landings leave more colonists", test_DropColonists_large_uncontested_landing},
             {"ground combat retains wide strengths and casualty ratios", test_DropColonists_wide_combat_strength},
             {"colonize", test_colonize}, {"colonize needs a colonization module", test_colonize_needs_module},
             {"simultaneous colonization uses the runner-up's combat strength", test_DropColonists_uses_runner_up},
             {"host transfers or refuses fleet gifts", test_fleet_gifts},
             {"host applies transport instructions and cargo limits", test_transport_orders},
             {"steal minerals", test_steal_minerals},
             {"steal colonists refused", test_steal_colonists_refused},
             {"planet transport requires orbit", test_planet_transport_requires_orbit},
             {"optimal fuel loads the next leg", test_optimal_fuel_loads_next_leg},
             {"pending transport keeps the named supplier", test_pending_transport_keeps_named_supplier},
             {"transport rejects a destroyed supplier", test_transport_rejects_destroyed_supplier},
             {"set amount after deliveries", test_set_amount_after_deliveries},
             {"mining supplier loads from its fleet and the surface", test_mining_supplier_loads_fleet_and_surface},
             {"bulk transport uses full capacity for percentage", test_bulk_transport_uses_full_capacity_for_percentage},
             {"deep-space scrap keeps the fleet when salvage IDs are full", test_scrap_when_salvage_roster_is_full},
             {"transport rechecks destroyed, missing and moving suppliers", test_transport_rechecks_supplier},
             {NULL, NULL}};
