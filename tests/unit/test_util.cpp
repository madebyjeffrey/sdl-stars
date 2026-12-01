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
#include <memory>
#include <mutex>
#include <new>
#include <optional>
#include <span>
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
#include <limits>
#include <string>
#include <string_view>

static std::string SzReadReportFile(const std::string &szFile) {
    NATIVEFILEOWNER lpfile(PfNativeOpen(szFile.c_str(), NATIVEFILEMODE::read), ICloseNativeFile);
    TEST_ASSERT_(lpfile, "open %s", szFile.c_str());
    const auto cb = CbNativeFile(lpfile.get());
    TEST_ASSERT(cb && *cb < 65536);
    std::string sz(static_cast<std::size_t>(*cb), '\0');
    TEST_ASSERT(CbReadNativeFile(lpfile.get(), std::as_writable_bytes(std::span{sz})) == sz.size());
    return sz;
}

static void test_ReportFilePath_write(void) {
#ifdef STARS_UI_SDL
    APPSESSION &app = ui::app;
#else
    APPSESSION &app = host::app;
#endif
    COMPATCALLBACKCONTEXTSCOPE callbackContext(&app);
    char szDir[cbTestPath];

    TEST_ASSERT(FStarsTestInit(app));
    TEST_ASSERT(FStarsTestDir("report-file-path", szDir, sizeof(szDir)));
    const std::string szDirectory = std::string(szDir) + chDirSep;
    const std::string szHeader = "Stars! " + std::string(SzVersion(app).data()) + "\r\n\r\n";
    for (const auto cch : {0u, 251u, 255u}) {
        const std::string szPrefix = "éééééééé";
        TEST_ASSERT(cch == 0 || szDirectory.size() + szPrefix.size() < cch);
        const std::string szBase = cch == 0 ? szDirectory + "report" :
            szDirectory + szPrefix + std::string(cch - szDirectory.size() - szPrefix.size(), 'a');
        TEST_ASSERT(CchCopyUtf8(std::span{app.state.szBase}, szBase) >= 0);
        for (const auto dt : {6, 7}) {
            const std::string szFile = szBase + (dt == 6 ? ".log" : ".chk");
            RemoveNativeFile(szFile.c_str());
            OutputSz(app, dt, "first Ω");
            TEST_ASSERT_(FFileExists(szFile.c_str()), "complete report path: %s", szFile.c_str());
            const auto szFirst = SzReadReportFile(szFile);
            TEST_CHECK(szFirst.starts_with(szHeader));
            TEST_CHECK(szFirst.ends_with(" - first Ω\r\n"));
            OutputSz(app, dt, "second");
            const auto szSecond = SzReadReportFile(szFile);
            TEST_CHECK(szSecond.starts_with(szFirst));
            TEST_CHECK(szSecond.ends_with(" - second\r\n"));
            TEST_CHECK(szSecond.find(szHeader, szHeader.size()) == std::string::npos);
            const char szSlice[] = {'v', '\xce', '\xa9', '!'};
            OutputSz(app, dt, std::string_view{szSlice, 3});
            TEST_CHECK(SzReadReportFile(szFile).ends_with(" - vΩ\r\n"));
            TEST_CHECK(std::string_view(app.state.szBase) == szBase);
            TEST_CHECK(RemoveNativeFile(szFile.c_str()) == 0);
        }
    }
}

static void CheckReportFilePathClear(const char *pszDirectory) {
#ifdef STARS_UI_SDL
    APPSESSION &app = ui::app;
#else
    APPSESSION &app = host::app;
#endif
    COMPATCALLBACKCONTEXTSCOPE callbackContext(&app);
    char szDir[cbTestPath];

    TEST_ASSERT(FStarsTestInit(app));
    TEST_ASSERT(FStarsTestDir(pszDirectory, szDir, sizeof(szDir)));
    const std::string szDirectory = std::string(szDir) + chDirSep;
    const std::string szPrefix = "éééééééé";
    TEST_ASSERT(szDirectory.size() + szPrefix.size() < 255);
    const std::string szBase = szDirectory + szPrefix + std::string(255 - szDirectory.size() - szPrefix.size(), 'a');
    TEST_ASSERT(CchCopyUtf8(std::span{app.state.szBase}, szBase) >= 0);
    const std::string szFile = szBase + ".chk";
    {
        NATIVEFILEOWNER lpfile(PfNativeOpen(szFile.c_str(), NATIVEFILEMODE::writeTruncate), ICloseNativeFile);
        TEST_ASSERT(lpfile);
        TEST_ASSERT(CbWriteNativeFile(lpfile.get(), std::as_bytes(std::span{"report", 6})) == 6);
    }
    ClearFile(app, 7);
    TEST_CHECK(!FFileExists(szFile.c_str()));
    TEST_CHECK(std::string_view(app.state.szBase) == szBase);
    const std::string szExtended = szBase.substr(0, 251) + ".hst";
    const std::string szCheck = szBase.substr(0, 251) + ".chk";
    TEST_ASSERT(CchCopyUtf8(std::span{app.state.szBase}, szExtended) >= 0);
    {
        NATIVEFILEOWNER lpfile(PfNativeOpen(szCheck.c_str(), NATIVEFILEMODE::writeTruncate), ICloseNativeFile);
        TEST_ASSERT(lpfile);
    }
    ClearFile(app, 7);
    TEST_CHECK(!FFileExists(szCheck.c_str()));
    TEST_CHECK(std::string_view(app.state.szBase) == szExtended);
}

static void test_ReportFilePath_clear(void) {
    CheckReportFilePathClear("clear-report-path");
}

static void test_ReportFilePath_clear_dotted_directory(void) {
    CheckReportFilePathClear("clear.report-path");
}

static void test_GetDateTimeSz_bounds(void) {
    char szDate[9];
    char szTime[9];
    char szShort[8];

    std::fill(std::begin(szShort), std::end(szShort), '#');
    TEST_CHECK(GetDateTimeSz(std::span{szDate}, std::span{szTime}));
    TEST_CHECK(szDate[2] == '/' && szDate[5] == '/' && szDate[8] == '\0');
    TEST_CHECK(szTime[2] == ':' && szTime[5] == ':' && szTime[8] == '\0');
    TEST_CHECK(!GetDateTimeSz(std::span{szShort}, std::span{szTime}));
    TEST_CHECK(std::string_view(szShort, sizeof(szShort)) == "########");
}

static void test_DecorateHullName_owned(void) {
#ifdef STARS_UI_SDL
    APPSESSION &app = ui::app;
#else
    APPSESSION &app = host::app;
#endif
    COMPATCALLBACKCONTEXTSCOPE callbackContext(&app);
    std::array<SHDEF, 16> rgshdef{};
    const char *rgszRoman[] = {"I", "II", "III", "IV", "V", "VI", "VII", "VIII", "IX", "X", "XI", "XII", "XIII", "XIV", "XV", "XVI"};
    const char *pszName = "東東東東東東東東東東X";

    TEST_ASSERT(FStarsTestInit(app));
    const auto iplr = app.state.idPlayer == 0 ? 1 : 0;
    auto *lpshdefSav = app.state.rglpshdef[iplr];
    app.state.rglpshdef[iplr] = rgshdef.data();
    for (auto &shdef : rgshdef) strcpy(shdef.hul.szClass, pszName);
    const auto szFirst = DecorateHullName(app, iplr, 0);
    for (int16_t ish = 0; ish < 16; ish++) {
        const auto szName = DecorateHullNameResult(app, iplr, ish);
        TEST_CHECK(std::string(pszName) + " (" + rgszRoman[ish] + ")" == szName.data());
        TEST_CHECK(szName.size() == szName.view().size());
        TEST_CHECK(FUtf8Valid(szName.data()));
    }
    TEST_CHECK(std::string(pszName) + " (I)" == szFirst.data());
    for (auto &shdef : rgshdef) shdef.fFree = 1;
    TEST_CHECK(DecorateHullName(app, iplr, 0)[0] == 0);
    rgshdef[0].fFree = 0;
    TEST_CHECK(!strcmp(DecorateHullName(app, iplr, 0).data(), pszName));
    rgshdef[1].fFree = 0;
    const auto idPlayerSav = app.state.idPlayer;
    app.state.idPlayer = iplr;
    TEST_CHECK(!strcmp(DecorateHullName(app, iplr, 1).data(), pszName));
    app.state.idPlayer = idPlayerSav;
    app.state.rglpshdef[iplr] = lpshdefSav;
}

static void test_PlayerName_owned_results(void) {
#ifdef STARS_UI_SDL
    APPSESSION &app = ui::app;
#else
    APPSESSION &app = host::app;
#endif
    COMPATCALLBACKCONTEXTSCOPE callbackContext(&app);
    char szResult[128];

    TEST_ASSERT(FStarsTestInit(app));
    strcpy(app.state.rgplr[0].szName, "Alpha");
    strcpy(app.state.rgplr[1].szName, "Beta");
    strcpy(app.state.szWork, "outer work");
    const auto szFirst = TextIO().pfnPlayerName(app, 0, 0, 0, 0, 0, nullptr);
    const auto szSecond = TextIO().pfnPlayerName(app, 1, 0, 0, 0, 0, nullptr);
    TEST_CHECK(!strcmp(app.state.szWork, "outer work"));
    CchSprintf(szResult, "%s|%s", szFirst.view(), szSecond.view());
    TEST_CHECK(!strcmp(szResult, "Alpha|Beta"));
    // The host status line writes into the same scratch buffer that used to
    // own the player-name argument.
    CchSprintf(app.state.szWork, "%s ready", szFirst.view());
    TEST_CHECK(!strcmp(app.state.szWork, "Alpha ready"));
    CchSprintf(szResult, "%s/%s", TextIO().pfnPlayerName(app, 0, 0, 0, 0, 0, nullptr).view(), TextIO().pfnPlayerName(app, 1, 0, 0, 0, 0, nullptr).view());
    TEST_CHECK(!strcmp(szResult, "Alpha/Beta"));
    CchSprintf(app.state.szWork, TextIO().pfnCompressed(app, idsSS).data(), TextIO().pfnPlayerName(app, 0, 1, 1, 1, 0, nullptr).view(), "ready");
    TEST_CHECK(!strcmp(app.state.szWork, "The Alphas are ready.                  "));
}

static void test_PlayerName_text_contract(void) {
#ifdef STARS_UI_SDL
    APPSESSION &app = ui::app;
#else
    APPSESSION &app = host::app;
#endif
    COMPATCALLBACKCONTEXTSCOPE callbackContext(&app);
    const struct {
        const char *pszName, *pszNames;
        int16_t fCapital, fPlural, fThe, grWord;
        const char *pszExpected;
    } rgCases[] = {
        {"Alpha", "", 0, 0, 0, 0, "Alpha"},
        {"Alpha", "", 0, 1, 1, 1, "the Alphas have"},
        {"Alpha", "", 1, 1, 1, 2, "The Alphas are"},
        {"Alpha   ", "", 0, 0, 0, 0, "Alpha"},
        {"Mass", "", 0, 1, 0, 0, "Mass"},
        {"horse", "", 0, 1, 0, 0, "horse"},
        {"Mouse", "Mice", 1, 1, 1, 0, "The Mice"},
        {"\xc3\x89toile", "\xc3\x89toiles", 0, 1, 0, 0, "\xc3\x89toiles"},
        {"", "", 0, 0, 0, 0, "Player 3's"},
        {"", "", 0, 1, 0, 1, "Player 3 has"},
        {"", "", 0, 1, 0, 2, "Player 3 is"},
        {"東東東東東東東東東東X", "", 1, 0, 1, 2, "The 東東東東東東東東東東X are"},
    };

    TEST_ASSERT(FStarsTestInit(app));
    for (const auto &item : rgCases) {
        strcpy(app.state.rgplr[2].szName, item.pszName);
        strcpy(app.state.rgplr[2].szNames, item.pszNames);
        const auto szName = TextIO().pfnPlayerName(app, 2, item.fCapital, item.fPlural, item.fThe, item.grWord, nullptr);
        TEST_CHECK(szName.view() == item.pszExpected);
        TEST_CHECK(szName.size() == std::strlen(item.pszExpected));
        TEST_CHECK(FUtf8Valid(szName.data()));
    }
}

static void test_FleetName_utf8_boundary(void) {
    std::array<char, 360> szDisplayLabel{};
    std::array<char, 360> szObjectName{};
#ifdef STARS_UI_SDL
    APPSESSION &app = ui::app;
#else
    APPSESSION &app = host::app;
#endif
    COMPATCALLBACKCONTEXTSCOPE callbackContext(&app);

    char szDir[cbTestPath];
    FLEET *lpfl;
    const char *pszName = "AAAAAAAAAAAAAAAAAAAAAAAAAAA\xc3\xa9";
    const char *psz;

    TEST_ASSERT(FStarsTestInit(app));
    TEST_ASSERT(FStarsTestDir("FleetName_utf8", szDir, sizeof(szDir)));
    TEST_ASSERT(FStarsTestNewGame(app, szDir, 12345, NULL, 0));
    TEST_ASSERT(FStarsTestLoadPlayer(app, 0));
    strcpy(app.state.rglpshdef[0][0].hul.szClass, pszName);
    lpfl = LpflStarsTestAddFleet(app, 0, idPlanetDeepSpace, 0, 1);
    lpfl->rgcsh[1] = 1;
    szDisplayLabel = PszFleetNameFromWord(app, 0x2000);
    psz = szDisplayLabel.data();
    TEST_CHECK(FUtf8Valid(psz));
    TEST_CHECK(strncmp(psz, "AAAAAAAAAAAAAAAAAAAAAAAAAAA+", 28) == 0);
    szObjectName = PszGetFleetName(app, lpfl->id);
    psz = szObjectName.data();
    TEST_CHECK(FUtf8Valid(psz));
}

// SpaceDockWithArmor returns a Space Dock design with cArmor Superlatanium
// (1500 dp each) in its shield/armor slot.
static SHDEF SpaceDockWithArmor(int16_t cArmor) {
    SHDEF shdef;

    memset(&shdef, 0, sizeof(shdef));
    shdef.hul = LphuldefFromId(ihuldefSpaceDock)->hul;
    shdef.det = detAll;
    shdef.hul.rghs[2].grhst = hstArmor;
    shdef.hul.rghs[2].iItem = iarmorSuperlatanium;
    shdef.hul.rghs[2].cItem = cArmor;
    return shdef;
}

// LoadPlayer loads player 1's turn file of a new tiny game, with or without
// Regenerating Shields.
static void LoadPlayer(APPSESSION &app, const char *pszTest, int16_t fRS) {
    char szDir[cbTestPath];

    TEST_ASSERT(FStarsTestInit(app));
    TEST_ASSERT(FStarsTestDir(pszTest, szDir, sizeof(szDir)));
    TEST_ASSERT(FStarsTestNewGame(app, szDir, 12345, NULL, 0));
    TEST_ASSERT(FStarsTestLoadPlayer(app, 0));
    SetRaceGrbit(&app.state.rgplr[0], ibitRaceRegeneratingShields, fRS);
}

static void test_UpdateShdefCost_armor(void) {
#ifdef STARS_UI_SDL
    APPSESSION &app = ui::app;
#else
    APPSESSION &app = host::app;
#endif
    COMPATCALLBACKCONTEXTSCOPE callbackContext(&app);

    SHDEF shdef;

    LoadPlayer(app, "UpdateShdefCost_armor", 0);
    shdef = SpaceDockWithArmor(20);
    UpdateShdefCost(app, &shdef);
    TEST_CHECK_(shdef.hul.dp == 250 + 30000, "dp %u", shdef.hul.dp);
    shdef = SpaceDockWithArmor(24);
    UpdateShdefCost(app, &shdef);
    TEST_CHECK_(shdef.hul.dp == 250 + 36000, "dp %u", shdef.hul.dp);
}

// Space Dock armor overflow: with RS the armor slot's strength was halved
// after it had overflowed signed 16 bits, so 24 Superlatanium (36000 dp)
// gave the hull about 50000 dp instead of 18250.
static void test_UpdateShdefCost_rs_armor_overflow(void) {
#ifdef STARS_UI_SDL
    APPSESSION &app = ui::app;
#else
    APPSESSION &app = host::app;
#endif
    COMPATCALLBACKCONTEXTSCOPE callbackContext(&app);

    SHDEF shdef;

    LoadPlayer(app, "UpdateShdefCost_rs_armor_overflow", 1);
    shdef = SpaceDockWithArmor(20);
    UpdateShdefCost(app, &shdef);
    TEST_CHECK_(shdef.hul.dp == 250 + 15000, "dp %u", shdef.hul.dp);
    shdef = SpaceDockWithArmor(24);
    UpdateShdefCost(app, &shdef);
    TEST_CHECK_(shdef.hul.dp == 250 + 18000, "dp %u", shdef.hul.dp);
}

// AddPursuer adds a player-0 fleet in deep space at pt whose second waypoint
// pursues fleet idTarget, last seen at ptTarget.
static FLEET *AddPursuer(APPSESSION &app, int16_t ish, POINT16 pt, int16_t idTarget, POINT16 ptTarget) {
    FLEET *lpfl;
    ORDER *lpord;

    lpfl = LpflStarsTestAddFleet(app, 0, idPlanetDeepSpace, ish, 1);
    lpfl->pt = pt;
    lpfl->lpplord->rgord()[0].pt = pt;
    lpfl->lpplord->iordMac = 2;
    lpfl->cord = 2;
    lpord = &lpfl->lpplord->rgord()[1];
    memset(lpord, 0, sizeof(*lpord));
    lpord->pt = ptTarget;
    lpord->id = idTarget;
    lpord->grobj = grobjFleet;
    lpord->iWarp = 5;
    return lpfl;
}

// When a pursued fleet is gone, ValidateWaypoints retargets each pursuer at a
// fleet where it was last seen. 2.6j RC3 added a first pass that skipped
// fleets another pursuer had already taken, spreading pursuers over the
// pieces of a split fleet; the jrc4 binary (0008:497a) dropped it again, so
// every pursuer takes the heaviest matching fleet.
static void test_ValidateWaypoints_pursuers_take_heaviest(void) {
#ifdef STARS_UI_SDL
    APPSESSION &app = ui::app;
#else
    APPSESSION &app = host::app;
#endif
    COMPATCALLBACKCONTEXTSCOPE callbackContext(&app);

    char    szDir[cbTestPath];
    const char *rgszAi[] = {"#1 4"};
    int16_t ish0;
    int16_t ish1;
    POINT16 ptFled;
    POINT16 ptStart;
    FLEET  *lpflHeavy;
    FLEET  *lpflLight;
    FLEET  *lpflA;
    FLEET   *lpflB;
    MdTarget mdTarget;
    int16_t  i;

    TEST_ASSERT(FStarsTestInit(app));
    TEST_ASSERT(FStarsTestDir("ValidateWaypoints_pursuers", szDir, sizeof(szDir)));
    TEST_ASSERT(FStarsTestNewGame(app, szDir, 12345, rgszAi, 1));
    TEST_ASSERT(FStarsTestLoadHost(app));
    for (ish0 = 0; ish0 < 16 && app.state.rglpshdef[0][ish0].fFree; ish0++) {
    }
    for (ish1 = 0; ish1 < 16 && app.state.rglpshdef[1][ish1].fFree; ish1++) {
    }
    TEST_ASSERT(ish0 < 16 && ish1 < 16);

    ptFled.x = 1200;
    ptFled.y = 1200;
    ptStart.x = 1100;
    ptStart.y = 1100;
    lpflHeavy = LpflStarsTestAddFleet(app, 1, idPlanetDeepSpace, ish1, 5);
    lpflLight = LpflStarsTestAddFleet(app, 1, idPlanetDeepSpace, ish1, 1);
    lpflHeavy->pt = ptFled;
    lpflLight->pt = ptFled;
    // Target the AI design's category ("Any" never matches exactly).
    mdTarget = FMatchTarget(app, lpflHeavy, mdTargetArmedShips, 1) ? mdTargetArmedShips : mdTargetUnarmedShips;
    TEST_ASSERT(FMatchTarget(app, lpflHeavy, mdTarget, 1) && FMatchTarget(app, lpflLight, mdTarget, 1));
    for (i = 0; i < app.state.rgcbtlplan[0]; i++)
        app.state.rglpbtlplan[0][i].mdTarget1 = mdTarget;
    lpflA = AddPursuer(app, ish0, ptStart, (1 << 9) | 400, ptFled);
    lpflB = AddPursuer(app, ish0, ptStart, (1 << 9) | 401, ptFled);

    ValidateWaypoints(app);
    TEST_CHECK_(lpflA->lpplord->rgord()[1].id == lpflHeavy->id, "first pursuer took %#x, heavy %#x", lpflA->lpplord->rgord()[1].id, lpflHeavy->id);
    TEST_CHECK_(lpflB->lpplord->rgord()[1].id == lpflHeavy->id, "second pursuer took %#x, heavy %#x light %#x", lpflB->lpplord->rgord()[1].id, lpflHeavy->id,
                lpflLight->id);
}

static void test_PtToScan_negative(void) {
#ifdef STARS_UI_SDL
    APPSESSION &app = ui::app;
#else
    APPSESSION &app = host::app;
#endif
    COMPATCALLBACKCONTEXTSCOPE callbackContext(&app);

    int16_t iZoomSav = app.state.iScanZoom;

    app.state.iScanZoom = zoom38;
    TEST_CHECK(PtToScan(app, -341) == -128);
    app.state.iScanZoom = zoom75;
    TEST_CHECK(PtToScan(app, -341) == -256);
    app.state.iScanZoom = zoom125;
    TEST_CHECK(PtToScan(app, -341) == -427);
    app.state.iScanZoom = zoom150;
    TEST_CHECK(PtToScan(app, -341) == -512);
    app.state.iScanZoom = (ScanZoom)(iZoomSav);
}

static void test_FLookupPart_host(void) {
#ifdef STARS_UI_SDL
    APPSESSION &app = ui::app;
#else
    APPSESSION &app = host::app;
#endif
    COMPATCALLBACKCONTEXTSCOPE callbackContext(&app);

    PART part{};
    NATIVEPARTCOMMONVIEW comPrior;
    ENGINE *pengine;
    int16_t cMassSav;
    int16_t idPlayerSav = app.state.idPlayer;

    app.state.idPlayer = iplrNone;
    TEST_CHECK(FLookupPartX(app, &part, hstEngine, iengineSettlersDelight) == mdPartAvailAvailable);
    TEST_CHECK(part.pengine() == LpengineFromId(iengineSettlersDelight));
    pengine = part.pengine();
    comPrior = part.pcom();
    part.hs.grhst = hstArmor;
    part.hs.iItem = 255;
    TEST_CHECK(FLookupPart(app, &part) == mdPartAvailInvalid);
    TEST_CHECK(part.pcom() == pengine && part.pcom().cMass() == pengine->cMass);
    TEST_CHECK(FLookupPartX(app, &part, hstArmor, 0) == mdPartAvailAvailable);
    TEST_CHECK(part.parmor() == rgarmor && comPrior == pengine);
    cMassSav = pengine->cMass;
    pengine->cMass = -32768;
    TEST_CHECK(comPrior.cMass() == -32768);
    pengine->cMass = cMassSav;
    app.state.idPlayer = idPlayerSav;
}

// Lookup's Other/unknown fallback is THING; cargo's default is FLEET. The
// shared frame must retain initialized cargo outside the eighteen-byte copy.
static void test_Xfer_lookup_and_cargo_fallbacks(void) {
#ifdef STARS_UI_SDL
    APPSESSION &app = ui::app;
#else
    APPSESSION &app = host::app;
#endif
    COMPATCALLBACKCONTEXTSCOPE callbackContext(&app);

    char szDir[cbTestPath];
    XFER xf{};
    THING *lpth;
    int16_t id;

    TEST_ASSERT(FStarsTestInit(app));
    TEST_ASSERT(FStarsTestDir("Xfer_fallbacks", szDir, sizeof(szDir)));
    TEST_ASSERT(FStarsTestNewGame(app, szDir, 12345, NULL, 0));
    TEST_ASSERT(FStarsTestLoadHost(app));
    while (app.state.cThing != 0) FreeLpth(app, app.state.lpThings);
    lpth = LpthNew(app, 0, ithMinefield);
    TEST_ASSERT(lpth != NULL);
    lpth->pt().Set({123, 456});
    id = lpth->idFull();
    xf.fl().rgwtMin[0] = 42;
    TEST_ASSERT(FLookupObject(app, grobjOther, id, xf.LookupTarget(grobjOther)));
    TEST_CHECK(xf.idObj() == id && xf.iPlayerObj() == 123);
    TEST_CHECK(ChgCargo(app, static_cast<GrobjClass>(3), id, static_cast<MineralType>(0), 0,
                        xf.CargoTarget(static_cast<GrobjClass>(3))) == 42);
    TEST_CHECK(ChgCargo(app, grobjOther, id, static_cast<MineralType>(0), 0, xf.CargoTarget(grobjOther)) == 0);
    TEST_CHECK(xf.th().idFull() == id && xf.th().pt().x() == 123 && xf.th().pt().y() == 456);
}


#ifdef STARS_UI_SDL
static void test_TransferStuff_restores_borrowed_frame_on_lookup_failure(void) {
#ifdef STARS_UI_SDL
    APPSESSION &app = ui::app;
#else
    APPSESSION &app = host::app;
#endif
    COMPATCALLBACKCONTEXTSCOPE callbackContext(&app);

    XFER rgSaved[2]{};
    XFER *pxferSav;
    MdXfer mdXferSav;

    TEST_ASSERT(FStarsTestInit(app));
    pxferSav = app.state.pxfer; mdXferSav = app.lpui->mdXferDlg;
    app.state.pxfer = rgSaved; app.lpui->mdXferDlg = mdXferShips;
    TEST_CHECK(!TransferStuff(app, std::numeric_limits<std::int16_t>::max(), grobjPlanet, 0, grobjOther, mdXferCargo));
    TEST_CHECK(app.state.pxfer == rgSaved && app.lpui->mdXferDlg == mdXferShips);
    app.state.pxfer = pxferSav; app.lpui->mdXferDlg = mdXferSav;
}
#endif

static std::string SzObjectNameBytes(const std::array<char, 360> &sz) { return sz.data(); }
static void test_ObjectName_contract(void) {
#ifdef STARS_UI_SDL
    APPSESSION &app = ui::app;
#else
    APPSESSION &app = host::app;
#endif
    COMPATCALLBACKCONTEXTSCOPE callbackContext(&app);
    FLEET fl{};
    FLEET *rgpfl[1] = {&fl};
    FLEET **rglpflSav;
    THING th{};
    THING *lpthSav;
    std::int16_t cFleetSav, cThingSav;
    std::int16_t rgParams[1]{};
    std::uint16_t cPlayer0Sav, cPlayer1Sav;
    TEST_ASSERT(FStarsTestInit(app));
    app.state.rgidPlan[0] = 0;
    const auto szPlanet = PszGetPlanetName(app, 0);
    const auto szPlanetResult = PszGetPlanetNameResult(app, 0);
    TEST_CHECK(szPlanetResult.view() == "007" && szPlanetResult.size() == 3);
    TEST_CHECK(PszGetPlanetNameResult(app, static_cast<std::int16_t>(0x8000)).view() == "Orbiting 007");
    TEST_CHECK(SzObjectNameBytes(PszGetPlanetName(app, 0)) == "007");
    TEST_CHECK(SzObjectNameBytes(PszGetPlanetName(app, static_cast<std::int16_t>(0x8000))) == "Orbiting 007");
    TEST_CHECK(std::string_view(app.state.szWork) == "Orbiting 007");
    TEST_CHECK(std::string_view(PszFormatString(app, "\\p|\\w", std::span<const std::int16_t>{rgParams}).data()) == "007|007");
    app.state.idPlayer = 0;
    CchCopyUtf8Prefix(std::span{app.state.rgplr[1].szName}, "Race-\xce\xa9");
    const auto szFleetResult = PszGetFleetNameResult(app, 512);
    TEST_CHECK(szFleetResult.view() == "Race-\xce\xa9 Fleet #1");
    TEST_CHECK(szFleetResult.size() == std::string_view{"Race-\xce\xa9 Fleet #1"}.size());
    TEST_CHECK(SzObjectNameBytes(PszGetFleetName(app, 0)) == "Fleet #1");
    TEST_CHECK(SzObjectNameBytes(PszGetFleetName(app, 512)) == "Race-\xce\xa9 Fleet #1");
    rglpflSav = app.state.rglpfl; cFleetSav = app.state.cFleet;
    cPlayer0Sav = app.state.rgplr[0].cFleet; cPlayer1Sav = app.state.rgplr[1].cFleet;
    app.state.rglpfl = rgpfl; app.state.cFleet = 1; app.state.rgplr[0].cFleet = 1;
    auto szCustom = std::to_array("Scout-\xce\xa9");
    fl.lpszName = szCustom.data();
    TEST_CHECK(SzObjectNameBytes(PszGetFleetName(app, 0)) == "Scout-\xce\xa9");
    fl.id = 512; fl.iPlayer = 1;
    app.state.rgplr[0].cFleet = 0; app.state.rgplr[1].cFleet = 1;
    TEST_CHECK(SzObjectNameBytes(PszGetFleetName(app, 512)) == "Race-\xce\xa9 Scout-\xce\xa9");
    TEST_CHECK(std::string_view(app.state.szWork) == "Race-\xce\xa9 Scout-\xce\xa9");
    const auto szFleet = PszGetFleetName(app, 512);
    rgParams[0] = 512;
    TEST_CHECK(std::string_view(PszFormatString(app, "\\s|\\w", std::span<const std::int16_t>{rgParams}).data()) == "Race-\xce\xa9 Scout-\xce\xa9|Race-\xce\xa9 Scout-\xce\xa9");
    app.state.rglpfl = rglpflSav; app.state.cFleet = cFleetSav;
    app.state.rgplr[0].cFleet = cPlayer0Sav; app.state.rgplr[1].cFleet = cPlayer1Sav;
    struct CASE { std::uint16_t ith, iWarp, iplr; const char *psz; };
    const CASE rgCases[] = {
        {ithMinefield, 0, 0, "Standard Mine Field"}, {ithMinefield, 0, 1, "Race-\xce\xa9 Standard Mine Field"},
        {ithMineralPacket, 0, 0, "Salvage "}, {ithMineralPacket, 1, 0, "Mineral Packet"},
        {ithMineralPacket, 1, 1, "Race-\xce\xa9 Mineral Packet"}, {ithWormhole, 0, 0, "Wormhole"},
        {ithMysteryTrader, 0, 0, "Mystery Trader"}, {7, 0, 0, ""}
    };
    lpthSav = app.state.lpThings; cThingSav = app.state.cThing;
    app.state.lpThings = &th; app.state.cThing = 1;
    for (const auto &cs : rgCases) {
        th = THING{}; th.SetIth(cs.ith); th.SetIplr(cs.iplr);
        if (cs.ith == ithMineralPacket) th.thp().SetIWarp(cs.iWarp);
        TEST_CHECK(SzObjectNameBytes(PszGetThingName(app, static_cast<std::int16_t>(th.idFull()))) == cs.psz);
        TEST_MSG("thing %d, warp %d, player %d: expected [%s], got [%s]", cs.ith, cs.iWarp, cs.iplr, cs.psz, app.state.szWork);
        TEST_CHECK(std::string_view(app.state.szWork) == cs.psz);
    }
    TEST_CHECK(SzObjectNameBytes(PszGetThingName(app, static_cast<std::int16_t>(th.idFull() + 1))).empty());
    th.SetIth(ithWormhole);
    const auto szThing = PszGetThingName(app, static_cast<std::int16_t>(th.idFull()));
    rgParams[0] = static_cast<std::int16_t>(th.idFull());
    TEST_CHECK(std::string_view(PszFormatString(app, "\\g|\\w", std::span<const std::int16_t>{rgParams}).data()) == "Wormhole|Wormhole");
    CchCopyUtf8Prefix(std::span{app.state.szWork}, "scratch changed");
    TEST_CHECK(std::string_view(szPlanet.data()) == "007");
    TEST_CHECK(std::string_view(szFleet.data()) == "Race-\xce\xa9 Scout-\xce\xa9");
    TEST_CHECK(std::string_view(szThing.data()) == "Wormhole");
    app.state.lpThings = lpthSav; app.state.cThing = cThingSav;
}

static void test_FLookupFleet_runtime_prefix(void) {
#ifdef STARS_UI_SDL
    APPSESSION &app = ui::app;
#else
    APPSESSION &app = host::app;
#endif
    COMPATCALLBACKCONTEXTSCOPE callbackContext(&app);
    char szDir[cbTestPath];
    FLEET fl;
    FLEET *lpfl;
    PLORD *lpplordOriginal;
    std::int32_t lPowerOriginal;
    TEST_ASSERT(FStarsTestInit(app));
    TEST_ASSERT(FStarsTestDir("fleet-runtime-prefix", szDir, sizeof(szDir)));
    TEST_ASSERT(FStarsTestNewGame(app, szDir, 12345, nullptr, 0));
    TEST_ASSERT(FStarsTestLoadHost(app));
    TEST_ASSERT(app.state.cFleet > 0);
    lpfl = app.state.rglpfl[0];
    TEST_ASSERT(lpfl && lpfl->lpplord && lpfl->lpplord->iordMax >= 2);
    lpplordOriginal = lpfl->lpplord;
    lPowerOriginal = lpfl->lPower;
    fl = *lpfl;
    fl.lpplord = LpplAlloc<PLORD>(app, sizeof(ORDER), 2, htOrd);
    fl.lpplord->rgord()[0] = lpplordOriginal->rgord()[0];
    fl.lpplord->rgord()[1] = fl.lpplord->rgord()[0];
    fl.lpplord->rgord()[1].pt.x++;
    fl.lpplord->iordMac = 2;
    fl.cord = 2;
    fl.iplan = 14;
    fl.bUnused = 201;
    fl.rgwtMin[4] = 12345;
    fl.lPower = lPowerOriginal + 1;
    app.state.gd.fGeneratingTurn = true;
    TEST_ASSERT(FLookupFleet(app, idWriteBack, &fl));
    TEST_CHECK(lpfl->cord == 2 && lpfl->iplan == 14 && lpfl->bUnused == 201 && lpfl->rgwtMin[4] == 12345);
    TEST_CHECK(lpfl->lpplord == lpplordOriginal && lpfl->lPower == lPowerOriginal);
    TEST_CHECK(lpfl->lpplord->iordMac == 2 && lpfl->lpplord->rgord()[1].pt.x == fl.lpplord->rgord()[1].pt.x);
    FreePl(app, fl.lpplord);
    app.state.gd.fGeneratingTurn = false;
}

TEST_LIST = {
    {"fleet writeback copies the runtime prefix and preserves owned pointers", test_FLookupFleet_runtime_prefix},
    {"reports write and append complete UTF-8 paths", test_ReportFilePath_write},
    {"reports clear complete UTF-8 paths", test_ReportFilePath_clear},
    {"reports clear extensionless game paths inside dotted directories", test_ReportFilePath_clear_dotted_directory},
    {"date and time outputs require bounded destinations", test_GetDateTimeSz_bounds},
    {"object names retain planet, fleet, thing and work-buffer behavior", test_ObjectName_contract},
    {"hull-name values retain duplicate ordinals and UTF-8 byte budgets", test_DecorateHullName_owned},
    {"player-name values survive other lookups and scratch formatting", test_PlayerName_owned_results},
    {"player-name values retain grammar and UTF-8 byte budgets", test_PlayerName_text_contract},
#ifdef STARS_UI_SDL
    {"transfer lookup failure restores the outer borrowed frame", test_TransferStuff_restores_borrowed_frame_on_lookup_failure},
#endif
{"transfer lookup/cargo fallbacks retain prefix and tail", test_Xfer_lookup_and_cargo_fallbacks},
             {"FLookupPart host sentinel", test_FLookupPart_host},
             {"generated fleet names preserve complete UTF-8", test_FleetName_utf8_boundary},
             {"PtToScan negative coordinates", test_PtToScan_negative},
             {"ValidateWaypoints pursuers take the heaviest fleet", test_ValidateWaypoints_pursuers_take_heaviest},
             {"UpdateShdefCost armor", test_UpdateShdefCost_armor},
             {"UpdateShdefCost RS armor overflow", test_UpdateShdefCost_rs_armor_overflow},
             {NULL, NULL}};
