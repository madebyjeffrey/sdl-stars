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

static void test_trader_and_technology_results_are_grouped(void) {
#ifdef STARS_UI_SDL
    APPSESSION &app = ui::app;
#else
    APPSESSION &app = host::app;
#endif
    COMPATCALLBACKCONTEXTSCOPE callbackContext(&app);
    TRADERPARTRESULT traderPart;
    TECHLEARNRESULT techLearn;

    TEST_ASSERT(FStarsTestInit(app));
    traderPart = IdmGiveTraderPart(app, grbitTraderHull, 0);
    TEST_CHECK(traderPart.idm == idmHasAbsorbedMysteryTraderReturnHaveGiven);
    TEST_CHECK(traderPart.gotoTarget == static_cast<MsgGoto>(0xce1e));
    TEST_CHECK(app.state.rgplr[0].grbitTrader & grbitTraderHull);

    app.state.rgplr[0].fLearned = 1;
    techLearn = ITechLearnATech(app, 0, 0, 0, static_cast<MessageId>(idmNone));
    TEST_CHECK(techLearn.iResult == 0);
    TEST_CHECK(!techLearn.gotoTarget);
}

#ifdef STARS_UI_SDL
// The battle plans dialog needs the Windows or SDL client UI.
// OpenBattlePlans loads player 1's turn file and opens the real Battle Plans
// dialog on its first plan.
static HWND OpenBattlePlans(APPSESSION &app, const char *pszTest) {
    char szDir[cbTestPath];
    HWND hwnd;

    TEST_ASSERT(FStarsTestInit(app));
    TEST_ASSERT(FStarsTestDir(pszTest, szDir, sizeof(szDir)));
    TEST_ASSERT(FStarsTestNewGame(app, szDir, 12345, NULL, 0));
    TEST_ASSERT(FStarsTestLoadPlayer(app, 0));
    hwnd = ui::CreateDialog(app.lpui->hInst, win32::MAKEINTRESOURCE(IDD_BATTLE_PLANS), NULL, BattlePlansDlg, 0);
    TEST_ASSERT(hwnd != NULL);
    return hwnd;
}

// Replay uses aligned runtime tokens while its borrowed records retain the
// odd 29-byte wire stride. Exercise attack, round transition, seek and summary.
static void test_battle_replay_bytes(void) {
#ifdef STARS_UI_SDL
    APPSESSION &app = ui::app;
#else
    APPSESSION &app = host::app;
#endif
    COMPATCALLBACKCONTEXTSCOPE callbackContext(&app);

    char szDir[cbTestPath];
    const char *rgszAi[] = {"#1 4"};
    uint8_t *lpb;
    TOK rgtok[2]{};
    int32_t rgdp[2]{};
    int16_t ish, i;
    VCRSTATS vcrStats;
    std::optional<NATIVEBATTLEDATAVIEW> obdv;
    BTLREC br{};
    KILL kill{};

    TEST_ASSERT(FStarsTestInit(app));
    TEST_ASSERT(FStarsTestDir("battle_replay_bytes", szDir, sizeof(szDir)));
    TEST_ASSERT(FStarsTestNewGame(app, szDir, 12345, rgszAi, 1));
    TEST_ASSERT(FStarsTestLoadHost(app));
    app.state.idPlayer = 0;
    lpb = (uint8_t *)LpAlloc(app, 0xffc8, htBattle);
    memset(lpb, 0, 96);
    BdvFromLp(app, lpb).SetId(4); BdvFromLp(app, lpb).SetCplr(2); BdvFromLp(app, lpb).SetCtok(2);
    BdvFromLp(app, lpb).SetGrfPlr(3); BdvFromLp(app, lpb).SetCbData(92); BdvFromLp(app, lpb).SetIdPlanet(idPlanetNone);
    for (i = 0; i < 2; i++) {
        for (ish = 0; ish < 16 && app.state.rglpshdef[i][ish].fFree; ish++) {}
        TEST_ASSERT(ish < 16);
        rgtok[i].iplr = i; rgtok[i].ishdef = ish; rgtok[i].grobj = grobjFleet;
        rgtok[i].csh = i == 0 ? 10 : 8; rgtok[i].dpShield = 20; rgtok[i].brc = 0x12 + i;
        app.state.rglpshdef[i][ish].hul.dp = 100;
        TEST_ASSERT(FEncodeTok(rgtok[i], std::as_writable_bytes(std::span(lpb + 14 + i * 29, 29))));
    }
    br.itok = 0; br.brcDest = 0x34; br.ctok = 1; br.itokAttack = 1;
    TEST_ASSERT(FEncodeBattleRecord(br, std::as_writable_bytes(std::span(lpb + 72, 6))));
    kill.itok = 0; kill.cshKill = 2; kill.dpShield = 16; kill.dv.SetPctSh(50); kill.dv.SetPctDp(100);
    TEST_ASSERT(FEncodeKill(kill, std::as_writable_bytes(std::span(lpb + 78, 8))));
    br.itok = 1; br.brcDest = 0x56; br.ctok = 0; br.iRound = 1;
    TEST_ASSERT(FEncodeBattleRecord(br, std::as_writable_bytes(std::span(lpb + 86, 6))));
    lpb[92] = lpb[93] = 0xff;
    obdv = BtlDataGet(app, 0);
    TEST_CHECK(obdv && obdv->id() == 4 && !BtlDataGet(app, 1));
    TEST_CHECK(CBattleUnits(app, *obdv, static_cast<BattleUnitFlags>(grBuOurUnits | grBuClassAll)) == 10);
    TEST_CHECK(CBattleUnits(app, *obdv, static_cast<BattleUnitFlags>(grBuTheirUnits | grBuClassAll)) == 8);
    TEST_CHECK(CBattleKills(app, *obdv, true) == 2 && CBattleKills(app, *obdv, false) == 0);
    app.state.vrgtok = rgtok; app.lpui->vrgdpVCR = rgdp;
    app.lpui->vlpbdVCR = lpb; app.lpui->vlpbdVCRNext = lpb + 92;
    app.lpui->viStepVCRCur = -1; app.lpui->vcStepVCR = 1;
    TEST_CHECK(SetVCRBoard(app, -1) == -1 && rgdp[0] == 1000 && rgtok[0].brc == 0x12);
    TEST_CHECK(SetVCRBoard(app, 0) == 0 && rgtok[0].brc == 0x34 && app.lpui->viVCRFocus == 0);
    vcrStats = GetVCRStats(app, 0);
    TEST_CHECK(vcrStats.dpArmor == 720 && vcrStats.dpShields == 16 && vcrStats.csh == 8 && vcrStats.dv.dp == kill.dv.dp);
    TEST_CHECK(SetVCRBoard(app, 1) == 1 && app.lpui->viRound == 1 && app.lpui->vlpbrVCR == lpb + 86);
    TEST_CHECK(rgtok[0].csh == 8 && rgtok[0].dpShield == 18 && rgdp[0] == 720);
    TEST_CHECK(rgtok[1].brc == 0x56 && app.lpui->viVCRFocus == 1);
    TEST_CHECK(SetVCRBoard(app, 2) == 2 && app.lpui->vlpbrVCR == app.lpui->vlpbdVCRNext);
    TEST_CHECK(SetVCRBoard(app, -1) == -1 && rgtok[0].csh == 10 && rgtok[0].dpShield == 20 && rgdp[0] == 1000);
    app.state.vrgtok = NULL; app.lpui->vrgdpVCR = NULL; app.lpui->vlpbdVCR = app.lpui->vlpbdVCRNext = app.lpui->vlpbrVCR = NULL;
    FreeHb(app, app.state.rglphb[htBattle]); app.state.rglphb[htBattle] = NULL;
}

// ChooseIn selects entry i of drop-down idc and notifies the dialog, as a
// player's choice does.
static void ChooseIn(HWND hwnd, int idc, int i) {
    HWND hwndCtl;

    hwndCtl = win32::GetDlgItem(hwnd, idc);
    TEST_ASSERT(hwndCtl != NULL);
    TEST_ASSERT(ui::SendMessage(hwndCtl, win32::CB_SETCURSEL, i, 0) == i);
    ui::SendMessage(hwnd, win32::WM_COMMAND, win32::MAKEWPARAM(idc, win32::CBN_SELCHANGE), (LPARAM)hwndCtl);
}

// The Battle Plans drop-downs read their selection with the Win16 message
// number for CB_GETCURSEL, which Win32 combo boxes ignore, so every choice
// was stored as 0.
static void test_BattlePlansDlg_stores_choices(void) {
#ifdef STARS_UI_SDL
    APPSESSION &app = ui::app;
#else
    APPSESSION &app = host::app;
#endif
    COMPATCALLBACKCONTEXTSCOPE callbackContext(&app);

    HWND hwnd;

    hwnd = OpenBattlePlans(app, "BattlePlansDlg_stores_choices");
    ChooseIn(hwnd, IDC_BATTLE_PLAN_PRIMARY_TARGET, 2);
    TEST_CHECK_(app.lpui->btlplan.mdTarget1 == 2, "primary target %d", app.lpui->btlplan.mdTarget1);
    ChooseIn(hwnd, IDC_BATTLE_PLAN_SECONDARY_TARGET, 3);
    TEST_CHECK_(app.lpui->btlplan.mdTarget2 == 3, "secondary target %d", app.lpui->btlplan.mdTarget2);
    ChooseIn(hwnd, IDC_BATTLE_PLAN_TACTIC, 1);
    TEST_CHECK_(app.lpui->btlplan.mdTactic == 1, "tactic %d", app.lpui->btlplan.mdTactic);
    ui::DestroyWindow(hwnd);
}
#endif

// Starbase friendly fire: in Win16, a starbase whose battle plan attacked
// everyone or one player set the attack mask of whichever player iplrCur
// last held, not its own. Check, for each way to cast three players as
// the starbase owner, its friend and its target, that the starbase attacks
// only the target and nobody attacks the friend or is attacked by it.
static void test_CplrBattle_starbase_attacks_only_its_target(void) {
#ifdef STARS_UI_SDL
    APPSESSION &app = ui::app;
#else
    APPSESSION &app = host::app;
#endif
    COMPATCALLBACKCONTEXTSCOPE callbackContext(&app);

    char                 szDir[cbTestPath];
    const char          *rgszAi[] = {"#1 4", "#2 4"};
    static const int16_t rgrgiplr[6][3] = {{0, 1, 2}, {0, 2, 1}, {1, 0, 2}, {1, 2, 0}, {2, 0, 1}, {2, 1, 0}};
    PLANET              *lppl;
    FLEET               *lpfl;
    BATTLEPARTICIPANTS   result;
    int16_t              icase;
    int16_t              iplrSB;
    int16_t              iplrFriend;
    int16_t              iplrTarget;
    int16_t              i;
    int16_t              ish;

    for (icase = 0; icase < 6; icase++) {
        iplrSB = rgrgiplr[icase][0];
        iplrFriend = rgrgiplr[icase][1];
        iplrTarget = rgrgiplr[icase][2];
        TEST_CASE_("starbase %d, friend %d, target %d", iplrSB, iplrFriend, iplrTarget);
        TEST_ASSERT(FStarsTestInit(app));
        TEST_ASSERT(FStarsTestDir("CplrBattle_starbase_target", szDir, sizeof(szDir)));
        TEST_ASSERT(FStarsTestNewGame(app, szDir, 12345, rgszAi, 2));
        TEST_ASSERT(FStarsTestLoadHost(app));
        lppl = LpplStarsTestHomeworld(app, iplrSB);
        TEST_ASSERT(lppl != NULL && lppl->fStarbase);
        TEST_ASSERT(FHullHasTeeth(&app.state.rglpshdefSB[iplrSB][lppl->isb].hul));
        for (i = 0; i < 3; i++) {
            app.state.rglpbtlplan[i][0].iplrAttack = iplrAttackNobody;
        }
        app.state.rglpbtlplan[iplrSB][0].iplrAttack = 4 + iplrTarget;
        app.state.rgplr[iplrSB].rgmdRelation[iplrFriend] = 1;
        app.state.rgplr[iplrFriend].rgmdRelation[iplrSB] = 1;
        for (i = 0; i < 3; i++) {
            if (i == iplrSB)
                continue;
            for (ish = 0; ish < 16 && app.state.rglpshdef[i][ish].fFree; ish++) {
            }
            TEST_ASSERT(ish < 16);
            lpfl = LpflStarsTestAddFleet(app, i, lppl->id, ish, 1);
        }
        LinkFleets(app, 0);
        lpfl = LpflFromId(app, lpfl->id);
        result = CplrBattle(app, lpfl);
        TEST_CHECK_(result.rggrfAttack[iplrSB] == 1 << iplrTarget, "the starbase attacks %#x", result.rggrfAttack[iplrSB]);
        for (i = 0; i < 3; i++) {
            TEST_CHECK_(!(result.rggrfAttack[i] & (1 << iplrFriend)), "player %d attacks the friend", i);
        }
        TEST_CHECK_(!(result.rggrfAttack[iplrFriend] & (1 << iplrSB)), "the friend attacks the starbase");
    }
}

static void test_DoBattles_reports_delayed_fleets(void) {
#ifdef STARS_UI_SDL
    APPSESSION &app = ui::app;
#else
    APPSESSION &app = host::app;
#endif
    COMPATCALLBACKCONTEXTSCOPE callbackContext(&app);

    char szDir[cbTestPath];
    const char *rgszAi[] = {"#1 4"};
    const POINT16 pt = {1500, 1500};

    for (const std::int16_t cFleet : {6, 132}) {
        TEST_CASE_("battle with %d two-design fleets", cFleet);
        TEST_ASSERT(FStarsTestInit(app));
        TEST_ASSERT(FStarsTestDir("DoBattles_delay_notice", szDir, sizeof(szDir)));
        TEST_ASSERT(FStarsTestNewGame(app, szDir, 12345, rgszAi, 1));
        TEST_ASSERT(FStarsTestLoadHost(app));
        TEST_ASSERT(!app.state.rglpshdef[0][0].fFree && !app.state.rglpshdef[0][1].fFree);
        const std::int16_t ishdef = 15;
        app.state.rglpshdef[1][ishdef] = LpshdefT()[ArmedProbe];
        app.state.rglpshdef[1][ishdef].ishdef = ishdef;
        FLEET *lpfl = LpflStarsTestAddFleet(app, 1, idPlanetDeepSpace, ishdef, 1);
        lpfl->pt = pt;
        app.state.rglpbtlplan[1][0].iplrAttack = iplrAttackEveryone;
        app.state.rglpbtlplan[1][0].mdTarget1 = mdTargetAny;
        for (std::int16_t i = 0; i < cFleet; i++) {
            lpfl = LpflStarsTestAddFleet(app, 0, idPlanetDeepSpace, 0, 1);
            lpfl->pt = pt;
            lpfl->rgcsh[1] = 1;
        }
        app.state.rglpshdef[0][1].cExist += cFleet;
        app.state.rglpshdef[0][1].cBuilt += cFleet;
        ResetMessages(app);

        const auto idBattle = app.state.idBattle;
        DoBattles(app, 1);
        TEST_CHECK(app.state.idBattle == idBattle + 1);
        std::array<bool, 512> rgfSkipped{};
        std::int16_t cSkipped = 0;
        for (std::int16_t i = 0; i < app.state.cFleet; i++) {
            lpfl = app.state.rglpfl[i];
            if (lpfl && lpfl->iPlayer == 0 && lpfl->fSkipped()) {
                TEST_CHECK(!lpfl->fDead);
                rgfSkipped[lpfl->id] = true;
                cSkipped++;
            }
        }
        TEST_CHECK(cSkipped == (cFleet > 127 ? cFleet - 127 : 0));
        TEST_ASSERT(FStarsTestSaveGame(app));
        TEST_ASSERT(FStarsTestLoadPlayer(app, 0));
        bool fBattleReport = false;
        std::int16_t cNotice = 0;
        for (std::int16_t i = 0; i < app.state.cMsg; i++) {
            const auto mb = FGetNMsgbig(app, static_cast<MessageId>(i));
            TEST_ASSERT(mb);
            fBattleReport |= mb->wGoto == static_cast<MsgGoto>(idBattle | 0x4000);
            if (mb->iMsg == idmDueExcessiveFleetManeuveringBattleAreaFleets) {
                cNotice++;
                TEST_CHECK(mb->rgParam[0] == pt.x && mb->rgParam[1] == pt.y);
                TEST_CHECK(mb->wGoto & 0x8000);
                const auto idfl = static_cast<std::size_t>(mb->wGoto & 0x7fff);
                TEST_CHECK(idfl < rgfSkipped.size() && rgfSkipped[idfl]);
            }
        }
        TEST_CHECK(fBattleReport);
        TEST_CHECK(cNotice == (cSkipped != 0 ? 1 : 0));
        DestroyCurGame(app);
    }
}

TEST_LIST = {{"trader and technology outcomes return grouped values", test_trader_and_technology_results_are_grouped},
             {"CplrBattle starbase attacks only its target", test_CplrBattle_starbase_attacks_only_its_target},
             {"DoBattles reports delayed fleets", test_DoBattles_reports_delayed_fleets},
#ifdef STARS_UI_SDL
             {"battle replay reads exact wire bytes", test_battle_replay_bytes},
             {"BattlePlansDlg stores drop-down choices", test_BattlePlansDlg_stores_choices},
#endif
             {NULL, NULL}};
