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
[[maybe_unused]] static char szTestLiteral1[] = "\xf0\x9f\x98\x80";

#include "stars_test.h"
#include <algorithm>
#include <iterator>

static bool FGetPrevLogRtForTest(APPSESSION &app, HDR &hdr, std::span<std::uint8_t> rgbPayload) {
    const auto hdrPrev = FGetPrevLogRt(app, rgbPayload);
    if (!hdrPrev) return false;
    hdr = *hdrPrev;
    return true;
}

static int cFileInputCalls;
static int cFileInputDirty;
static std::string szFileInputAttempt;
static void CaptureFileInput(APPSESSION &, std::string_view psz, MdOpenFlags) {
    ++cFileInputCalls;
    szFileInputAttempt = psz;
    StarsThrowError(starsErrorFile, idsCantOpenFile);
}
static std::int16_t RejectFileInputCreate(APPSESSION &app, DtFileType, std::int16_t, std::optional<std::string_view>) {
    ++cFileInputCalls;
    szFileInputAttempt = app.state.szBase;
    return 0;
}
static void MutateFileInputOnDirty(APPSESSION &app, std::int16_t fDirty) {
    if (fDirty) {
        ++cFileInputDirty;
        CchCopyUtf8(std::span{app.state.szWork}, "changed-by-metadata");
    }
    DirtyGame(app, fDirty);
}

static void test_LoadGame_filename_admission(void) {
#ifdef STARS_UI_SDL
    APPSESSION &app = ui::app;
#else
    APPSESSION &app = host::app;
#endif
    COMPATCALLBACKCONTEXTSCOPE callbackContext(&app);
    TEST_ASSERT(FStarsTestInit(app));
    RECORDIO io = RecordIO();
    io.pfnStreamOpen = CaptureFileInput;
    RECORDIOSCOPE recordScope(io);
    char szBad[] = "\xff";
    app.state.ini.fLogging = 1;
    TEST_ASSERT(CchCopyUtf8(std::span{app.state.szBase}, "preserved") >= 0);
    app.state.gd.fFleetLinkValid = 1;
    app.state.game.turn = 73;
    cFileInputCalls = 0;
    TEST_CHECK(!FLoadGame(app, szBad, "hst"));
    TEST_ASSERT_(cFileInputCalls == 0, "invalid filename reached open as %s", szFileInputAttempt.c_str());
    TEST_CHECK(std::string_view(app.state.szBase) == "preserved");
    TEST_CHECK(app.state.gd.fFleetLinkValid && app.state.game.turn == 73);
    const std::string szOversize(256, 'a');
    const std::array<std::string_view, 3> rgszBad = {std::string_view{}, std::string_view{"a\0b", 3}, szOversize};
    for (const auto sz : rgszBad) {
        cFileInputCalls = 0;
        TEST_CHECK(!FLoadGame(app, sz, "hst"));
        TEST_CHECK(cFileInputCalls == 0 && std::string_view(app.state.szBase) == "preserved");
        TEST_CHECK(app.state.gd.fFleetLinkValid && app.state.game.turn == 73);
    }
    const std::array<std::string_view, 13> rgszExtBad = {"", "hs", "hsx", "hstx", "m0", "m17", "m-1", "m+1", "m1x", "m999999999999", "r1", "\xff", std::string_view{"m1\0x", 4}};
    for (const auto sz : rgszExtBad) {
        cFileInputCalls = 0;
        TEST_CHECK(!FLoadGame(app, "preserved", sz));
        TEST_CHECK(cFileInputCalls == 0 && std::string_view(app.state.szBase) == "preserved");
        TEST_CHECK(app.state.gd.fFleetLinkValid && app.state.game.turn == 73);
    }
    const std::string szMax(255, 'a');
    for (const auto sz : std::array<std::string_view, 7>{"hst", "HST", "m1", "M16", "x1", "h16", "m01"}) {
        cFileInputCalls = 0;
        TEST_CHECK(!FLoadGame(app, szMax, sz));
        TEST_CHECK(cFileInputCalls == 1 && szFileInputAttempt == szMax + ".xy");
        TEST_CHECK(app.state.hf == -1 && !FStarsRecoveryActive() && !FStarsErrorPending());
    }
}

static void test_WriteLog_filename_admission(void) {
#ifdef STARS_UI_SDL
    APPSESSION &app = ui::app;
#else
    APPSESSION &app = host::app;
#endif
    COMPATCALLBACKCONTEXTSCOPE callbackContext(&app);
    TEST_ASSERT(FStarsTestInit(app));
    RECORDIO io = RecordIO();
    io.pfnFCreateFile = RejectFileInputCreate;
    RECORDIOSCOPE recordScope(io);
    char szBad[] = "\xff";
    app.state.idPlayer = iplrNone;
    TEST_ASSERT(CchCopyUtf8(std::span{app.state.szBase}, "preserved") >= 0);
    cFileInputCalls = 0;
    TEST_CHECK(!FWriteLogFile(app, szBad, 0));
    TEST_ASSERT(cFileInputCalls == 0);
    TEST_CHECK(std::string_view(app.state.szBase) == "preserved");
    app.state.idPlayer = 0;
    app.state.game.cPlayer = 1;
    app.state.rgplr[0].fAi = 0;
    app.state.vrgZipProd[0] = ZIPPRODQ{};
    app.state.rgplr[0].zpq1.fNoResearch = 1;
    app.state.hdrPrev.rt = rtEOF;
    app.state.fLogOff = 0;
    app.state.imemLogCur = 0;
    const std::string szOversize(256, 'a');
    const std::array<std::string_view, 4> rgszBad = {std::string_view{}, "\xff", std::string_view{"a\0b", 3}, szOversize};
    for (const auto sz : rgszBad) {
        cFileInputCalls = 0;
        app.state.game.fDirty = 0;
        TEST_CHECK(!FWriteLogFile(app, sz, 0));
        TEST_CHECK(cFileInputCalls == 0 && std::string_view(app.state.szBase) == "preserved");
        TEST_CHECK(app.state.imemLogCur == 0 && app.state.hdrPrev.rt == rtEOF && !app.state.game.fDirty);
    }
    RECORDIO ioDirty = RecordIO();
    ioDirty.pfnDirtyGame = MutateFileInputOnDirty;
    RECORDIOSCOPE dirtyScope(ioDirty);
    TEST_ASSERT(CchCopyUtf8(std::span{app.state.szWork}, "owned-before-metadata") >= 0);
    cFileInputCalls = cFileInputDirty = 0;
    TEST_CHECK(!FWriteLogFile(app, app.state.szWork, 0));
    TEST_CHECK(cFileInputCalls == 1 && cFileInputDirty == 1);
    TEST_CHECK(szFileInputAttempt == "owned-before-metadata");
    TEST_CHECK(app.state.imemLogCur == 4 && app.state.game.fDirty);
}

static void test_LoadGame_owned_inputs(void) {
#ifdef STARS_UI_SDL
    APPSESSION &app = ui::app;
#else
    APPSESSION &app = host::app;
#endif
    COMPATCALLBACKCONTEXTSCOPE callbackContext(&app);
    char szDir[cbTestPath];
    TEST_ASSERT(FStarsTestInit(app));
    TEST_ASSERT(FStarsTestDir("owned-load-inputs", szDir, sizeof(szDir)));
    TEST_ASSERT(FStarsTestNewGame(app, szDir, 12345, nullptr, 0));
    const std::string szBase = app.state.szBase;
    TEST_ASSERT(FStarsTestLoadPlayer(app, 0));
    TEST_ASSERT(app.state.cFleet != 0);
    const auto id = app.state.rglpfl[0]->id;
    TEST_ASSERT(LogChangeName(app, grobjFleet, id, "Orders-Ω"));
    const std::string szGuarded = szBase + "!";
    TEST_ASSERT(FWriteLogFile(app, std::string_view{szGuarded.data(), szBase.size()}, 0));
    TEST_CHECK(FFileExists((szBase + ".x1").c_str()));
    for (int i = 0; i < 5; ++i) {
        DestroyCurGame(app);
        std::string szFull = szBase + ".m1";
        std::string_view pszFileName{szGuarded.data(), szBase.size()};
        std::string_view pszExt{"m1!", 2};
        if (i == 1 || i == 3) {
            TEST_ASSERT(CchCopyUtf8(std::span{app.state.szBase}, i == 3 ? szFull : szBase) >= 0);
            pszFileName = app.state.szBase;
            if (i == 3) pszExt = {app.state.szBase + szBase.size() + 1, 2};
        } else if (i == 2) {
            TEST_ASSERT(CchCopyUtf8(std::span{app.state.szWork}, szBase) >= 0);
            pszFileName = app.state.szWork;
        } else if (i == 4) {
            pszFileName = szFull;
        }
        TEST_ASSERT(FLoadGame(app, pszFileName, pszExt));
        TEST_CHECK(app.state.game.turn == 0 && app.state.idPlayer == 0);
        TEST_CHECK(std::string_view(app.state.szBase) == szBase);
        TEST_CHECK(std::string_view(PszGetFleetName(app, id).data()) == "Orders-Ω");
        TEST_CHECK(app.state.hf == -1 && !FStarsRecoveryActive() && !FStarsErrorPending());
    }
    DestroyCurGame(app);
}

static bool fCloseSizeSource;
static int cClosedSizeSources;
static void OpenSizeSource(APPSESSION &app, std::string_view psz, MdOpenFlags md) {
    StreamOpen(app, psz, md);
    fCloseSizeSource = psz.ends_with(".m1");
}
static void ReadSizeSource(APPSESSION &app) {
    ReadRt(app);
    if (fCloseSizeSource && app.state.hdrCur.rt == rtEOF) {
        StreamClose(app);
        cClosedSizeSources++;
    }
}
static void test_Load_requires_size_result(void) {
#ifdef STARS_UI_SDL
    APPSESSION &app = ui::app;
#else
    APPSESSION &app = host::app;
#endif
    COMPATCALLBACKCONTEXTSCOPE callbackContext(&app);
    char szDir[cbTestPath];

    TEST_ASSERT(FStarsTestInit(app));
    TEST_ASSERT(FStarsTestDir("load-size-result", szDir, sizeof(szDir)));
    TEST_ASSERT(FStarsTestNewGame(app, szDir, 12345, nullptr, 0));
    DestroyCurGame(app);
    fCloseSizeSource = false; cClosedSizeSources = 0;
    RECORDIO io = RecordIO();
    io.pfnStreamOpen = OpenSizeSource;
    io.pfnReadRt = ReadSizeSource;
    RECORDIOSCOPE recordScope(io);
    TEST_CHECK(!FLoadGame(app, app.state.szBase, "m1"));
    TEST_CHECK(cClosedSizeSources == 1 && app.state.hf == -1 && !FStarsErrorPending());
}

// ScanCloakedStarbase puts a player-0 fleet with a dScanRange2 penetrating
// scanner 100 ly from player 1's homeworld, whose starbase design has
// lVisible lVis2, and returns what SetVisPFFleets lets player 0 see of it.
static DetType DetScanCloakedStarbase(APPSESSION &app, const char *pszTest, int16_t dScanRange2, int32_t lVis2) {
    char        szDir[cbTestPath];
    const char *rgszAi[] = {"#1 4"};
    PLANET     *lppl0;
    PLANET     *lppl1;
    FLEET      *lpfl;
    int16_t     ish;
    int16_t     i;

    TEST_ASSERT(FStarsTestInit(app));
    TEST_ASSERT(FStarsTestDir(pszTest, szDir, sizeof(szDir)));
    TEST_ASSERT(FStarsTestNewGame(app, szDir, 12345, rgszAi, 1));
    TEST_ASSERT(FStarsTestLoadHost(app));
    lppl0 = LpplStarsTestHomeworld(app, 0);
    lppl1 = LpplStarsTestHomeworld(app, 1);
    TEST_ASSERT(lppl0 != NULL && lppl1 != NULL && lppl1->fStarbase);

    for (ish = 0; ish < 16 && app.state.rglpshdef[0][ish].fFree; ish++) {
    }
    TEST_ASSERT(ish < 16);
    app.state.rglpshdef[0][ish].dScanRange = 0;
    app.state.rglpshdef[0][ish].dScanRange2 = dScanRange2;
    lpfl = LpflStarsTestAddFleet(app, 0, lppl0->id, ish, 1);
    lpfl->idPlanet = idPlanetDeepSpace;
    lpfl->pt.x = app.state.rgptPlan[lppl1->id].x + 100;
    lpfl->pt.y = app.state.rgptPlan[lppl1->id].y;
    app.state.rglpshdefSB[1][lppl1->isb].SetLVisible(lVis2);

    for (i = 0; i < app.state.cPlanet; i++) {
        app.state.lpPlanets[i].fInclude = 0;
        app.state.lpPlanets[i].det = detNone;
    }
    app.state.gd.fGeneratingTurn = 1;
    SetVisPFFleets(app, 0);
    return lppl1->fInclude ? (DetType)lppl1->det : detNone;
}

// A starbase cloaked to lVisible 2500 (seen at half range) 100 ly away is
// within a 600 ly scanner's reduced 300 ly.
static void test_SetVisPFFleets_cloaked_starbase(void) {
#ifdef STARS_UI_SDL
    APPSESSION &app = ui::app;
#else
    APPSESSION &app = host::app;
#endif
    COMPATCALLBACKCONTEXTSCOPE callbackContext(&app);

    DetType det;

    det = DetScanCloakedStarbase(app, "SetVisPFFleets_cloaked_starbase", 600, 2500);
    TEST_CHECK_(det >= detSome, "det %d", det);
}

// ISB vs scanning: lRadius2 * lVis2 overflowed 32 bits for scanners over
// about 463 ly, so a lightly cloaked starbase was only obscured.
static void test_SetVisPFFleets_cloaked_starbase_long_range(void) {
#ifdef STARS_UI_SDL
    APPSESSION &app = ui::app;
#else
    APPSESSION &app = host::app;
#endif
    COMPATCALLBACKCONTEXTSCOPE callbackContext(&app);

    DetType det;

    det = DetScanCloakedStarbase(app, "SetVisPFFleets_cloaked_starbase_long_range", 600, 9000);
    TEST_CHECK_(det >= detSome, "det %d", det);
}

// Claim Adjuster turn files: other players' records were written at full
// detail so a CA player gets their habitat, which also sent their tech,
// research, traits, production template and relations.
static void test_FWriteDataFile_claim_adjuster_sees_only_habitat(void) {
#ifdef STARS_UI_SDL
    APPSESSION &app = ui::app;
#else
    APPSESSION &app = host::app;
#endif
    COMPATCALLBACKCONTEXTSCOPE callbackContext(&app);

    const int8_t rgAttrZero[16] = {}, rgTechZero[6] = {};
    const uint32_t rgResZero[6] = {};

    char        szDir[cbTestPath];
    const char *rgszAi[] = {"#1 4"};
    PLANET     *lppl1;
    PLAYER      plrAi;
    int16_t     ish;

    TEST_ASSERT(FStarsTestInit(app));
    TEST_ASSERT(FStarsTestDir("FWriteDataFile_claim_adjuster", szDir, sizeof(szDir)));
    TEST_ASSERT(FStarsTestNewGame(app, szDir, 12345, rgszAi, 1));
    TEST_ASSERT(FStarsTestLoadHost(app));
    SetRaceStat(&app.state.rgplr[0], rsMajorAdv, raTerra);
    lppl1 = LpplStarsTestHomeworld(app, 1);
    TEST_ASSERT(lppl1 != NULL);
    for (ish = 0; ish < 16 && app.state.rglpshdef[0][ish].fFree; ish++) {
    }
    TEST_ASSERT(ish < 16);
    LpflStarsTestAddFleet(app, 0, lppl1->id, ish, 1);
    TEST_ASSERT(FStarsTestSaveHost(app));
    TEST_ASSERT(FStarsTestGenerate(app));

    TEST_ASSERT(FStarsTestLoadHost(app));
    plrAi = app.state.rgplr[1];
    TEST_ASSERT(plrAi.grbitAttr != 0 || plrAi.rgAttr[0] != 0);
    TEST_ASSERT(FStarsTestLoadPlayer(app, 0));
    TEST_ASSERT_(app.state.rgplr[1].fInclude, "player 0 doesn't see the AI");
    TEST_CHECK(memcmp(app.state.rgplr[1].rgEnvVar, plrAi.rgEnvVar, 3) == 0);
    TEST_CHECK(memcmp(app.state.rgplr[1].rgEnvVarMin, plrAi.rgEnvVarMin, 3) == 0);
    TEST_CHECK(memcmp(app.state.rgplr[1].rgEnvVarMax, plrAi.rgEnvVarMax, 3) == 0);
    TEST_CHECK_(app.state.rgplr[1].grbitAttr == 0, "traits %#lx", (unsigned long)app.state.rgplr[1].grbitAttr);
    TEST_CHECK(memcmp(app.state.rgplr[1].rgAttr, rgAttrZero, 16) == 0);
    TEST_CHECK(memcmp(app.state.rgplr[1].rgTech, rgTechZero, 6) == 0);
    TEST_CHECK(memcmp(app.state.rgplr[1].rgResSpent, rgResZero, sizeof(plrAi.rgResSpent)) == 0);
    TEST_CHECK(app.state.rgplr[1].pctResearch == 0 && app.state.rgplr[1].lResLastYear == 0 && app.state.rgplr[1].pctIdealGrowth == 0);
}

// Format 2.85 is UTF-8; older and newer formats are refused.
static int16_t FSetHostVersion(APPSESSION &app, int16_t verMinor) {
    char  szFile[cbTestPath];
    uint8_t rgbVersion[2];
    uint16_t wVersion;
    FILE *fp;

    snprintf(szFile, sizeof(szFile), "%s.hst", app.state.szBase);
    fp = fopen(szFile, "r+b");
    if (fp == NULL)
        return 0;
    // The RTBOF record follows its 2-byte header and isn't encrypted.
    fseek(fp, 2 + 8, SEEK_SET);
    if (fread(rgbVersion, sizeof(rgbVersion), 1, fp) != 1) {
        fclose(fp);
        return 0;
    }
    wVersion = rgbVersion[0] | (uint16_t(rgbVersion[1]) << 8);
    if (verMinor < 0) {
        fclose(fp);
        return (wVersion >> 12) == 2 && ((wVersion >> 5) & 127) == 85 && (wVersion & 31) == 0;
    }
    wVersion = (wVersion & 0xf01f) | ((uint16_t(verMinor) & 127) << 5);
    rgbVersion[0] = (uint8_t)wVersion; rgbVersion[1] = (uint8_t)(wVersion >> 8);
    fseek(fp, 2 + 8, SEEK_SET);
    fwrite(rgbVersion, sizeof(rgbVersion), 1, fp);
    fclose(fp);
    return 1;
}

static void test_WriteBOF_writes_version_2_85(void) {
#ifdef STARS_UI_SDL
    APPSESSION &app = ui::app;
#else
    APPSESSION &app = host::app;
#endif
    COMPATCALLBACKCONTEXTSCOPE callbackContext(&app);

    char szDir[cbTestPath];

    TEST_ASSERT(FStarsTestInit(app));
    TEST_ASSERT(FStarsTestDir("WriteBOF_version", szDir, sizeof(szDir)));
    TEST_ASSERT(FStarsTestNewGame(app, szDir, 12345, NULL, 0));
    TEST_CHECK_(FSetHostVersion(app, -1), "host file isn't 2.85");

    TEST_ASSERT(FSetHostVersion(app, 83));
    TEST_CHECK_(!FStarsTestLoadHost(app), "a 2.83 host file loaded");
    TEST_ASSERT(FSetHostVersion(app, 86));
    TEST_CHECK_(!FStarsTestLoadHost(app), "a 2.86 host file loaded");
}

static void test_FOpenFile_reports_unsupported_versions_and_corruption(void) {
#ifdef STARS_UI_SDL
    APPSESSION &app = ui::app;
#else
    APPSESSION &app = host::app;
#endif
    COMPATCALLBACKCONTEXTSCOPE callbackContext(&app);

    char  szDir[cbTestPath];
    char  szFile[cbTestPath];
    FILE *fp;
    HDR   hdr;

    TEST_ASSERT(FStarsTestInit(app));
    TEST_ASSERT(FStarsTestDir("FOpenFile_versions", szDir, sizeof(szDir)));
    TEST_ASSERT(FStarsTestNewGame(app, szDir, 12345, NULL, 0));
    app.state.idsFileError = 0;
    TEST_CHECK_(FStarsTestLoadHost(app), "current-format host file was rejected");
    TEST_CHECK(app.state.idsFileError == 0);

    TEST_ASSERT(FSetHostVersion(app, 83));
    app.state.idsFileError = 0;
    TEST_CHECK(!FStarsTestLoadHost(app));
    TEST_CHECK(app.state.idsFileError == idsSorryFileCreatedOlderVersionStarsIncompatible);

    TEST_ASSERT(FSetHostVersion(app, 86));
    app.state.idsFileError = 0;
    TEST_CHECK(!FStarsTestLoadHost(app));
    TEST_CHECK(app.state.idsFileError == idsFileCreatedNewerVersionStarsMustUpgrade);

    TEST_ASSERT(FSetHostVersion(app, 85));
    snprintf(szFile, sizeof(szFile), "%s.hst", app.state.szBase);
    fp = fopen(szFile, "r+b");
    TEST_ASSERT(fp != NULL);
    hdr.rt = rtBOF;
    hdr.cb = 1;
    TEST_CHECK(fwrite(&hdr, sizeof(hdr), 1, fp) == 1);
    fclose(fp);
    app.state.idsFileError = 0;
    TEST_CHECK(!FStarsTestLoadHost(app));
    TEST_CHECK(app.state.idsFileError == idsGameFileAppearsCorruptUnableLoadFile);
}

// LpthFind returns the loaded game's thing of type ith whose owner
// is iplr, or NULL.
static THING *LpthFind(APPSESSION &app, ThingType ith, int16_t iplr) {
    int16_t i;

    for (i = 0; i < app.state.cThing; i++) {
        if (app.state.lpThings[i].ith() == ith && app.state.lpThings[i].iplr() == iplr)
            return &app.state.lpThings[i];
    }
    return NULL;
}

// Turn-file knowledge leaks: a player's turn file carried whole THING
// records, so it showed which other players had seen a minefield, the
// Mystery Trader or a wormhole, who had travelled through the wormhole,
// and the part the trader carries.
static void test_FWriteDataFile_masks_other_players_things(void) {
#ifdef STARS_UI_SDL
    APPSESSION &app = ui::app;
#else
    APPSESSION &app = host::app;
#endif
    COMPATCALLBACKCONTEXTSCOPE callbackContext(&app);

    char        szDir[cbTestPath];
    const char *rgszAi[] = {"#1 4"};
    PLANET     *lppl;
    THING      *lpth;
    POINT16     pt;
    uint16_t    idWorm1;
    uint16_t    idWorm2;

    TEST_ASSERT(FStarsTestInit(app));
    TEST_ASSERT(FStarsTestDir("FWriteDataFile_things", szDir, sizeof(szDir)));
    TEST_ASSERT(FStarsTestNewGame(app, szDir, 12345, rgszAi, 1));
    TEST_ASSERT(FStarsTestLoadHost(app));
    lppl = LpplStarsTestHomeworld(app, 0);
    TEST_ASSERT(lppl != NULL);
    pt = app.state.rgptPlan[lppl->id];
    // Everything sits on player 0's homeworld, where its scanner sees it.
    while ((lpth = LpthFind(app, ithWormhole, 0)) != NULL)
        FreeLpth(app, lpth);
    lpth = LpthNew(app, 1, ithMinefield);
    lpth->pt().Set(pt);
    lpth->thm().SetCMines(2500);
    lpth->thm().SetIType(mineStandard);
    lpth->thm().SetGrbitPlr(1 << 1);
    lpth->thm().SetGrbitPlrNow(1 << 1);
    lpth = LpthNew(app, 0, ithMysteryTrader);
    lpth->pt().Set(pt);
    lpth->tht().ptDest().Set(pt);
    lpth->tht().SetGrbitPlr(1 << 1);
    lpth->tht().SetGrbitTrader(grbitTraderBeam);
    lpth = LpthNew(app, 0, ithWormhole);
    lpth->pt().Set(pt);
    { const auto grbitPlrForThing = ((1 << 0) | (1 << 1)); auto &thForThing = *(lpth); thForThing.thw().SetGrbitPlr(grbitPlrForThing); }
    lpth->thw().SetGrbitPlrTrav(1 << 1);
    idWorm1 = lpth->idFull();
    lpth = LpthNew(app, 0, ithWormhole);
    lpth->pt().SetX(pt.x + 200);
    lpth->pt().SetY(pt.y);
    lpth->thw().SetGrbitPlr(1 << 1);
    lpth->thw().SetGrbitPlrTrav(1 << 1);
    idWorm2 = lpth->idFull();
    lpth->thw().SetIdPartner(idWorm1);
    { const auto idPartnerForThing = (idWorm2); auto &thForThing = *(LpthFromId(app, idWorm1)); thForThing.thw().SetIdPartner(idPartnerForThing); }
    TEST_ASSERT(FWriteDataFile(app, app.state.szBase, 0, 0));

    TEST_ASSERT(FStarsTestLoadPlayer(app, 0));
    lpth = LpthFind(app, ithMinefield, 1);
    TEST_ASSERT_(lpth != NULL, "player 0 doesn't see the minefield");
    TEST_CHECK_(lpth->thm().grbitPlr() == 1 && lpth->thm().grbitPlrNow() == 1, "minefield seen by %#x, now %#x", lpth->thm().grbitPlr(), lpth->thm().grbitPlrNow());
    lpth = LpthFind(app, ithMysteryTrader, 0);
    TEST_ASSERT_(lpth != NULL, "player 0 doesn't see the trader");
    TEST_CHECK_(lpth->tht().grbitPlr() == 0 && lpth->tht().grbitTrader() == 0, "trader met by %#x, carrying %#x", lpth->tht().grbitPlr(), lpth->tht().grbitTrader());
    lpth = LpthFind(app, ithWormhole, 0);
    TEST_ASSERT_(lpth != NULL, "player 0 doesn't see the wormhole");
    TEST_CHECK_(lpth->thw().grbitPlr() == 1 && lpth->thw().grbitPlrTrav() == 0, "wormhole seen by %#x, travelled by %#x", lpth->thw().grbitPlr(), lpth->thw().grbitPlrTrav());
}

static void test_SetVisPFInit_host(void) {
#ifdef STARS_UI_SDL
    APPSESSION &app = ui::app;
#else
    APPSESSION &app = host::app;
#endif
    COMPATCALLBACKCONTEXTSCOPE callbackContext(&app);

    THING th;
    SHDEF rgshdef[16], rgshdefSB[10];

    TEST_ASSERT(FStarsTestInit(app));
    memset(&th, 0, sizeof(th));
    memset(rgshdef, 0, sizeof(rgshdef));
    memset(rgshdefSB, 0, sizeof(rgshdefSB));
    app.state.rglpshdef[0] = rgshdef;
    app.state.rglpshdefSB[0] = rgshdefSB;
    th.SetIth(ithMineralPacket);
    th.SetIplr(0);
    app.state.lpThings = &th;
    app.state.cThing = 1;
    app.state.game.cPlayer = 1;
    SetVisPFInit(app, iplrNone);
    TEST_CHECK(app.state.rgplr[0].fInclude);
    TEST_CHECK(app.state.rgplr[0].det == detAll);
    TEST_CHECK(th.thp().fInclude());
    app.state.lpThings = NULL;
    app.state.cThing = 0;
    app.state.rglpshdef[0] = app.state.rglpshdefSB[0] = NULL;
}

static void test_utf8_saved_names(void) {
#ifdef STARS_UI_SDL
    APPSESSION &app = ui::app;
#else
    APPSESSION &app = host::app;
#endif
    COMPATCALLBACKCONTEXTSCOPE callbackContext(&app);

    char szDir[cbTestPath], szExpected[32], szPacked[64], szRound[32];
    int16_t cPacked = sizeof(szPacked), cRound = 31;
    TEST_ASSERT(FStarsTestInit(app));
    TEST_ASSERT(FStarsTestDir("utf8_saved_names", szDir, sizeof(szDir)));
    TEST_ASSERT(FStarsTestNewGame(app, szDir, 12345, NULL, 0));
    TEST_ASSERT(FStarsTestLoadHost(app));
    memset(szExpected, 'a', 27);
    memcpy(szExpected + 27, "\xf0\x9f\x98\x80", 5);
    strcpy(app.state.rgplr[0].szName, szExpected);
    strcpy(app.state.rgplr[0].szNames, "caf\xc3\xa9-\xce\xa9");
    const auto cbPacked1 = FCompressUserString(app, szExpected, std::as_writable_bytes(std::span(szPacked, static_cast<std::size_t>(cPacked))));
    if (cbPacked1) cPacked = static_cast<std::int16_t>(*cbPacked1);
    TEST_ASSERT(cbPacked1);
    TEST_ASSERT(FDecompressUserString(app, std::as_bytes(std::span(szPacked, static_cast<std::size_t>(cPacked))), std::span(szRound, static_cast<std::size_t>(cRound) + 1)));
    TEST_CHECK(strcmp(szRound, szExpected) == 0);
    TEST_ASSERT(FStarsTestSaveHost(app));
    TEST_ASSERT(FStarsTestLoadHost(app));
    TEST_CHECK(strcmp(app.state.rgplr[0].szName, szExpected) == 0);
    TEST_CHECK(strcmp(app.state.rgplr[0].szNames, "caf\xc3\xa9-\xce\xa9") == 0);
}

static void test_utf8_record_bounds(void) {
#ifdef STARS_UI_SDL
    APPSESSION &app = ui::app;
#else
    APPSESSION &app = host::app;
#endif
    COMPATCALLBACKCONTEXTSCOPE callbackContext(&app);

    uint8_t rgb[64];
    char sz[32];
    std::optional<size_t> cbRead;
    int16_t cOut;

    memcpy(rgb, "\0\xc3\xa9\0", 4);
    TEST_CHECK(!FReadUserString(app, std::as_bytes(std::span(rgb, 3)), std::span{sz}.first(sizeof(sz))));
    TEST_CHECK(sz[0] == 0);
    TEST_CHECK((cbRead = FReadUserString(app, std::as_bytes(std::span(rgb, 4)), std::span{sz}.first(sizeof(sz)))));
    TEST_CHECK(cbRead == 4 && !strcmp(sz, "\xc3\xa9"));
    rgb[1] = 0xff;
    TEST_CHECK(!FReadUserString(app, std::as_bytes(std::span(rgb, 4)), std::span{sz}.first(sizeof(sz))));
    cOut = 63;
    const auto cbPacked2 = FCompressUserString(app, szTestLiteral1, std::as_writable_bytes(std::span((char *)rgb + 1, static_cast<std::size_t>(cOut))));
    if (cbPacked2) cOut = static_cast<std::int16_t>(*cbPacked2);
    TEST_ASSERT(cbPacked2);
    rgb[0] = cOut;
    TEST_CHECK(!FReadUserString(app, std::as_bytes(std::span(rgb, cOut)), std::span{sz}.first(sizeof(sz))));
    TEST_CHECK((cbRead = FReadUserString(app, std::as_bytes(std::span(rgb, cOut + 1)), std::span{sz}.first(sizeof(sz)))));
    TEST_CHECK(cbRead == (size_t)cOut + 1 && !strcmp(sz, "\xf0\x9f\x98\x80"));
    rgb[0] = 1; rgb[1] = 0x0b;
    TEST_CHECK(!FReadUserString(app, std::as_bytes(std::span(rgb, 2)), std::span{sz}.first(sizeof(sz))));
    TEST_CHECK(sz[0] == 0);
    rgb[1] = 0xff;
    TEST_CHECK(!FReadUserString(app, std::as_bytes(std::span(rgb, 2)), std::span{sz}.first(sizeof(sz))));
}

static void test_utf8_design_and_plan_bounds(void) {
#ifdef STARS_UI_SDL
    APPSESSION &app = ui::app;
#else
    APPSESSION &app = host::app;
#endif
    COMPATCALLBACKCONTEXTSCOPE callbackContext(&app);

    uint8_t rgb[64];
    SHDEF rgshdefT[16];
    BTLPLAN btlplan;
    const uint8_t *lprt = rgb;

    TEST_ASSERT(FStarsTestInit(app));
    app.state.idPlayer = iplrNone;
    memset(rgb, 0, sizeof(rgb));
    memset(rgshdefT, 0, sizeof(rgshdefT));
    rgb[0] = detSome; rgb[2] = ihuldefScout;
    memcpy(rgb + cbWireShDefPartial, "\0\xc3\xa9\0", 4);
    TEST_CHECK(!FReadShDef(app, std::span(lprt, static_cast<std::size_t>(cbWireShDefPartial + 3)), rgshdefT, 0));
    TEST_CHECK(FReadShDef(app, std::span(lprt, static_cast<std::size_t>(cbWireShDefPartial + 4)), rgshdefT, 0));
    TEST_CHECK(!strcmp(rgshdefT[0].hul.szClass, "\xc3\xa9"));
    memset(rgb, 0, sizeof(rgb));
    memcpy(rgb + 4, "\0\xc3\xa9\0", 4);
    app.state.idsFileError = 0;
    memset(&btlplan, 0x55, sizeof(btlplan));
    const auto malformedPlan = UnpackBattlePlan(app, std::span<const uint8_t>(rgb, 7), 0);
    TEST_CHECK(!malformedPlan);
    TEST_CHECK(btlplan.szName[0] == 0x55);
    TEST_CHECK(app.state.idsFileError == idsGameFileAppearsCorruptUnableLoadFile);
    app.state.idsFileError = 0;
    const auto decodedPlan = UnpackBattlePlan(app, std::span<const uint8_t>(rgb, 8), 0);
    TEST_CHECK(decodedPlan);
    TEST_CHECK(app.state.idsFileError == 0 && !strcmp(decodedPlan->szName, "\xc3\xa9"));
}

static int cNameRecords;
static void CountNameRecord(APPSESSION &, RecordType, std::span<const std::byte>) { cNameRecords++; }
static void test_invalid_written_names(void) {
#ifdef STARS_UI_SDL
    APPSESSION &app = ui::app;
#else
    APPSESSION &app = host::app;
#endif
    COMPATCALLBACKCONTEXTSCOPE callbackContext(&app);
    PLAYER plr{};
    SHDEF shdef{};
    BTLPLAN plan{};
    HDR hdr;
    uint8_t rgb[64];
    TEST_ASSERT(FStarsTestInit(app));
    RECORDIO io = RecordIO();
    io.pfnWriteRt = CountNameRecord;
    RECORDIOSCOPE recordScope(io);
    cNameRecords = 0;
    plr.det = detAll;
    memset(plr.szName, 'x', sizeof(plr.szName));
    app.state.idsFileError = 0;
    WriteRtPlr(app, &plr);
    TEST_CHECK(cNameRecords == 0 && app.state.idsFileError == idsGameFileAppearsCorruptUnableLoadFile);
    plr.szName[0] = '\xff'; plr.szName[1] = 0;
    app.state.idsFileError = 0;
    WriteRtPlr(app, &plr);
    TEST_CHECK(cNameRecords == 0 && app.state.idsFileError == idsGameFileAppearsCorruptUnableLoadFile);
    shdef.det = detAll;
    shdef.hul.ihuldef = ihuldefScout;
    memset(shdef.hul.szClass, 'x', sizeof(shdef.hul.szClass));
    app.state.idsFileError = 0;
    WriteRtShDef(app, &shdef);
    TEST_CHECK(cNameRecords == 0 && app.state.idsFileError == idsGameFileAppearsCorruptUnableLoadFile);
    memset(plan.szName, 'x', sizeof(plan.szName));
    app.state.idsFileError = 0;
    WriteBattlePlan(app, &plan, 0);
    TEST_CHECK(cNameRecords == 0 && app.state.idsFileError == idsGameFileAppearsCorruptUnableLoadFile);
    app.state.idsFileError = 0;
    WriteBattlePlan(app, &plan, 1);
    TEST_CHECK(!FGetPrevLogRtForTest(app, hdr, std::span{rgb}) && app.state.idsFileError == idsGameFileAppearsCorruptUnableLoadFile);
    app.state.idsFileError = 0;
    WriteRtString(app, "\xff");
    TEST_CHECK(cNameRecords == 0 && app.state.idsFileError == idsGameFileAppearsCorruptUnableLoadFile);
}

static void test_design_encoder_spans(void) {
#ifdef STARS_UI_SDL
    APPSESSION &app = ui::app;
#else
    APPSESSION &app = host::app;
#endif
    COMPATCALLBACKCONTEXTSCOPE callbackContext(&app);
    SHDEF shdef{}, decoded[16]{};
    std::byte reference[147], rgb[154], expected[154];
    size_t cb;
    const uint8_t *lprt;

    TEST_ASSERT(FStarsTestInit(app));
    app.state.idPlayer = iplrNone;
    shdef.det = detAll;
    shdef.ishdef = 2;
    shdef.hul.ihuldef = ihuldefScout;
    for (int iName = 0; iName < 3; iName++) {
        shdef.hul.chs = iName == 2 ? 16 : 0;
        memset(shdef.hul.szClass, 0, sizeof(shdef.hul.szClass));
        if (iName == 1) strcpy(shdef.hul.szClass, "Scout");
        if (iName == 2) {
            for (int i = 0; i < 10; i++) memcpy(shdef.hul.szClass + i * 3, "\xe6\x9d\xb1", 3);
            shdef.hul.szClass[30] = 'X';
        }
        const auto cbName = CbEncodeRtShDef(app, &shdef, reference);
        const size_t ibName = cbWireShDefFull + shdef.hul.chs * cbWireHs;
        TEST_ASSERT(cbName);
        if (iName == 0) TEST_CHECK(*cbName == cbWireShDefFull + 2 && reference[cbWireShDefFull] == std::byte{0});
        if (iName == 2) {
            TEST_CHECK(*cbName == ibName + 33 && reference[ibName] == std::byte{0});
            TEST_CHECK(!memcmp(reference + ibName + 1, shdef.hul.szClass, 32));
        }
        for (cb = 0; cb <= *cbName + 2; cb++) {
            std::fill(std::begin(rgb), std::end(rgb), std::byte{0x55});
            std::fill(std::begin(expected), std::end(expected), std::byte{0x55});
            const auto written = CbEncodeRtShDef(app, &shdef, std::span{rgb}.subspan(3, cb));
            if (cb < *cbName) TEST_CHECK(!written);
            else {
                TEST_CHECK(written && *written == *cbName);
                memcpy(expected + 3, reference, *cbName);
            }
            TEST_CHECK(!memcmp(rgb, expected, sizeof(rgb)));
        }
        memset(decoded, 0, sizeof(decoded));
        lprt = reinterpret_cast<const uint8_t *>(reference);
        TEST_ASSERT(FReadShDef(app, std::span(lprt, *cbName), decoded, 0));
        TEST_CHECK(!strcmp(decoded[2].hul.szClass, shdef.hul.szClass));
    }
    memset(shdef.hul.szClass, 'x', sizeof(shdef.hul.szClass));
    std::fill(std::begin(rgb), std::end(rgb), std::byte{0x55});
    TEST_CHECK(!CbEncodeRtShDef(app, &shdef, rgb));
    TEST_CHECK(std::all_of(std::begin(rgb), std::end(rgb), [](std::byte ch) { return ch == std::byte{0x55}; }));
    shdef.hul.szClass[0] = '\xff'; shdef.hul.szClass[1] = 0;
    TEST_CHECK(!CbEncodeRtShDef(app, &shdef, rgb));
    TEST_CHECK(std::all_of(std::begin(rgb), std::end(rgb), [](std::byte ch) { return ch == std::byte{0x55}; }));
    // A partial design exports the catalog name and ignores custom-name bytes.
    shdef.det = detSome;
    memset(shdef.hul.szClass, 'x', sizeof(shdef.hul.szClass));
    TEST_CHECK(CbEncodeRtShDef(app, &shdef, rgb).has_value());
}

static void test_utf8_raw_battle_plan(void) {
#ifdef STARS_UI_SDL
    APPSESSION &app = ui::app;
#else
    APPSESSION &app = host::app;
#endif
    COMPATCALLBACKCONTEXTSCOPE callbackContext(&app);

    BTLPLAN btlplan = {};
    BTLPLAN btlplanRead;
    HDR hdr;
    uint8_t rgb[64];
    char szPacked[32];
    int16_t cOut = 31;
    int i;

    TEST_ASSERT(FStarsTestInit(app));
    for (i = 0; i < 10; i++) memcpy(btlplan.szName + i * 3, "\xe6\x9d\xb1", 3);
    btlplan.szName[30] = 'X'; btlplan.szName[31] = 0;
    const auto cbPacked3 = FCompressUserString(app, btlplan.szName, std::as_writable_bytes(std::span(szPacked, static_cast<std::size_t>(cOut))));
    if (cbPacked3) cOut = static_cast<std::int16_t>(*cbPacked3);
    TEST_ASSERT(!cbPacked3);
    WriteBattlePlan(app, &btlplan, 1);
    TEST_ASSERT(FGetPrevLogRtForTest(app, hdr, std::span{rgb}));
    TEST_CHECK(hdr.rt == rtBtlPlan && hdr.cb == cbWireBattlePlan + sizeof(btlplan.szName) + 1 && rgb[4] == 0);
    const auto decodedPlan = UnpackBattlePlan(app, std::span<const uint8_t>(rgb, hdr.cb), 0);
    TEST_ASSERT(decodedPlan);
    btlplanRead = *decodedPlan;
    TEST_CHECK(!strcmp(btlplanRead.szName, btlplan.szName));
}



// The file reader historically borrows the complete reusable scratch backing,
// even when the current record declares zero bytes. Keep that admission and the
// exact next-record consumption, including a full fleet with no orders.
static void test_fleet_scratch_admission(void) {
#ifdef STARS_UI_SDL
    APPSESSION &app = ui::app;
#else
    APPSESSION &app = host::app;
#endif
    COMPATCALLBACKCONTEXTSCOPE callbackContext(&app);

    const uint8_t partial[] = {0, 0, 0xff, 0xff, 1, 8, 0xff, 0xff, 0, 0x80, 0xff, 0x7f, 1, 0,
                               0xff, 0x78, 0x56, 0x34, 0x12, 0xff, 0xff, 0xff, 0xff};
    const uint8_t full[] = {0, 0, 0, 0, 7, 8, 0xff, 0xff, 0xe8, 3, 0xe8, 3, 0, 0,
                            0, 0, 0, 0, 0xff, 0};
    uint8_t eof[] = {0, 0};
    FLEET fl;
    bool fRead;

    TEST_ASSERT(FStarsTestInit(app));
    memset(app.state.rgbCur, 0xcc, sizeof(app.state.rgbCur));
    memcpy(app.state.rgbCur, partial, sizeof(partial));
    app.state.hdrCur.rt = rtFleetB; app.state.hdrCur.cb = 0;
    app.state.vlpMemStream = std::as_bytes(std::span{eof});
    fRead = FReadFleet(app, &fl);
    TEST_CHECK(app.state.vlpMemStream->data() == reinterpret_cast<const std::byte *>(eof + 2));
    app.state.vlpMemStream.reset();
    TEST_ASSERT(fRead);
    TEST_CHECK(fl.id == 0 && fl.iPlayer == -1 && fl.rgcsh[0] == 255 && !fl.fDead && fl.fDone);
    TEST_CHECK(fl.pt.x == -32768 && fl.pt.y == 32767 && fl.dirLong == 0x12345678 && fl.wtFleet() == -1);
    TEST_CHECK(fl.lpplord == NULL && app.state.hdrCur.rt == rtEOF);
    memcpy(app.state.rgbCur, full, sizeof(full));
    app.state.hdrCur.rt = rtFleetA; app.state.hdrCur.cb = 0;
    app.state.vlpMemStream = std::as_bytes(std::span{eof});
    fRead = FReadFleet(app, &fl);
    TEST_CHECK(app.state.vlpMemStream->data() == reinterpret_cast<const std::byte *>(eof + 2));
    app.state.vlpMemStream.reset();
    TEST_ASSERT(fRead);
    TEST_CHECK(fl.fDead && fl.fDone && fl.cord == 0 && fl.iplan == 255 && fl.lpplord != NULL);
    TEST_CHECK(fl.lpplord->iordMac == 0 && fl.lpplord->iordMax == 1 && fl.lpplord->rgord()[0].grTask == 0);
    FreePl(app, fl.lpplord);
    // Wrong full-record tag fails after prefix/count/cargo publication, before
    // order allocation or consuming a following record.
    memcpy(app.state.rgbCur, full, sizeof(full));
    app.state.hdrCur.rt = rtFleetB; app.state.hdrCur.cb = 0;
    app.state.vlpMemStream = std::as_bytes(std::span{eof});
    fRead = FReadFleet(app, &fl);
    TEST_CHECK(app.state.vlpMemStream->data() == reinterpret_cast<const std::byte *>(eof));
    app.state.vlpMemStream.reset();
    TEST_CHECK(!fRead && fl.det == detAll && fl.fDead && fl.lpplord == NULL && fl.iplan == 0);
}

// Fixed bytes are independent of the native metadata type. Failed import keeps
// the installed roster; matching partial knowledge retains an existing full design.
static void test_design_wire_admission(void) {
#ifdef STARS_UI_SDL
    APPSESSION &app = ui::app;
#else
    APPSESSION &app = host::app;
#endif
    COMPATCALLBACKCONTEXTSCOPE callbackContext(&app);

    SHDEF rgshdefT[16] = {}, before[16];
    uint8_t rgb[147] = {7, 8, ihuldefScout, 0xff, 0x34, 0x12, 0,
                        0xff, 0xff, 0x78, 0x56, 0x34, 0x12, 0, 0, 0, 0x80, 0, 0};
    const char szName[] = "abcdefghijklmnopqrstuvwxyz01234";
    char szPacked[64];
    int16_t cOut = 63;
    size_t cb;
    int16_t ibmp;
    uint8_t *pb;
    uint8_t rgbWritten[147];

    TEST_ASSERT(FStarsTestInit(app));
    app.state.idPlayer = iplrNone;
    memcpy(before, rgshdefT, sizeof(before));
    TEST_CHECK(!FReadShDef(app, {}, rgshdefT, 0));
    for (cb = 0; cb < sizeof(rgb); cb++) {
        if (cb < 19) {
            TEST_CHECK(!FReadShDef(app, std::span(rgb).first(cb), rgshdefT, 0));
            TEST_CHECK(memcmp(rgshdefT, before, sizeof(before)) == 0);
        }
    }
    TEST_ASSERT(FReadShDef(app, std::span(rgb).first(19), rgshdefT, 0));
    const auto &hul = LphuldefFromId(ihuldefScout)->hul;
    TEST_CHECK(rgshdefT[2].det == detAll && rgshdefT[2].ishdef == 2 && rgshdefT[2].hul.chs == hul.chs);
    TEST_CHECK(rgshdefT[2].hul.rghs[0].grhst == hstEngine && rgshdefT[2].hul.rghs[0].iItem == iengineQuickJump5 &&
               rgshdefT[2].hul.rghs[0].cItem == hul.rghs[0].cItem);
    TEST_CHECK(rgshdefT[2].turn == 0xffff && rgshdefT[2].cBuilt == 0x12345678 && rgshdefT[2].cExist == 0x80000000);
    ibmp = (LphuldefFromId(ihuldefScout)->hul.ibmp | 3);
    TEST_CHECK(rgshdefT[2].hul.ibmp == ibmp);
    TEST_CHECK(rgshdefT[2].hul.wtEmpty == hul.wtEmpty + hul.rghs[0].cItem * LpengineFromId(iengineQuickJump5)->cMass);
    strcpy(rgshdefT[2].hul.szClass, "kept full knowledge");
    memcpy(before, rgshdefT, sizeof(before));
    rgb[0] = detSome; rgb[3] = (uint8_t)ibmp;
    memcpy(rgb + 6, "\0partial\0", 9);
    TEST_ASSERT(FReadShDef(app, std::span(rgb).first(15), rgshdefT, 0));
    TEST_CHECK(memcmp(rgshdefT, before, sizeof(before)) == 0);
    // Compressed partial names may have a marker above sixteen. It remains
    // hul.chs, rather than becoming a full-design slot validation rule.
    const auto cbPacked4 = FCompressUserString(app, szName, std::as_writable_bytes(std::span(szPacked, static_cast<std::size_t>(cOut))));
    if (cbPacked4) cOut = static_cast<std::int16_t>(*cbPacked4);
    TEST_ASSERT(cbPacked4);
    TEST_ASSERT(cOut > 16 && cOut < 32);
    memset(rgshdefT, 0, sizeof(rgshdefT));
    rgb[6] = cOut;
    memcpy(rgb + 7, szPacked, cOut);
    TEST_ASSERT(FReadShDef(app, std::span(rgb).first(static_cast<std::size_t>(7 + cOut)), rgshdefT, 0));
    TEST_CHECK(rgshdefT[2].hul.chs == cOut && !strcmp(rgshdefT[2].hul.szClass, szName));
    TEST_CHECK(rgshdefT[2].hul.wtEmpty == 0x1234);
    // Partial export uses the catalog name and its six-byte prefix, ignoring
    // custom text and the non-slot marker retained in hul.chs.
    pb = rgbWritten;
    const auto cbWritten = CbEncodeRtShDef(app, &rgshdefT[2], std::as_writable_bytes(std::span{rgbWritten}));
    TEST_ASSERT(cbWritten);
    pb += *cbWritten;
    memset(rgshdefT, 0, sizeof(rgshdefT));
    TEST_ASSERT(FReadShDef(app, std::span(rgbWritten, static_cast<std::size_t>(pb - rgbWritten)), rgshdefT, 0));
    TEST_CHECK(!strcmp(rgshdefT[2].hul.szClass, LphuldefFromId(ihuldefScout)->hul.szClass));
    // Existing full-design count/hull rejection remains before publication.
    memcpy(before, rgshdefT, sizeof(before));
    rgb[0] = detAll; rgb[6] = 17;
    TEST_CHECK(!FReadShDef(app, std::span(rgb), rgshdefT, 0));
    rgb[6] = 0; rgb[2] = 0xff;
    TEST_CHECK(!FReadShDef(app, std::span(rgb), rgshdefT, 0));
    TEST_CHECK(memcmp(rgshdefT, before, sizeof(before)) == 0);
}

// Exercise the real encrypted writer/reader with the original 34/35-token
// boundaries and an event split at byte 1023, including its odd-byte DV words.
static void test_battle_continuations(void) {
#ifdef STARS_UI_SDL
    APPSESSION &app = ui::app;
#else
    APPSESSION &app = host::app;
#endif
    COMPATCALLBACKCONTEXTSCOPE callbackContext(&app);

    struct BATTLECASE { int16_t ctok, cKill; int16_t rgcb[5]; int16_t cRec; };
    const BATTLECASE rgcase[] = {{34, 0, {1006}, 1}, {35, 0, {1000, 29, 6}, 3},
                                {69, 0, {1000, 1015, 6}, 3}, {70, 128, {1000, 1015, 29, 1023, 7}, 5}};
    char szDir[cbTestPath], szFile[cbTestPath];
    uint8_t *lpb;
    int16_t cb, i, j, ib;
    TOK tok{};
    BTLREC br{};
    KILL kill{};

    TEST_ASSERT(FStarsTestInit(app));
    TEST_ASSERT(FStarsTestDir("battle_continuations", szDir, sizeof(szDir)));
    snprintf(szFile, sizeof(szFile), "%s%cbattle.bin", szDir, chDirSep);
    lpb = (uint8_t *)LpAlloc(app, 0xffc8, htBattle);
    app.state.game.cPlayer = 1;
    for (const BATTLECASE &bcase : rgcase) {
        TEST_CASE_("%d tokens, %d kills", bcase.ctok, bcase.cKill);
        cb = 14 + bcase.ctok * 29 + 6 + bcase.cKill * 8;
        memset(lpb, 0, cb + 2);
        BdvFromLp(app, lpb).SetId(3);
        BdvFromLp(app, lpb).SetCtok(bcase.ctok);
        BdvFromLp(app, lpb).SetCplr(1);
        BdvFromLp(app, lpb).SetGrfPlr(1);
        BdvFromLp(app, lpb).SetCbData(cb);
        BdvFromLp(app, lpb).SetIdPlanet(idPlanetNone);
        BdvFromLp(app, lpb).SetPt({32767, -1});
        for (i = 0; i < bcase.ctok; i++) {
            tok.id = i; tok.iplr = 0; tok.csh = 0x1234 + i; tok.dpShield = 0x5678 + i;
            tok.dv.dp = 0x9abc + i;
            TEST_ASSERT(FEncodeTok(tok, std::as_writable_bytes(std::span(lpb + 14 + i * 29, 29))));
        }
        br.itok = 33; br.brcDest = 0xab; br.ctok = bcase.cKill; br.itokAttack = 34; br.iRound = 15; br.dzDis = 4;
        ib = 14 + bcase.ctok * 29;
        TEST_ASSERT(FEncodeBattleRecord(br, std::as_writable_bytes(std::span(lpb + ib, 6))));
        for (i = 0; i < bcase.cKill; i++) {
            kill.itok = i % bcase.ctok; kill.grfWeapon = i; kill.cshKill = 0x1234 + i;
            kill.dpShield = 0x5678 + i; kill.dv.dp = 0x9abc + i;
            TEST_ASSERT(FEncodeKill(kill, std::as_writable_bytes(std::span(lpb + ib + 6 + i * 8, 8))));
        }
        lpb[cb] = lpb[cb + 1] = 0xff;
        app.state.lpbBattleLog = lpb; app.state.lpbBattleCur = lpb + cb;
        StreamOpen(app, szFile, mdCreate);
        SetFileXorStream(app, 0x12345678, 0x4321, 123, 0, 0);
        WriteBattles(app, 0);
        WriteRt(app, rtEOF, std::span<const std::byte>{});
        StreamClose(app);
        StreamOpen(app, szFile, mdRead);
        SetFileXorStream(app, 0x12345678, 0x4321, 123, 0, 0);
        ib = 0;
        for (j = 0; j < bcase.cRec; j++) {
            ReadRt(app);
            TEST_ASSERT(app.state.hdrCur.rt == (j == 0 ? rtBtlData : rtContinue));
            TEST_ASSERT(app.state.hdrCur.cb == bcase.rgcb[j]);
            TEST_CHECK(memcmp(app.state.rgbCur, lpb + ib, app.state.hdrCur.cb) == 0);
            ib += app.state.hdrCur.cb;
        }
        TEST_CHECK(ib == cb);
        ReadRt(app);
        TEST_CHECK(app.state.hdrCur.rt == rtEOF);
        StreamClose(app);
    }
    FreeHb(app, app.state.rglphb[htBattle]);
    app.state.rglphb[htBattle] = NULL;
    app.state.lpbBattleLog = app.state.lpbBattleCur = NULL;
}

static void test_battle_plan_deletion_wire(void) {
#ifdef STARS_UI_SDL
    APPSESSION &app = ui::app;
#else
    APPSESSION &app = host::app;
#endif
    COMPATCALLBACKCONTEXTSCOPE callbackContext(&app);

    BTLPLAN plan{};
    HDR hdr;
    uint8_t rgb[64];
    const uint8_t deleted[] = {0xd3, 0xf2};

    TEST_ASSERT(FStarsTestInit(app));
    plan.iplr = 3; plan.iplan = 13; plan.mdTactic = 2; plan.unused1 = 3; plan.fDelete = 1; plan.fDumpCargo = 1;
    plan.mdTarget1 = 8; plan.mdTarget2 = 7; plan.iplrAttack = 31; plan.unused2 = 7;
    WriteBattlePlan(app, &plan, 1);
    TEST_ASSERT(FGetPrevLogRtForTest(app, hdr, std::span{rgb}));
    TEST_CHECK(hdr.rt == rtBtlPlan && hdr.cb == 2 && memcmp(rgb, deleted, sizeof(deleted)) == 0);
}

static void test_WriteRtScore_bytes(void) {
#ifdef STARS_UI_SDL
    APPSESSION &app = ui::app;
#else
    APPSESSION &app = host::app;
#endif
    COMPATCALLBACKCONTEXTSCOPE callbackContext(&app);

    char szDir[cbTestPath], szFile[cbTestPath + 64];
    const uint8_t golden[] = {0xd3, 0xa5, 0xfe, 0xff, 1, 0, 0, 0x80, 0xff, 0xff, 0xff, 0x7f,
        0xfe, 0xff, 0xff, 0x7f, 0xff, 0xff, 0, 0x80, 1, 0, 0, 0x80};
    SCOREX sx{}, decoded{};
    int32_t lSeed1, lSeed2;

    TEST_ASSERT(FStarsTestInit(app));
    TEST_ASSERT(FStarsTestDir("score-wire", szDir, sizeof(szDir)));
    snprintf(szFile, sizeof(szFile), "%s%sscore", szDir, szDirSep);
    sx.iPlayer = 19; sx.fValid = 0; sx.grbitVC = 0x97; sx.fWinner = 0; sx.fHistory = 1; sx.turn = 65534;
    sx.score.lScore = -2147483647; sx.score.cResources = 2147483647; sx.score.cPlanet = -2; sx.score.cStarbase = 32767;
    sx.score.rgcsh[0] = 65535; sx.score.rgcsh[1] = 32768; sx.score.rgcsh[2] = 1; sx.score.cTechLevels = -32768;
    StreamOpen(app, szFile, mdCreate);
    SetFileSeeds(app, 123456, 789012);
    WriteRtScore(app, &sx);
    {
        const FILESEEDSRESULT seeds = GetFileSeeds(app);
        lSeed1 = seeds.lSeed1;
        lSeed2 = seeds.lSeed2;
    }
    TEST_CHECK(lSeed1 == 173304275 && lSeed2 == 470715282);
    StreamClose(app);
    StreamOpen(app, szFile, mdRead);
    SetFileSeeds(app, 123456, 789012);
    ReadRt(app);
    {
        const FILESEEDSRESULT seeds = GetFileSeeds(app);
        lSeed1 = seeds.lSeed1;
        lSeed2 = seeds.lSeed2;
    }
    TEST_CHECK(app.state.hdrCur.rt == rtScore && app.state.hdrCur.cb == 24 && !memcmp(app.state.rgbCur, golden, sizeof(golden)));
    TEST_CHECK(lSeed1 == 173304275 && lSeed2 == 470715282);
    TEST_CHECK(FDecodeScoreX(std::as_bytes(std::span(app.state.rgbCur)), decoded) && decoded.wWord() == 0xa5d3 && decoded.turn == 65534 && decoded.iRank() == -2);
    StreamClose(app);
    TEST_CHECK(RemoveNativeFile(szFile) == 0);
}

static void test_WritePlanet_minimal_history_bytes(void) {
#ifdef STARS_UI_SDL
    APPSESSION &app = ui::app;
#else
    APPSESSION &app = host::app;
#endif
    COMPATCALLBACKCONTEXTSCOPE callbackContext(&app);

    char szDir[cbTestPath], szFile[cbTestPath + 64];
    const uint8_t golden[] = {0xfe, 7, 0x81, 0x83, 9, 0xfe, 0xff};
    PLANET pl{}, decoded{};
    int32_t lSeed1, lSeed2;

    TEST_ASSERT(FStarsTestInit(app));
    TEST_ASSERT(FStarsTestDir("planet-wire", szDir, sizeof(szDir)));
    snprintf(szFile, sizeof(szFile), "%s%splanet", szDir, szDirSep);
    pl.id = -2; pl.iPlayer = 0; pl.det = detMinimal; pl.fHomeworld = 1; pl.fInclude = 1; pl.fStarbase = 1; pl.fFirstYear = 1;
    pl.isb = 9; pl.turn = -2;
    StreamOpen(app, szFile, mdCreate); SetFileSeeds(app, 123456, 789012);
    WritePlanet(app, &pl, rtPlanetB, 1);
    {
        const FILESEEDSRESULT seeds = GetFileSeeds(app);
        lSeed1 = seeds.lSeed1;
        lSeed2 = seeds.lSeed2;
    }
    TEST_CHECK(lSeed1 == 622877478 && lSeed2 == 1520895743);
    StreamClose(app);
    StreamOpen(app, szFile, mdRead); SetFileSeeds(app, 123456, 789012); ReadRt(app);
    TEST_CHECK(app.state.hdrCur.rt == rtPlanetB && app.state.hdrCur.cb == 7 && !memcmp(app.state.rgbCur, golden, sizeof(golden)));
    TEST_CHECK(FReadPlanet(app, iplrNone, &decoded, 1, 0));
    TEST_CHECK(decoded.id == -2 && decoded.iPlayer == 0 && decoded.det == detMinimal && decoded.fStarbase && decoded.isb == 9 && decoded.turn == -2);
    StreamClose(app);
    // detObscure's historical writer/reader thresholds differ: the writer
    // includes environment bytes that this reader skips before the turn.
    const uint8_t obscure[] = {0xfe, 0xff, 2, 0, 0, 0, 0, 0, 0, 0, 0, 0xfe, 0xff};
    pl = PLANET{}; pl.id = -2; pl.iPlayer = iplrNone; pl.det = detObscure; pl.turn = -2;
    StreamOpen(app, szFile, mdCreate); SetFileSeeds(app, 123456, 789012);
    WritePlanet(app, &pl, rtPlanetB, 1);
    StreamClose(app);
    StreamOpen(app, szFile, mdRead); SetFileSeeds(app, 123456, 789012); ReadRt(app);
    TEST_CHECK(app.state.hdrCur.cb == sizeof(obscure) && !memcmp(app.state.rgbCur, obscure, sizeof(obscure)));
    TEST_CHECK(FReadPlanet(app, iplrNone, &decoded, 1, 0) && decoded.det == detObscure && decoded.turn == 0);
    StreamClose(app);
    TEST_CHECK(RemoveNativeFile(szFile) == 0);
}

static void test_FReadPlanet_partial_publication(void) {
#ifdef STARS_UI_SDL
    APPSESSION &app = ui::app;
#else
    APPSESSION &app = host::app;
#endif
    COMPATCALLBACKCONTEXTSCOPE callbackContext(&app);

    const uint8_t minimal[] = {0xfe, 0xff, 3, 0x81, 0, 1, 2, 3, 4, 5, 6, 0xfe, 0xff};
    const uint8_t levelBad[] = {0xfe, 0xff, 3, 0x81, 9, 17};
    const uint8_t envBad[] = {0xfe, 0xff, 3, 0x81, 0, 1, 2, 3, 20, 101};
    const uint8_t evoBad[] = {0xfe, 0xff, 3, 0x85, 0, 1, 2, 3, 10, 20, 30, 40, 101};
    PLANET pl{};

    TEST_ASSERT(FStarsTestInit(app));
    app.state.hdrCur.rt = rtPlanetB; app.state.hdrCur.cb = 0;
    memset(app.state.rgbCur, 0, sizeof(app.state.rgbCur)); memcpy(app.state.rgbCur, minimal, sizeof(minimal));
    TEST_CHECK(FReadPlanet(app, iplrNone, &pl, 1, 0));
    TEST_CHECK(pl.id == -2 && pl.iPlayer == -1 && pl.det == detSome && pl.fInclude && pl.fFirstYear && pl.turn == -2);
    TEST_CHECK(pl.rgMinConc[2] == 3 && pl.rgEnvVar[0] == 4 && pl.rgEnvVarOrig[2] == 6);
    pl.rgpctMinLevel[0] = 90; pl.rgpctMinLevel[1] = 91; pl.rgpctMinLevel[2] = 92; pl.rgMinConc[0] = 93; pl.turn = 123;
    memcpy(app.state.rgbCur, levelBad, sizeof(levelBad));
    TEST_CHECK(!FReadPlanet(app, iplrNone, &pl, 1, 1));
    TEST_CHECK(pl.rgpctMinLevel[0] == 17 && pl.rgpctMinLevel[1] == 91 && pl.rgpctMinLevel[2] == 92 && pl.rgMinConc[0] == 93 && pl.turn == 123);
    pl.rgEnvVar[0] = 70; pl.rgEnvVar[1] = 71; pl.rgEnvVarOrig[0] = 80; pl.rgEnvVarOrig[1] = 81;
    memcpy(app.state.rgbCur, envBad, sizeof(envBad));
    TEST_CHECK(!FReadPlanet(app, iplrNone, &pl, 1, 1));
    TEST_CHECK(pl.rgMinConc[2] == 3 && pl.rgEnvVar[0] == 20 && pl.rgEnvVarOrig[0] == 20 && pl.rgEnvVar[1] == 71 && pl.rgEnvVarOrig[1] == 81);
    memcpy(app.state.rgbCur, evoBad, sizeof(evoBad));
    TEST_CHECK(!FReadPlanet(app, iplrNone, &pl, 1, 1));
    TEST_CHECK(pl.rgEnvVar[0] == 10 && pl.rgEnvVar[2] == 30 && pl.rgEnvVarOrig[0] == 40 && pl.rgEnvVarOrig[1] == 20);
}

static void test_WriteRtPlr_partial_bytes(void) {
#ifdef STARS_UI_SDL
    APPSESSION &app = ui::app;
#else
    APPSESSION &app = host::app;
#endif
    COMPATCALLBACKCONTEXTSCOPE callbackContext(&app);

    char szDir[cbTestPath], szFile[cbTestPath + 64];
    const uint8_t golden[] = {0xfe, 0xff, 0, 0x80, 0xff, 0xff, 0x89, 0xaf, 0, 0, 0, 0};
    PLAYER plr{}, decoded{};
    int32_t lSeed1, lSeed2;

    TEST_ASSERT(FStarsTestInit(app));
    TEST_ASSERT(FStarsTestDir("player-wire", szDir, sizeof(szDir)));
    snprintf(szFile, sizeof(szFile), "%s%splayer", szDir, szDirSep);
    plr.iPlayer = -2; plr.cShDef = -1; plr.cPlanet = -32768; plr.cFleet = 4095; plr.cshdefSB = 15;
    plr.det = detMinimal; plr.iPlrBmp = 17; plr.fInclude = 1; plr.fAi = 1; plr.lvlAi = 3; plr.idAi = 5;
    StreamOpen(app, szFile, mdCreate); SetFileSeeds(app, 123456, 789012);
    WriteRtPlr(app, &plr);
    {
        const FILESEEDSRESULT seeds = GetFileSeeds(app);
        lSeed1 = seeds.lSeed1;
        lSeed2 = seeds.lSeed2;
    }
    TEST_CHECK(lSeed1 == 125172514 && lSeed2 == 2112981774);
    StreamClose(app);
    StreamOpen(app, szFile, mdRead); SetFileSeeds(app, 123456, 789012); ReadRt(app);
    TEST_CHECK(app.state.hdrCur.rt == rtPlr && app.state.hdrCur.cb == 12 && !memcmp(app.state.rgbCur, golden, sizeof(golden)));
    ReadRtPlr(app, &decoded, std::span(reinterpret_cast<uint8_t *>(app.state.rgbCur), static_cast<std::size_t>(app.state.hdrCur.cb)));
    TEST_CHECK(decoded.iPlayer == -2 && decoded.cShDef == -1 && decoded.cPlanet == -32768 && decoded.cFleet == 4095 && decoded.cshdefSB == 15);
    TEST_CHECK(decoded.wMdPlr() == 0xaf89 && decoded.szName[0] == 0 && decoded.szNames[0] == 0 && !decoded.fLearned);
    StreamClose(app);
    TEST_CHECK(RemoveNativeFile(szFile) == 0);
}

static void test_WriteRtThing_bytes(void) {
#ifdef STARS_UI_SDL
    APPSESSION &app = ui::app;
#else
    APPSESSION &app = host::app;
#endif
    COMPATCALLBACKCONTEXTSCOPE callbackContext(&app);

    char szDir[cbTestPath], szFile[cbTestPath + 64];
    const uint8_t golden[] = {0x23, 0xe1, 0, 0x80, 0xff, 0x7f, 1, 0, 0, 0x80, 0xdc, 0xfe, 0xff, 0xa5, 0xab, 0x89, 0xfe, 0xff};
    THING th{}, decoded{};
    int32_t lSeed1, lSeed2;
    TEST_ASSERT(FStarsTestInit(app));
    TEST_ASSERT(FStarsTestDir("thing-wire", szDir, sizeof(szDir)));
    snprintf(szFile, sizeof(szFile), "%s%sthing", szDir, szDirSep);
    TEST_ASSERT(FDecodeThing(std::as_bytes(std::span(golden)), th));
    StreamOpen(app, szFile, mdCreate); SetFileSeeds(app, 123456, 789012); WriteRtThing(app, &th);
    {
        const FILESEEDSRESULT seeds = GetFileSeeds(app);
        lSeed1 = seeds.lSeed1;
        lSeed2 = seeds.lSeed2;
    }
    TEST_CHECK(lSeed1 == 170401200 && lSeed2 == 2097781771);
    TEST_CHECK(!memcmp(th.RgbRecord().data(), golden, sizeof(golden)));
    StreamClose(app);
    StreamOpen(app, szFile, mdRead); SetFileSeeds(app, 123456, 789012); ReadRt(app);
    TEST_CHECK(app.state.hdrCur.rt == rtThing && app.state.hdrCur.cb == 18 && !memcmp(app.state.rgbCur, golden, sizeof(golden)));
    TEST_CHECK(FDecodeThing(std::as_bytes(std::span(app.state.rgbCur)), decoded) && decoded.idFull() == 0xe123);
    TEST_CHECK(decoded.pt().x() == -32768 && decoded.pt().y() == 32767 && decoded.turn() == 65534);
    StreamClose(app); TEST_CHECK(RemoveNativeFile(szFile) == 0);
}

static void test_FWriteDataFile_appends_turn_segment(void) {
#ifdef STARS_UI_SDL
    APPSESSION &app = ui::app;
#else
    APPSESSION &app = host::app;
#endif
    COMPATCALLBACKCONTEXTSCOPE callbackContext(&app);
    char szDir[cbTestPath];
    PLANET *lppl;
    std::int16_t idPlanet;

    TEST_ASSERT(FStarsTestInit(app));
    TEST_ASSERT(FStarsTestDir("save_append_segment", szDir, sizeof(szDir)));
    TEST_ASSERT(FStarsTestNewGame(app, szDir, 12345, nullptr, 0));
    TEST_ASSERT(FStarsTestLoadHost(app));
    lppl = LpplStarsTestHomeworld(app, 0);
    TEST_ASSERT(lppl);
    idPlanet = lppl->id;
    app.state.game.turn = 1;
    lppl->cMines = 17;
    TEST_ASSERT(FWriteDataFile(app, app.state.szBase, 0, 1));
    const std::string szFile = std::string(app.state.szBase) + ".m1";
    StreamOpen(app, szFile, mdRead);
    ReadRt(app);
    TEST_ASSERT(app.state.hdrCur.rt == rtBOF);
    TEST_CHECK(BfvFromPrefix(std::as_writable_bytes(std::span(app.state.rgbCur))).fMulti());
    TEST_CHECK(BfvFromPrefix(std::as_writable_bytes(std::span(app.state.rgbCur))).turn() == 0);
    StreamClose(app);
    TEST_ASSERT(FStarsTestLoadPlayer(app, 0));
    TEST_CHECK(app.state.game.turn == 1);
    lppl = LpplFromId(app, idPlanet);
    TEST_ASSERT(lppl);
    TEST_CHECK(lppl->cMines == 17);
}

static std::vector<RecordType> rgrtOrdersSave;
static std::vector<std::int16_t> rgResearchSave;
static bool fFailOrdersSave;
static int cOrdersSaveClose;
static std::int16_t CreateOrdersSaveOutput(APPSESSION &, DtFileType dt, std::int16_t iPlayer, std::optional<std::string_view>) {
    TEST_CHECK(dt == dtLog && iPlayer == 0);
    return 1;
}
static void CloseOrdersSaveOutput(APPSESSION &) { ++cOrdersSaveClose; }
static void CaptureOrdersSaveRecord(APPSESSION &, RecordType rt, std::span<const std::byte> rgb) {
    std::int16_t wResearch;

    rgrtOrdersSave.push_back(rt);
    if (rt == rtLogResearch) {
        TEST_ASSERT(NATIVEBYTEREADER(rgb).FReadI16Le(wResearch));
        rgResearchSave.push_back(wResearch);
        if (fFailOrdersSave) StarsThrowError(starsErrorFile, idsErrorWritingFile);
    }
}

static void test_FWriteLogFile_sequence_and_failure(void) {
#ifdef STARS_UI_SDL
    APPSESSION &app = ui::app;
#else
    APPSESSION &app = host::app;
#endif
    COMPATCALLBACKCONTEXTSCOPE callbackContext(&app);
    const std::vector<RecordType> rgrtExpected = {static_cast<RecordType>(9), rtLogResearch, rtChgPassword, rtLogResearch, rtEOF};
    const std::vector<std::int16_t> rgExpected = {0x1234, 0x5678};

    TEST_ASSERT(FStarsTestInit(app));
    app.state.idPlayer = 0;
    app.state.rgplr[0].fAi = 1; // No human-template update for this command stream.
    app.state.fLogOff = 0;
    WriteMemResearch(app, 0x1234);
    WriteMemPassword(app, 0x10203040);
    WriteMemResearch(app, 0x5678);
    RECORDIO io = RecordIO();
    io.pfnFCreateFile = CreateOrdersSaveOutput;
    io.pfnWriteRt = CaptureOrdersSaveRecord;
    io.pfnStreamClose = CloseOrdersSaveOutput;
    RECORDIOSCOPE recordScope(io);
    for (bool fFail : {true, false}) {
        fFailOrdersSave = fFail;
        cOrdersSaveClose = 0;
        rgrtOrdersSave.clear();
        rgResearchSave.clear();
        app.state.game.fDirty = 1;
        app.state.gd.fWriteTurnNum = 0;
        TEST_CHECK((FWriteLogFile(app, "orders-sequence", 0) != 0) == !fFail);
        TEST_CHECK(cOrdersSaveClose == 1);
        TEST_CHECK((app.state.game.fDirty != 0) == fFail);
        TEST_CHECK((app.state.gd.fWriteTurnNum != 0) == !fFail);
        if (fFail) {
            TEST_CHECK(rgrtOrdersSave.size() == 2 && rgResearchSave.size() == 1);
        } else {
            TEST_CHECK(rgrtOrdersSave == rgrtExpected);
            TEST_CHECK(rgResearchSave == rgExpected);
        }
    }
}

static void CountPreparationRecord(APPSESSION &, RecordType, std::span<const std::byte>) {
    ++cFileInputCalls;
}
static void CountPreparationClose(APPSESSION &) {
    ++cFileInputCalls;
}

static void test_PrepareDataFile_without_output(void) {
#ifdef STARS_UI_SDL
    APPSESSION &app = ui::app;
#else
    APPSESSION &app = host::app;
#endif
    COMPATCALLBACKCONTEXTSCOPE callbackContext(&app);
    char szDir[cbTestPath];
    PLANET *lppl;
    FLEET *lpflEmpty, *lpflTrack;
    std::int16_t ish, imemMsg;

    TEST_ASSERT(FStarsTestInit(app));
    TEST_ASSERT(FStarsTestDir("prepare_data_file", szDir, sizeof(szDir)));
    TEST_ASSERT(FStarsTestNewGame(app, szDir, 12345, nullptr, 0));
    TEST_ASSERT(FStarsTestLoadHost(app));
    lppl = LpplStarsTestHomeworld(app, 0);
    TEST_ASSERT(lppl);
    for (ish = 0; ish < 16 && app.state.rglpshdef[0][ish].fFree; ish++) {
    }
    TEST_ASSERT(ish < 16);
    lpflEmpty = LpflStarsTestAddFleet(app, 0, lppl->id, ish, 0);
    lpflTrack = LpflStarsTestAddFleet(app, 0, lppl->id, ish, 1);
    lpflTrack->lpplord = LpplReAlloc(app, lpflTrack->lpplord, 3);
    lpflTrack->cord = lpflTrack->lpplord->iordMac = 2;
    lpflTrack->lpplord->rgord()[1] = lpflTrack->lpplord->rgord()[0];
    lpflTrack->lpplord->rgord()[1].grobj = grobjFleet;
    lpflTrack->lpplord->rgord()[1].id = 511;
    lpflTrack->lpplord->rgord()[1].fNoAutoTrack = 1;
    TEST_ASSERT(!LpflFromId(app, 511));
    imemMsg = app.state.imemMsgCur;
    cFileInputCalls = 0;
    RECORDIO io = RecordIO();
    io.pfnWriteRt = CountPreparationRecord;
    io.pfnStreamOpen = CaptureFileInput;
    io.pfnStreamClose = CountPreparationClose;
    io.pfnFCreateFile = RejectFileInputCreate;
    RECORDIOSCOPE recordScope(io);
    app.state.gd.fGeneratingTurn = 1;
    PrepareDataFile(app, iplrNone);
    TEST_CHECK(!lpflEmpty->fDead);
    TEST_CHECK(lpflTrack->lpplord->rgord()[1].grobj == grobjFleet);
    app.state.gd.fGeneratingTurn = 0;
    PrepareDataFile(app, 0);
    TEST_CHECK(!lpflEmpty->fDead);
    TEST_CHECK(lpflTrack->lpplord->rgord()[1].fNoAutoTrack);
    TEST_CHECK(app.state.imemMsgCur == imemMsg);
    app.state.gd.fGeneratingTurn = 1;
    PrepareDataFile(app, 0);
    TEST_CHECK(lpflEmpty->fDead);
    TEST_CHECK(lpflTrack->lpplord->rgord()[1].grobj == grobjPlanet);
    TEST_CHECK(lpflTrack->lpplord->rgord()[1].id == lppl->id);
    TEST_CHECK(!lpflTrack->lpplord->rgord()[1].fNoAutoTrack);
    TEST_CHECK(app.state.imemMsgCur > imemMsg);
    TEST_CHECK(cFileInputCalls == 0);
    SetVisiblePlanFleet(app, iplrNone);
}

static PLANET *lpplSaveCopy;
static bool fFailSaveCopy;
static int cSaveCopyRecords;
static std::int16_t CreateSaveCopyOutput(APPSESSION &, DtFileType, std::int16_t, std::optional<std::string_view>) {
    lpplSaveCopy->det = detObscure;
    lpplSaveCopy->fInclude = 1;
    return 1;
}
static void CloseSaveCopyOutput(APPSESSION &) {}
static void CaptureSaveCopyRecord(APPSESSION &, RecordType rt, std::span<const std::byte> rgb) {
    std::int16_t id;
    std::uint8_t rgbPlanet[80];

    if (rt != rtPlanetB) return;
    TEST_ASSERT(NATIVEBYTEREADER(rgb).FReadI16Le(id));
    if (id != lpplSaveCopy->id) return;
    TEST_ASSERT(rgb.size() <= sizeof(rgbPlanet));
    std::memcpy(rgbPlanet, rgb.data(), rgb.size());
    TEST_CHECK(PpvFromPrefix(std::as_writable_bytes(std::span(rgbPlanet))).det() == detSome);
    TEST_CHECK(!PpvFromPrefix(std::as_writable_bytes(std::span(rgbPlanet))).fStarbase());
    TEST_CHECK(lpplSaveCopy->det == detObscure);
    TEST_CHECK(lpplSaveCopy->fStarbase);
    ++cSaveCopyRecords;
    if (fFailSaveCopy) StarsThrowError(starsErrorFile, idsErrorWritingFile);
}

static void test_FWriteDataFile_obscured_copy(void) {
#ifdef STARS_UI_SDL
    APPSESSION &app = ui::app;
#else
    APPSESSION &app = host::app;
#endif
    COMPATCALLBACKCONTEXTSCOPE callbackContext(&app);
    char szDir[cbTestPath];

    TEST_ASSERT(FStarsTestInit(app));
    TEST_ASSERT(FStarsTestDir("save_obscured_copy", szDir, sizeof(szDir)));
    TEST_ASSERT(FStarsTestNewGame(app, szDir, 12345, nullptr, 0));
    TEST_ASSERT(FStarsTestLoadHost(app));
    lpplSaveCopy = LpplStarsTestHomeworld(app, 0);
    TEST_ASSERT(lpplSaveCopy && lpplSaveCopy->fStarbase);
    RECORDIO io = RecordIO();
    io.pfnFCreateFile = CreateSaveCopyOutput;
    io.pfnWriteRt = CaptureSaveCopyRecord;
    io.pfnStreamClose = CloseSaveCopyOutput;
    RECORDIOSCOPE recordScope(io);
    for (bool fFail : {false, true}) {
        fFailSaveCopy = fFail;
        cSaveCopyRecords = 0;
        TEST_CHECK((FWriteDataFile(app, app.state.szBase, 0, 0) != 0) == !fFail);
        TEST_CHECK(cSaveCopyRecords == 1);
        TEST_CHECK(lpplSaveCopy->fStarbase);
        TEST_CHECK(lpplSaveCopy->det == detAll);
        TEST_CHECK(app.state.rglpshdefSB[0][lpplSaveCopy->isb].cExist == 1);
        TEST_CHECK(app.state.idPlayer == iplrNone);
    }
    lpplSaveCopy = nullptr;
}

static int cBattleSaveRecords;
static bool fFailBattleSave;
static void CaptureBattleSaveRecord(APPSESSION &app, RecordType rt, std::span<const std::byte>) {
    TEST_CHECK(rt == rtBtlData);
    ++cBattleSaveRecords;
    TEST_CHECK(app.state.rgplr[1].fInclude);
    TEST_CHECK(app.state.rgplr[1].cShDef == 1);
    TEST_CHECK(app.state.rgplr[1].cFleet == 1);
    TEST_CHECK(app.state.rglpshdef[1][0].det == detAll);
    if (cBattleSaveRecords == 1) {
        TEST_CHECK(!app.state.rgplr[2].fInclude);
        TEST_CHECK(!app.state.rglpshdef[2][0].fInclude);
    } else {
        TEST_CHECK(app.state.rgplr[2].fInclude);
        TEST_CHECK(app.state.rglpshdef[2][0].det == detAll);
        TEST_CHECK(app.state.rgplr[2].cShDef == 1);
        TEST_CHECK(app.state.rgplr[2].cFleet == 0);
    }
    if (fFailBattleSave) StarsThrowError(starsErrorFile, idsErrorWritingFile);
}

static void test_WriteBattles_prepares_each_disclosed_battle(void) {
#ifdef STARS_UI_SDL
    APPSESSION &app = ui::app;
#else
    APPSESSION &app = host::app;
#endif
    COMPATCALLBACKCONTEXTSCOPE callbackContext(&app);
    SHDEF rgshdef[3][16]{};
    FLEET rgfl[2]{};
    FLEET *rglpfl[2] = {&rgfl[0], &rgfl[1]};
    std::uint8_t *lpb, *lpbtldata;
    TOK tok{};
    constexpr std::int16_t cb = 14 + 2 * 29;
    bool fCaught = false;

    TEST_ASSERT(FStarsTestInit(app));
    app.state.game.cPlayer = 3;
    for (std::int16_t i = 0; i < 3; i++) {
        app.state.rgplr[i] = PLAYER{};
        app.state.rglpshdef[i] = rgshdef[i];
    }
    rgfl[0].id = 512; rgfl[0].iPlayer = 1;
    rgfl[1].id = 1024; rgfl[1].iPlayer = 2; rgfl[1].fDead = 1;
    app.state.rglpfl = rglpfl;
    app.state.cFleet = 2;
    lpb = static_cast<std::uint8_t *>(LpAlloc(app, 3 * cb + 2, htBattle));
    std::memset(lpb, 0, 3 * cb + 2);
    for (std::int16_t i = 0; i < 3; i++) {
        lpbtldata = lpb + i * cb;
        BdvFromLp(app, lpbtldata).SetId(i);
        BdvFromLp(app, lpbtldata).SetCtok(2);
        BdvFromLp(app, lpbtldata).SetCplr(2);
        // The first replay is hidden. The next two reveal different enemies.
        BdvFromLp(app, lpbtldata).SetGrfPlr(i == 0 ? 6 : i == 1 ? 3 : 5);
        BdvFromLp(app, lpbtldata).SetCbData(cb);
        BdvFromLp(app, lpbtldata).SetIdPlanet(idPlanetNone);
        tok.iplr = i == 1 ? 1 : 2;
        tok.id = rgfl[tok.iplr - 1].id;
        tok.grobj = grobjFleet;
        tok.csh = 1;
        TEST_ASSERT(FEncodeTok(tok, std::as_writable_bytes(std::span(lpbtldata + 14, 29))));
        TEST_ASSERT(FEncodeTok(tok, std::as_writable_bytes(std::span(lpbtldata + 43, 29))));
    }
    lpb[3 * cb] = lpb[3 * cb + 1] = 0xff;
    app.state.lpbBattleLog = lpb;
    app.state.lpbBattleCur = lpb + 3 * cb;
    RECORDIO io = RecordIO();
    io.pfnWriteRt = CaptureBattleSaveRecord;
    RECORDIOSCOPE recordScope(io);
    StarsRecoveryScope recovery;
    cBattleSaveRecords = 0;
    fFailBattleSave = true;
    try {
        WriteBattles(app, 0);
    } catch (const StarsError &) {
        fCaught = true;
    }
    TEST_CHECK(fCaught && cBattleSaveRecords == 1);
    TEST_CHECK(!app.state.rgplr[2].fInclude);
    cBattleSaveRecords = 0;
    fFailBattleSave = false;
    WriteBattles(app, 0);
    TEST_CHECK(cBattleSaveRecords == 2);
    TEST_CHECK(rgfl[0].fInclude && rgfl[0].det == detSome);
    TEST_CHECK(!rgfl[1].fInclude);
    WriteBattles(app, iplrNone);
    TEST_CHECK(cBattleSaveRecords == 2);
    FreeHb(app, app.state.rglphb[htBattle]);
    app.state.rglphb[htBattle] = nullptr;
    app.state.lpbBattleLog = app.state.lpbBattleCur = nullptr;
    app.state.rglpfl = nullptr;
    app.state.cFleet = 0;
    for (std::int16_t i = 0; i < 3; i++) app.state.rglpshdef[i] = nullptr;
}

static std::vector<std::byte> ReadOwnedSaveBytes(APPSESSION &app, const std::string &szPath) {
    StreamOpen(app, szPath, mdRead);
    StarsFileGuard close(app.state.hf);
    const auto cb = CbFileSize(app.state.hf);
    TEST_ASSERT(cb && *cb >= 0);
    std::vector<std::byte> rgb(static_cast<std::size_t>(*cb));
    TEST_ASSERT(CbReadFile(app.state.hf, rgb) == rgb.size());
    return rgb;
}

static void CheckOwnedSaveRecords(const SAVEDOCUMENT &document) {
    for (const auto &segment : document.rgSegments) {
        for (const auto &record : segment.rgRecords) {
            switch (record.rt) {
            case rtPlr: case rtShDef: case rtPlanet: case rtPlanetB:
            case rtFleetA: case rtFleetB: case rtProdQ: case rtOrderA: case rtOrderB:
            case rtBtlPlan: case rtScore: case rtThing: case rtString: case rtHistHdr:
                TEST_CHECK_(!std::holds_alternative<SAVELEGACY285>(record.body), "record %d has a semantic model", record.rt);
                break;
            default: break;
            }
        }
    }
}

static void test_owned_save_documents(void) {
#ifdef STARS_UI_SDL
    APPSESSION &app = ui::app;
#else
    APPSESSION &app = host::app;
#endif
    COMPATCALLBACKCONTEXTSCOPE callbackContext(&app);
    char szDir[cbTestPath];
    const char *rgszAi[] = {"#1 4"};
    std::int16_t idPlanet;
    bool fPublicPlayer = false, fOwnPlayer = false;

    TEST_ASSERT(FStarsTestInit(app));
    TEST_ASSERT(FStarsTestDir("owned-save-documents", szDir, sizeof(szDir)));
    TEST_ASSERT(FStarsTestNewGame(app, szDir, 12345, rgszAi, 1));
    TEST_ASSERT(FStarsTestLoadHost(app));
    const std::string szBase = app.state.szBase;
    PLANET *lppl = LpplStarsTestHomeworld(app, 0);
    TEST_ASSERT(lppl);
    idPlanet = lppl->id;
    lppl->cMines = 73;
    // Capture must not open or close a file, even indirectly.
    RECORDIO io = RecordIO();
    io.pfnStreamOpen = CaptureFileInput;
    io.pfnFCreateFile = RejectFileInputCreate;
    io.pfnStreamClose = CountPreparationClose;
    cFileInputCalls = 0;
    SAVEDOCUMENT host, player;
    {
        RECORDIOSCOPE records(io);
        host = CaptureDataSave(app, iplrNone);
        player = CaptureDataSave(app, 0);
    }
    TEST_CHECK(cFileInputCalls == 0);
    CheckOwnedSaveRecords(host);
    CheckOwnedSaveRecords(player);
    for (const auto &record : player.rgSegments[0].rgRecords) {
        if (const auto *plr = std::get_if<SAVEPLAYER>(&record.body)) {
            if (plr->iPlayer == 0) { fOwnPlayer = true; TEST_CHECK(plr->plrDetail.has_value()); }
            else { fPublicPlayer = true; TEST_CHECK(!plr->plrDetail && plr->rgmdRelation.empty()); }
        }
        if (const auto *pl = std::get_if<SAVEPLANET>(&record.body); pl && pl->prefix.det <= detMinimal) {
            TEST_CHECK(!pl->environment && !pl->minerals && !pl->rgImprovements);
        }
    }
    TEST_CHECK(fOwnPlayer);
    TEST_CHECK(!fPublicPlayer); // Undiscovered opponents have no record at all.
    auto copy = host;
    for (auto &record : copy.rgSegments[0].rgRecords) {
        if (auto *plr = std::get_if<SAVEPLAYER>(&record.body)) plr->name.sz = "Changed copy";
        if (auto *queue = std::get_if<SAVEQUEUE>(&record.body)) queue->rgprod.clear();
    }
    TEST_ASSERT(FWriteBinarySaveDocument(app, szBase + ".owned", host));
    const auto rgbHost = ReadOwnedSaveBytes(app, szBase + ".owned");
    std::string szJsonError;
    const auto json = JsonFromSaveDocument(app, host, &szJsonError);
    TEST_ASSERT_(json.has_value(), "%s", szJsonError.c_str());
    const auto fromJson = SaveDocumentFromJson(app, *json, &szJsonError);
    TEST_ASSERT_(fromJson.has_value(), "%s", szJsonError.c_str());
    TEST_ASSERT(FWriteBinarySaveDocument(app, szBase + ".json-roundtrip", *fromJson));
    TEST_CHECK(ReadOwnedSaveBytes(app, szBase + ".json-roundtrip") == rgbHost);

    const auto imported = ReadBinarySaveDocument(app, szBase + ".owned");
    TEST_ASSERT(imported);
    CheckOwnedSaveRecords(*imported);
    TEST_ASSERT(FWriteBinarySaveDocument(app, szBase + ".imported", *imported));
    TEST_CHECK(ReadOwnedSaveBytes(app, szBase + ".imported") == rgbHost);
    lppl->cMines = 99;
    DestroyCurGame(app);
    const auto lSeed1 = app.state.lRandSeed1, lSeed2 = app.state.lRandSeed2;
    TEST_ASSERT(FWriteBinarySaveDocument(app, szBase + ".hst", host));
    TEST_ASSERT(FWriteBinarySaveDocument(app, szBase + ".m1", player));
    TEST_CHECK(app.state.lRandSeed1 == lSeed1 && app.state.lRandSeed2 == lSeed2);
    TEST_CHECK(ReadOwnedSaveBytes(app, szBase + ".hst") == rgbHost);
    TEST_ASSERT(FStarsTestLoadHost(app));
    TEST_CHECK(LpplFromId(app, idPlanet)->cMines == 73);
    TEST_ASSERT(FStarsTestLoadPlayer(app, 0));
    TEST_CHECK(LpplFromId(app, idPlanet)->cMines == 73);
    // History retains observation dates; orders retain repeated command types.
    auto history = CaptureHistorySave(app, 0);
    CheckOwnedSaveRecords(history);
    bool fHistoryTurn = false;
    for (const auto &record : history.rgSegments[0].rgRecords) {
        if (const auto *pl = std::get_if<SAVEPLANET>(&record.body); pl && pl->turn) fHistoryTurn = true;
    }
    TEST_CHECK(fHistoryTurn);
    app.state.rgplr[0].fAi = 1; // Suppress unrelated template logging.
    app.state.fLogOff = 0;
    WriteMemResearch(app, 0x2132);
    WriteMemPassword(app, 0x10203040);
    WriteMemResearch(app, 0x3450);
    app.state.game.fDirty = 1;
    app.state.gd.fWriteTurnNum = 0;
    auto orders = CaptureOrdersSave(app, 0);
    TEST_CHECK(app.state.game.fDirty && !app.state.gd.fWriteTurnNum);
    const auto &rg = orders.rgSegments[0].rgRecords;
    TEST_ASSERT(rg.size() >= 5);
    TEST_CHECK(rg[rg.size() - 4].rt == rtLogResearch && std::get<SAVEWORD>(rg[rg.size() - 4].body).w == 0x2132);
    TEST_CHECK(rg[rg.size() - 3].rt == rtChgPassword);
    TEST_CHECK(rg[rg.size() - 2].rt == rtLogResearch && std::get<SAVEWORD>(rg[rg.size() - 2].body).w == 0x3450);
    TEST_ASSERT(FWriteBinarySaveDocument(app, szBase + ".history-owned", history));
    TEST_ASSERT(FWriteBinarySaveDocument(app, szBase + ".orders-owned", orders));
    const auto rgbHistory = ReadOwnedSaveBytes(app, szBase + ".history-owned");
    const auto rgbOrders = ReadOwnedSaveBytes(app, szBase + ".orders-owned");
    app.state.game.fDirty = 0; // This test deliberately discards the live session.
    DestroyCurGame(app);
    TEST_ASSERT(FWriteBinarySaveDocument(app, szBase + ".h1", history));
    TEST_ASSERT(FWriteBinarySaveDocument(app, szBase + ".x1", orders));
    TEST_CHECK(ReadOwnedSaveBytes(app, szBase + ".h1") == rgbHistory);
    TEST_CHECK(ReadOwnedSaveBytes(app, szBase + ".x1") == rgbOrders);
    TEST_ASSERT(FStarsTestLoadPlayer(app, 0));
    TEST_CHECK(app.state.rgplr[0].pctResearch == 80);
    app.state.game.fDirty = 0;
    // The reader preserves actual appended segments, including the original salt.
    TEST_ASSERT(FStarsTestLoadHost(app));
    app.state.game.turn = 1;
    TEST_ASSERT(FWriteDataFile(app, szBase, 0, 1));
    const auto appended = ReadBinarySaveDocument(app, szBase + ".m1");
    TEST_ASSERT(appended && appended->rgSegments.size() == 2);
    const auto rgbAppended = ReadOwnedSaveBytes(app, szBase + ".m1");
    TEST_ASSERT(FWriteBinarySaveDocument(app, szBase + ".appended", *appended));
    TEST_CHECK(ReadOwnedSaveBytes(app, szBase + ".appended") == rgbAppended);
    // Mutable documents are validated before replacing the destination.
    host.rgSegments[0].rgRecords.insert(host.rgSegments[0].rgRecords.begin(), {rtPlr, SAVEWORD{3}});
    TEST_CHECK(!FWriteBinarySaveDocument(app, szBase + ".owned", host));
    TEST_CHECK(ReadOwnedSaveBytes(app, szBase + ".owned") == rgbHost);
    host.rgSegments[0].rgRecords.erase(host.rgSegments[0].rgRecords.begin());
    host.rgSegments[0].header.verMinor = 84;
    TEST_CHECK(!FWriteBinarySaveDocument(app, szBase + ".owned", host));
    host.rgSegments[0].header.verMinor = 85;
    host.rgSegments[0].rgRecords.insert(host.rgSegments[0].rgRecords.begin(), {rtAiData, SAVELEGACY285{std::vector<std::byte>(1024)}});
    TEST_CHECK(!FWriteBinarySaveDocument(app, szBase + ".owned", host));
    TEST_CHECK(ReadOwnedSaveBytes(app, szBase + ".owned") == rgbHost);
    // A missing EOF never returns a partially captured document.
    StreamOpen(app, szBase + ".truncated", mdCreate);
    TEST_ASSERT(CbWriteFile(app.state.hf, std::span(rgbHost).first(rgbHost.size() - 4)) == rgbHost.size() - 4);
    StreamClose(app);
    TEST_CHECK(!ReadBinarySaveDocument(app, szBase + ".truncated"));
    TEST_CHECK(app.state.hf == -1);
}

static void test_owned_save_capture_scope(void) {
#ifdef STARS_UI_SDL
    APPSESSION &app = ui::app;
#else
    APPSESSION &app = host::app;
#endif
    COMPATCALLBACKCONTEXTSCOPE callbackContext(&app);
    std::array<std::byte, 3> rgb{std::byte{1}, std::byte{2}, std::byte{3}};
    PLAYER plr{};
    PLANET pl{};
    bool fCaught = false;
    TEST_ASSERT(FStarsTestInit(app));
    StarsRecoveryScope recovery;
    const auto pfnWrite = RecordIO().pfnWriteRt;
    plr.iPlayer = 1; plr.det = detMinimal; plr.lSalt = 12345; plr.rgTech[0] = 26;
    pl.id = 3; pl.iPlayer = 1; pl.det = detMinimal; pl.turn = 12;
    pl.cMines = 900; pl.rgwtMin[0] = 123456;
    const auto partial = CaptureSaveDocument(app, [&] {
        WriteBOF(app, 0, dtTurn, 0);
        WriteRtPlr(app, &plr);
        WritePlanet(app, &pl, rtPlanetB, 1);
        WriteRtEof(app, 0);
    });
    const auto &publicPlayer = std::get<SAVEPLAYER>(partial.rgSegments[0].rgRecords[0].body);
    const auto &publicPlanet = std::get<SAVEPLANET>(partial.rgSegments[0].rgRecords[1].body);
    TEST_CHECK(!publicPlayer.plrDetail && publicPlayer.rgmdRelation.empty());
    TEST_CHECK(!publicPlanet.environment && !publicPlanet.minerals && !publicPlanet.rgImprovements);
    TEST_CHECK(publicPlanet.turn == 12);
    auto document = CaptureSaveDocument(app, [&] {
        WriteBOF(app, 0, dtTurn, 0);
        auto inner = CaptureSaveDocument(app, [&] {
            WriteBOF(app, 0, dtTurn, 0);
            WriteRtEof(app, 0);
        });
        TEST_CHECK(inner.rgSegments.size() == 1 && inner.rgSegments[0].rgRecords.size() == 1);
        try {
            CaptureSaveDocument(app, [&] { StarsThrowError(starsErrorFile, idsErrorWritingFile); });
        } catch (const StarsError &) { fCaught = true; }
        RecordIO().pfnWriteRt(app, rtAiData, rgb);
        WriteRtEof(app, 0);
    });
    TEST_CHECK(fCaught && RecordIO().pfnWriteRt == pfnWrite);
    rgb.fill(std::byte{0});
    const auto &legacy = std::get<SAVELEGACY285>(document.rgSegments[0].rgRecords[0].body);
    TEST_CHECK(legacy.rgb.size() == 3 && legacy.rgb[0] == std::byte{1} && legacy.rgb[2] == std::byte{3});
    // A second complete segment is legal only for a multi-turn document.
    document.rgSegments.push_back(document.rgSegments[0]);
    document.rgSegments[0].header.fMulti = 1;
    auto moved = std::move(document);
    TEST_CHECK(moved.rgSegments[1].rgRecords.size() == 2);
    TEST_CHECK(EncodeBinarySaveRecord(app, moved.rgSegments[1].rgRecords[0]) == std::optional(legacy.rgb));
}


static std::string ReadPersistedSave(const std::string &path) {
    NATIVEFILEOWNER file(PfNativeOpen(path, NATIVEFILEMODE::read), ICloseNativeFile);
    TEST_ASSERT(file);
    const auto size = CbNativeFile(file.get());
    TEST_ASSERT(size && *size >= 0);
    std::string text(static_cast<std::size_t>(*size), '\0');
    TEST_ASSERT(CbReadNativeFile(file.get(), std::as_writable_bytes(std::span(text))) == text.size());
    return text;
}

static void FailJsonOutput(APPSESSION &app, RecordType rt, std::span<const std::byte> rgb) {
    if (rt != rtBOF) StarsThrowError(starsErrorFile, idsErrorWritingFile);
    WriteRt(app, rt, rgb);
}

static void test_structured_save_pipeline(SAVEFORMAT format) {
#ifdef STARS_UI_SDL
    APPSESSION &app = ui::app;
#else
    APPSESSION &app = host::app;
#endif
    COMPATCALLBACKCONTEXTSCOPE callbackContext(&app);
    char szDir[cbTestPath];
    const char *rgszAi[] = {"#6 4"};
    TEST_ASSERT(FStarsTestInit(app));
    TEST_CHECK(app.state.saveFormat == SAVEFORMAT::binary);
    NATIVECLEANUPSCOPE restore([&]() noexcept { app.state.saveFormat = SAVEFORMAT::binary; });
    TEST_CHECK(ParseCmdLine(app, format == SAVEFORMAT::cbor ? "--save-format=cbor" : "--save-format=json").fValid);
    TEST_CHECK(app.state.saveFormat == format);
    TEST_CHECK(!ParseCmdLine(app, "--save-format=typo").fValid);
    TEST_ASSERT(FStarsTestDir(format == SAVEFORMAT::cbor ? "cbor-save-pipeline" : "json-save-pipeline", szDir, sizeof(szDir)));
    TEST_ASSERT(FStarsTestNewGame(app, szDir, 12345, rgszAi, 1));
    const std::string base = app.state.szBase;
    std::string error;
    for (const auto *suffix : {".xy", ".hst", ".m1", ".m2"}) {
        const auto persisted = ReadPersistedSave(base + suffix);
        TEST_CHECK(persisted.starts_with(format == SAVEFORMAT::cbor ? "\xd9\xd9\xf7" : "{"));
        const auto document = ReadSaveDocument(app, base + suffix, &error);
        TEST_ASSERT_(document.has_value(), "%s: %s", suffix, error.c_str());
        TEST_ASSERT(FWriteSaveDocument(app, base + ".binary", *document));
        const auto binary = ReadPersistedSave(base + ".binary");
        TEST_CHECK(!binary.starts_with(format == SAVEFORMAT::cbor ? "\xd9\xd9\xf7" : "{"));
        const auto reread = ReadSaveDocument(app, base + ".binary", &error);
        TEST_ASSERT_(reread.has_value(), "%s", error.c_str());
        TEST_CHECK((format == SAVEFORMAT::cbor ? CborFromSaveDocument(app, *reread) : JsonFromSaveDocument(app, *reread)) == std::optional(persisted));
        NATIVEFILEOWNER image(PfOpenSaveImage(base + suffix), ICloseNativeFile);
        TEST_ASSERT(image);
        const auto size = CbNativeFile(image.get());
        TEST_CHECK(size == std::optional<std::int64_t>(binary.size()));
#ifdef STARS_UI_SDL
        const auto &header = document->rgSegments.front().header;
        const auto inspected = FInspectSavedFile(base + suffix, static_cast<DtFileType>(header.dt), header.iPlayer, {true, true});
        TEST_CHECK(inspected.fComplete && inspected.info.lidGame == header.lidGame && inspected.info.turn == header.turn);
#endif
    }
    {
        StreamOpen(app, base + ".xy", mdRead);
        TEST_ASSERT(FDocumentStream(app));
        const auto seeds = GetFileSeeds(app);
        // The retained native handle still refers to the source text/CBOR file.
        TEST_CHECK(LSeekFile(app.state.hf, 0, NATIVESEEKORIGIN::begin) == 0);
        std::byte first{};
        TEST_CHECK(CbReadFile(app.state.hf, std::span(&first, 1)) == 1);
        TEST_CHECK(first == (format == SAVEFORMAT::cbor ? std::byte{0xd9} : std::byte{'{'}));
        ReadRt(app); TEST_CHECK(app.state.hdrCur.rt == rtBOF);
        ReadRt(app); TEST_CHECK(app.state.hdrCur.rt == rtGame);
        const auto ibStars = LSeekSaveStream(app, 0, NATIVESEEKORIGIN::current);
        std::array<std::byte, cbWireStarpack> star{};
        RgFromStream(app, star);
        TEST_CHECK(LSeekSaveStream(app, 1, NATIVESEEKORIGIN::begin) == -1);
        TEST_CHECK(LSeekSaveStream(app, ibStars, NATIVESEEKORIGIN::begin) == ibStars);
        std::array<std::byte, cbWireStarpack> again{};
        RgFromStream(app, again); TEST_CHECK(again == star);
        TEST_CHECK(LSeekSaveStream(app, -4, NATIVESEEKORIGIN::end) >= 0);
        ReadRt(app); TEST_CHECK(app.state.hdrCur.rt == rtEOF);
        TEST_CHECK(CbSaveStream(app) == LSeekSaveStream(app, 0, NATIVESEEKORIGIN::current));
        TEST_CHECK(GetFileSeeds(app).lSeed1 == seeds.lSeed1 && GetFileSeeds(app).lSeed2 == seeds.lSeed2);
        StreamClose(app);
        TEST_CHECK(app.state.hf == -1 && !app.state.saveStream);
    }
    TEST_ASSERT(FStarsTestLoadHost(app));
    TEST_ASSERT(FStarsTestGenerate(app));
    TEST_ASSERT(FStarsTestLoadHost(app));
    TEST_CHECK(app.state.game.turn == 1);
    TEST_ASSERT(FStarsTestLoadPlayer(app, 0));
    app.state.vrgZipProd[0].cpq = 1;
    app.state.vrgZipProd[0].fNoResearch = !app.state.rgplr[0].zpq1.fNoResearch;
    TEST_ASSERT(FWriteLogFile(app, base, 0));
    const auto humanOrders = ReadSaveDocument(app, base + ".x1", &error);
    TEST_ASSERT_(humanOrders.has_value(), "%s", error.c_str());
    TEST_CHECK(ReadPersistedSave(base + ".x1").starts_with(format == SAVEFORMAT::cbor ? "\xd9\xd9\xf7" : "{"));
    TEST_CHECK(std::ranges::any_of(humanOrders->rgSegments[0].rgRecords, [](const auto &record) { return record.rt == rtLogPlayerZpq1; }));
    TEST_ASSERT(FWritePlayerFiles(app, base, 0));
    const auto savedOrders = ReadPersistedSave(base + ".x1");
    const auto savedHistory = ReadPersistedSave(base + ".h1");
    {
        RECORDIO io = RecordIO();
        io.pfnFCreateFile = [](APPSESSION &owner, DtFileType dt, std::int16_t player, std::optional<std::string_view> name) -> std::int16_t {
            return dt == dtHist ? 0 : FCreateFile(owner, dt, player, name);
        };
        RECORDIOSCOPE records(io);
        app.state.game.fDirty = 1; app.state.gd.fWriteTurnNum = 0;
        TEST_CHECK(!FWritePlayerFiles(app, base, 0));
        TEST_CHECK(app.state.game.fDirty && !app.state.gd.fWriteTurnNum);
    }
    TEST_CHECK(ReadPersistedSave(base + ".x1") == savedOrders && ReadPersistedSave(base + ".h1") == savedHistory);
    app.state.game.fDirty = 1;
    app.state.gd.fWriteTurnNum = 0;
    {
        RECORDIO io = RecordIO(); io.pfnWriteRt = FailJsonOutput;
        RECORDIOSCOPE records(io);
        TEST_CHECK(!FWriteLogFile(app, base, 0));
        TEST_CHECK(app.state.hf == -1 && !app.state.saveStream);
        TEST_CHECK(app.state.game.fDirty && !app.state.gd.fWriteTurnNum);
    }
    TEST_CHECK(ReadPersistedSave(base + ".x1") == savedOrders);
    app.state.game.fDirty = 0;
    TEST_ASSERT(FStarsTestLoadHost(app));
    // AI history and orders also use the selected format and load through the
    // same adapters; history must retain its owner's distinct AI layout.
    const auto history = ReadSaveDocument(app, base + ".h2", &error);
    TEST_ASSERT_(history.has_value(), "%s", error.c_str());
    TEST_CHECK(ReadPersistedSave(base + ".h2").starts_with(format == SAVEFORMAT::cbor ? "\xd9\xd9\xf7" : "{"));
    auto host = ReadSaveDocument(app, base + ".hst", &error);
    TEST_ASSERT_(host.has_value(), "%s", error.c_str());
    auto &records = host->rgSegments.front().rgRecords;
    for (auto &record : records) if (auto *player = std::get_if<SAVEPLAYER>(&record.body)) {
        player->name = SAVETEXT{"Étoiles 🌟", false}; break;
    }
    const auto json = JsonFromSaveDocument(app, *host, &error);
    TEST_ASSERT_(json.has_value(), "%s", error.c_str());
    TEST_CHECK(json->find("Étoiles 🌟") != std::string::npos);
    TEST_CHECK(SaveDocumentFromJson(app, *json).has_value());
    for (const auto *value : {"3", "-1", "1.5", "1e0", "01", "9223372036854775808", "true", "null"}) {
        auto bad = *json;
        const auto pos = bad.find("\"schemaVersion\": 2");
        TEST_ASSERT(pos != std::string::npos);
        bad.replace(pos + std::string_view("\"schemaVersion\": ").size(), 1, value);
        TEST_CHECK_(!SaveDocumentFromJson(app, bad, &error), "reject schema value %s", value);
        TEST_CHECK(!error.empty());
    }
    TEST_CHECK(!SaveDocumentFromJson(app, "{\"format\":\"sdl-stars\"," + json->substr(1)));
    TEST_CHECK(!SaveDocumentFromJson(app, "{\"extra\":0," + json->substr(1)));
    TEST_CHECK(!SaveDocumentFromJson(app, json->substr(0, json->size() - 3)));
    TEST_CHECK(!SaveDocumentFromJson(app, *json + "false"));
    TEST_CHECK(!SaveDocumentFromJson(app, "{\"x\":\"\\ud800\"}"));
    TEST_CHECK(SaveDocumentFromJson(app, "\xef\xbb\xbf \n" + *json).has_value());
    const auto before = ReadPersistedSave(base + ".hst");
    host->rgSegments.front().rgRecords.pop_back();
    TEST_CHECK(!FWriteSaveDocument(app, base + ".hst", *host, SAVEFORMAT::json));
    TEST_CHECK(ReadPersistedSave(base + ".hst") == before);
    // Publication failure closes a partial image without replacing a good save.
    bool caught = false;
    {
        StarsRecoveryScope recovery;
        StarsFileGuard close(app.state.hf);
        try { OpenJsonSaveStream(app, base + ".hst"); WriteBOF(app, iplrNone, dtHost, 0); StreamClose(app); }
        catch (const StarsError &) { caught = true; }
    }
    TEST_CHECK(caught && app.state.hf == -1);
    TEST_CHECK(ReadPersistedSave(base + ".hst") == before);
    TEST_ASSERT(FStarsTestLoadHost(app));
    app.state.game.turn = 2;
    TEST_ASSERT(FWriteDataFile(app, base, 0, 1));
    const auto appended = ReadSaveDocument(app, base + ".m1", &error);
    TEST_ASSERT_(appended.has_value(), "%s", error.c_str());
    TEST_CHECK(appended->rgSegments.size() >= 2);
    {
        const auto bytes = ReadPersistedSave(base + ".m1");
        OpenJsonSaveStream(app, base + ".m1");
        TEST_CHECK(FDocumentStream(app) && app.state.hf == -1);
        TEST_CHECK(!ReadBinarySaveDocument(app, base + ".xy"));
        TEST_CHECK(!FWriteBinarySaveDocument(app, base + ".m1", *appended));
        AbortJsonSaveStream(app);
        TEST_CHECK(ReadPersistedSave(base + ".m1") == bytes);
    }
    // Switching output back leaves the JSON universe readable alongside newly
    // written binary host/turn files.
    TEST_CHECK(ParseCmdLine(app, "--save-format=binary").fValid);
    TEST_ASSERT(FStarsTestSaveGame(app));
    TEST_CHECK(!ReadPersistedSave(base + ".hst").starts_with(format == SAVEFORMAT::cbor ? "\xd9\xd9\xf7" : "{"));
    TEST_CHECK(ReadPersistedSave(base + ".xy").starts_with(format == SAVEFORMAT::cbor ? "\xd9\xd9\xf7" : "{"));
    TEST_ASSERT(FStarsTestLoadHost(app));
    TEST_CHECK(app.state.game.turn == 2);
    app.state.game.fDirty = 0;
    DestroyCurGame(app);
}


static void test_json_partial_commands_and_messages(void) {
#ifdef STARS_UI_SDL
    APPSESSION &app = ui::app;
#else
    APPSESSION &app = host::app;
#endif
    COMPATCALLBACKCONTEXTSCOPE callbackContext(&app);
    TEST_ASSERT(FStarsTestInit(app));
    std::array<std::byte, cbWireZipProdQ1> rgb{};
    ZIPPRODQ1 templateValue{};
    templateValue.fNoResearch = 1;
    templateValue.cpq = 12;
    FEncodeZipProdQ1(templateValue, rgb);
    std::string error;
    for (std::size_t cb = 0; cb <= rgb.size(); cb++) {
        const auto document = CaptureSaveDocument(app, [&] {
            WriteBOF(app, 0, dtLog, 0);
            RecordIO().pfnWriteRt(app, rtLogPlayerZpq1, std::span(rgb).first(cb));
            RecordIO().pfnWriteRt(app, rtEOF, {});
        });
        TEST_CHECK(std::holds_alternative<SAVEEXTENDED>(document.rgSegments[0].rgRecords[0].body));
        const auto json = JsonFromSaveDocument(app, document, &error);
        TEST_ASSERT_(json.has_value(), "prefix %zu: %s", cb, error.c_str());
        const auto restored = SaveDocumentFromJson(app, *json, &error);
        TEST_ASSERT_(restored.has_value(), "%s", error.c_str());
        TEST_CHECK(EncodeBinarySaveRecord(app, restored->rgSegments[0].rgRecords[0]) ==
                   std::optional(std::vector<std::byte>(rgb.begin(), rgb.begin() + cb)));
    }
    for (bool packed : {false, true}) {
        const std::string text = packed ? "hello neighbour, hello neighbour" : "Bonjour 🌟\nÉtoiles";
        std::array<std::byte, 1001> payload{};
        auto *message = LpmsgplrAlloc(app, sizeof(MSGPLR) + payload.size());
        TEST_ASSERT(message);
        message->lpmsgplrNext = nullptr;
        message->iPlrFrom = 0; message->iPlrTo = 1; message->iInRe = -1;
        if (packed) {
            const auto cb = FCompressUserString(app, text, payload);
            TEST_ASSERT(cb);
            message->cLen = static_cast<std::int16_t>(*cb);
        } else {
            std::memcpy(payload.data(), text.c_str(), text.size() + 1);
            message->cLen = -static_cast<std::int16_t>(text.size() + 1);
        }
        std::memcpy(message->rgbMsg(), payload.data(), std::abs(message->cLen));
        const auto document = CaptureSaveDocument(app, [&] {
            WriteBOF(app, 0, dtLog, 0); WriteRtPlrMsg(app, message); RecordIO().pfnWriteRt(app, rtEOF, {});
        });
        const auto binary = EncodeBinarySaveRecord(app, document.rgSegments[0].rgRecords[0]);
        const auto json = JsonFromSaveDocument(app, document, &error);
        TEST_ASSERT_(json.has_value(), "%s", error.c_str());
        const auto restored = SaveDocumentFromJson(app, *json, &error);
        TEST_ASSERT_(restored.has_value(), "%s", error.c_str());
        TEST_CHECK(EncodeBinarySaveRecord(app, restored->rgSegments[0].rgRecords[0]) == binary);
        const auto &fields = std::get<SAVEEXTENDED>(restored->rgSegments[0].rgRecords[0].body).fields;
        TEST_CHECK(fields.At("text").String() == text);
        auto invalid = *restored;
        std::get<SAVEEXTENDED>(invalid.rgSegments[0].rgRecords[0].body).fields["unknown"] = SAVEVALUE(std::int64_t{1});
        TEST_CHECK(!JsonFromSaveDocument(app, invalid, &error));
        HeapIO().pfnFree(app, message, htPlrMsg);
    }
}

static void test_json_save_pipeline() { test_structured_save_pipeline(SAVEFORMAT::json); }
static void test_cbor_save_pipeline() { test_structured_save_pipeline(SAVEFORMAT::cbor); }

static void test_game_checkpoint_heap_ownership() {
    APPSESSION app;
    app.state.mphtcbAlloc[htPlanets] = 128;
    app.state.mphtcbAlloc[htMisc] = 128;
    auto *original = LphbAlloc(app, 16, htPlanets);
    auto *retired = LphbAlloc(app, 16, htMisc);
    const auto cb = original->cbBlock;
    const auto *bytes = static_cast<const std::byte *>(original->hmem);
    const std::vector<std::byte> saved(bytes, bytes + cb);
    app.state.szBatch = "original batch";
    app.state.lRandSeed1 = 123;
    {
        NATIVEGAMECHECKPOINT checkpoint(app);
        app.state.szBatch = "changed batch";
        app.state.lRandSeed1 = 456;
        auto *grown = LphbReAlloc(app, original);
        TEST_CHECK(grown != original && grown->cbBlock > cb);
        FreeHb(app, retired);
        LphbAlloc(app, 32, htMisc);
        LphbAlloc(app, 32, htShips);
    }
    TEST_CHECK(app.state.rglphb[htPlanets] == original && app.state.rglphb[htMisc] == retired);
    TEST_CHECK(app.state.rglphb[htShips] == nullptr);
    TEST_CHECK(app.state.szBatch == "original batch" && app.state.lRandSeed1 == 123);
    TEST_CHECK(std::memcmp(original, saved.data(), saved.size()) == 0);
    {
        NATIVEGAMECHECKPOINT checkpoint(app);
        auto *grown = LphbReAlloc(app, original);
        FreeHb(app, retired);
        app.state.lRandSeed1 = 789;
        checkpoint.Commit();
        TEST_CHECK(app.state.rglphb[htPlanets] == grown);
    }
    TEST_CHECK(app.state.rglphb[htMisc] == nullptr && app.state.lRandSeed1 == 789);
    TEST_CHECK(app.heaps.lpCheckpoint == nullptr);
}

static void test_failed_generation_restores_memory() {
#ifdef STARS_UI_SDL
    APPSESSION &app = ui::app;
#else
    APPSESSION &app = host::app;
#endif
    COMPATCALLBACKCONTEXTSCOPE callbackContext(&app);
    TEST_ASSERT(FStarsTestInit(app));
    char szDir[cbTestPath];
    const char *rgszAi[] = {"#6 4"};
    TEST_ASSERT(FStarsTestDir("failed-memory-generation", szDir, sizeof(szDir)));
    for (const auto format : {SAVEFORMAT::binary, SAVEFORMAT::json, SAVEFORMAT::cbor}) {
        app.state.saveFormat = format;
        TEST_ASSERT(FStarsTestNewGame(app, szDir, 12345, rgszAi, 1));
        TEST_ASSERT(FStarsTestLoadHost(app));
        const APPGAMEVALUES before = app.state;
        std::vector<std::pair<HB *, std::vector<std::byte>>> heaps;
        for (auto *root : app.state.rglphb)
            for (auto *heap = root; heap; heap = heap->lphbNext) {
                const auto *rgb = static_cast<const std::byte *>(heap->hmem);
                heaps.push_back({heap, {rgb, rgb + heap->cbBlock}});
            }
        {
            RECORDIO io = RecordIO();
            io.pfnFCreateFile = [](APPSESSION &owner, DtFileType dt, std::int16_t player, std::optional<std::string_view> name) -> std::int16_t {
                return dt == dtHost ? 0 : FCreateFile(owner, dt, player, name);
            };
            RECORDIOSCOPE records(io);
            TEST_CHECK(!FGenerateTurn(app));
        }
        TEST_CHECK(std::memcmp(&app.state.game, &before.game, sizeof(GAME)) == 0);
        TEST_CHECK(std::memcmp(&app.state.gd, &before.gd, sizeof(GDATA)) == 0);
        TEST_CHECK(app.state.idPlayer == before.idPlayer && app.state.lpPlanets == before.lpPlanets && app.state.rglpfl == before.rglpfl);
        TEST_CHECK(app.state.lRandSeed1 == before.lRandSeed1 && app.state.lRandSeed2 == before.lRandSeed2);
        TEST_CHECK(app.state.lFileSeed1 == before.lFileSeed1 && app.state.lFileSeed2 == before.lFileSeed2);
        TEST_CHECK(app.state.hf == -1 && !app.state.saveStream && !app.state.lpSaveFamily && !app.heaps.lpCheckpoint);
        TEST_CHECK(std::memcmp(app.state.rglphb, before.rglphb, sizeof(before.rglphb)) == 0);
        for (const auto &[heap, bytes] : heaps) TEST_CHECK(std::memcmp(heap, bytes.data(), bytes.size()) == 0);
        // Retry immediately: neither the caller nor the test reloads disk state.
        TEST_CHECK(FGenerateTurn(app));
        TEST_CHECK(app.state.game.turn == before.game.turn + 1);
        DestroyCurGame(app);
    }
    app.state.saveFormat = SAVEFORMAT::binary;
}

static void test_failed_generation_restores_family() {
#ifdef STARS_UI_SDL
    APPSESSION &app = ui::app;
#else
    APPSESSION &app = host::app;
#endif
    COMPATCALLBACKCONTEXTSCOPE callbackContext(&app);
    TEST_ASSERT(FStarsTestInit(app));
    char szDir[cbTestPath];
    const char *rgszAi[] = {"#6 4"};
    TEST_ASSERT(FStarsTestDir("failed-family-generation", szDir, sizeof(szDir)));
    TEST_ASSERT(FStarsTestNewGame(app, szDir, 12345, rgszAi, 1));
    TEST_ASSERT(FStarsTestGenerate(app));
    DestroyCurGame(app); app.state.idPlayer = iplrNone; EnsureAis(app);
    const std::string base = app.state.szBase;
    const std::string directory = base.substr(0, base.find_last_of("/\\") + 1);
    std::vector<std::pair<std::string, std::string>> files;
    for (const auto *suffix : {".xy", ".hst", ".m1", ".m2", ".x1", ".x2", ".h1", ".h2"})
        if (FFileExists(base + suffix)) files.emplace_back(base + suffix, ReadPersistedSave(base + suffix));
    for (const auto *suffix : {".hst", ".m1", ".m2", ".x1", ".x2"}) {
        const auto path = directory + "backup/" + base.substr(directory.size()) + suffix;
        if (FFileExists(path)) files.emplace_back(path, ReadPersistedSave(path));
    }
    {
        RECORDIO io = RecordIO();
        io.pfnFCreateFile = [](APPSESSION &owner, DtFileType dt, std::int16_t player, std::optional<std::string_view> name) -> std::int16_t {
            return dt == dtTurn && player == 1 ? 0 : FCreateFile(owner, dt, player, name);
        };
        RECORDIOSCOPE records(io);
        app.state.ini.fGen = 1;
        app.state.ini.cTurnGen = 3;
        TEST_CHECK(FRunCmdLine(app));
        TEST_CHECK(app.state.vretExitValue == 2 && app.state.ini.cTurnGen == 3);
        app.state.ini.fGen = 0; app.state.ini.cTurnGen = 0;
    }
    for (const auto &[path, bytes] : files) TEST_CHECK_(ReadPersistedSave(path) == bytes, "restored %s", path.c_str());
    TEST_ASSERT(FStarsTestLoadHost(app)); TEST_CHECK(app.state.game.turn == 1);
    TEST_CHECK(FGenerateTurn(app));
    TEST_ASSERT(FStarsTestLoadHost(app)); TEST_CHECK(app.state.game.turn == 2);
    DestroyCurGame(app);
    const auto savedHost = ReadPersistedSave(base + ".hst"), savedUniverse = ReadPersistedSave(base + ".xy");
    {
        RECORDIO io = RecordIO();
        io.pfnFCreateFile = [](APPSESSION &owner, DtFileType dt, std::int16_t player, std::optional<std::string_view> name) -> std::int16_t {
            return dt == dtTurn && player == 1 ? 0 : FCreateFile(owner, dt, player, name);
        };
        RECORDIOSCOPE records(io);
        TEST_CHECK(!FStarsTestNewGame(app, szDir, 54321, rgszAi, 1));
    }
    TEST_CHECK(ReadPersistedSave(base + ".hst") == savedHost && ReadPersistedSave(base + ".xy") == savedUniverse);
    CchCopyUtf8(std::span{app.state.szBase}, base);
    TEST_ASSERT(FStarsTestLoadHost(app)); TEST_CHECK(app.state.game.turn == 2);
    DestroyCurGame(app);
}

static void test_cbor_values() {
    const std::string prefix = "\xd9\xd9\xf7";
    const auto value = SaveValueFromCbor(prefix + "\x83\x01\x21\x62\xc3\xa9");
    TEST_ASSERT(value);
    const auto &array = std::get<SAVEVALUE::ARRAY>(value->value);
    TEST_CHECK(array[0].Number() == 1 && array[1].Number() == -2 && array[2].String() == "é");
    TEST_CHECK(CborFromSaveValue(*value) == std::optional(prefix + "\x83\x01\x21\x62\xc3\xa9"));
    for (const auto n : {std::numeric_limits<std::int64_t>::min(), std::int64_t{-25}, std::int64_t{0}, std::int64_t{24}, std::int64_t{65536}, std::numeric_limits<std::int64_t>::max()}) {
        const auto bytes = CborFromSaveValue(SAVEVALUE(n)); TEST_ASSERT(bytes);
        const auto parsed = SaveValueFromCbor(*bytes); TEST_ASSERT(parsed); TEST_CHECK(parsed->Number() == n);
        for (std::size_t cb = 0; cb < bytes->size(); cb++) TEST_CHECK(!SaveValueFromCbor(bytes->substr(0, cb)));
    }
    for (const auto &bytes : {std::string("\xa2\x61x\x01\x61x\x02"), std::string("\x9f\xff"), std::string("\x61\xff"),
                              std::string("\x41x"), std::string("\xf9\x3c\x00", 3), std::string("\xc0\x61x"), std::string("\xf6\xf6")})
        TEST_CHECK(!SaveValueFromCbor(prefix + bytes));
}

static void test_editable_save_fields() {
#ifdef STARS_UI_SDL
    APPSESSION &app = ui::app;
#else
    APPSESSION &app = host::app;
#endif
    COMPATCALLBACKCONTEXTSCOPE callbackContext(&app);
    TEST_ASSERT(FStarsTestInit(app));
    char szDir[cbTestPath];
    TEST_ASSERT(FStarsTestDir("editable-save-fields", szDir, sizeof(szDir)));
    TEST_ASSERT(FStarsTestNewGame(app, szDir, 12345, nullptr, 0));
    std::string error;
    const auto doc = ReadSaveDocument(app, std::string(app.state.szBase) + ".hst", &error); TEST_ASSERT(doc);
    const auto text = JsonFromSaveDocument(app, *doc, &error); TEST_ASSERT(text);
    auto value = SaveValueFromJson(*text); TEST_ASSERT(value);
    // Version 1 remains accepted and exactly equivalent.
    const auto old = JsonFromSaveValue(ExpandSaveValue(app, *value)); TEST_ASSERT(old);
    const auto restored = SaveDocumentFromJson(app, *old, &error); TEST_ASSERT_(restored, "%s", error.c_str());
    TEST_CHECK(JsonFromSaveDocument(app, *restored) == text);
    bool fFleet = false;
    for (auto &segment : std::get<SAVEVALUE::ARRAY>((*value)["segments"].value))
        for (auto &record : std::get<SAVEVALUE::ARRAY>(segment["records"].value)) {
            // All encoding hints are optional for hand-authored documents.
            std::get<SAVEVALUE::OBJECT>(record.value).erase("encoding");
            if (record.At("type").String() != "fleet") continue;
            auto &data = record["data"];
            TEST_CHECK(!std::get<SAVEVALUE::OBJECT>(data.value).contains("shipMask"));
            std::get<SAVEVALUE::ARRAY>(data["ships"].value)[0] = SAVEVALUE(std::int64_t{300});
            if (std::get<SAVEVALUE::OBJECT>(data.value).contains("cargo"))
                std::get<SAVEVALUE::ARRAY>(data["cargo"].value)[0] = SAVEVALUE(std::int64_t{100000});
            fFleet = true;
        }
    TEST_CHECK(fFleet);
    const auto edited = JsonFromSaveValue(*value); TEST_ASSERT(edited);
    const auto parsed = SaveDocumentFromJson(app, *edited, &error); TEST_ASSERT_(parsed, "%s", error.c_str());
    const auto expanded = ExpandSaveValue(app, *value);
    for (const auto &segment : std::get<SAVEVALUE::ARRAY>(expanded.At("segments").value))
        for (const auto &record : std::get<SAVEVALUE::ARRAY>(segment.At("records").value))
            if (record.At("type").String() == "fleet") TEST_CHECK(record.At("data").At("byteCounts").Number() == 0);
    auto invalid = *value;
    auto &record = std::get<SAVEVALUE::ARRAY>(std::get<SAVEVALUE::ARRAY>(invalid["segments"].value)[0]["records"].value)[0];
    record["encoding"] = SAVEVALUE::Object(); record["encoding"]["/unknown"] = SAVEVALUE(std::int64_t{0});
    TEST_CHECK(!SaveDocumentFromJson(app, *JsonFromSaveValue(invalid)));
}

TEST_LIST = {{"heap checkpoint preserves original addresses on rollback and releases retired blocks on commit", test_game_checkpoint_heap_ownership},
             {"failed generation restores memory and RNG in all formats without a caller reload", test_failed_generation_restores_memory},
             {"failed turn publication restores family and backups before retry", test_failed_generation_restores_family},
             {"CBOR values follow RFC 8949 and reject malformed input", test_cbor_values},
             {"editable schema derives bookkeeping and accepts version 1", test_editable_save_fields},
             {"CBOR game files round trip, validate and switch formats", test_cbor_save_pipeline},
             {"JSON retains partial template commands and player messages", test_json_partial_commands_and_messages},
             {"JSON game files round trip, validate and switch formats", test_json_save_pipeline},
             {"owned documents survive game teardown and preserve binary behavior", test_owned_save_documents},
             {"owned capture restores scopes and retains compatibility payloads", test_owned_save_capture_scope},
             {"appended turn retains its first segment and loads the latest", test_FWriteDataFile_appends_turn_segment},
             {"orders output preserves command order and failure state", test_FWriteLogFile_sequence_and_failure},
             {"data preparation updates generated orders without output", test_PrepareDataFile_without_output},
             {"obscured planet output never mutates the live starbase", test_FWriteDataFile_obscured_copy},
             {"battle disclosure precedes each write and stops on failure", test_WriteBattles_prepares_each_disclosed_battle},
             {"loader admits filenames before state and I/O changes", test_LoadGame_filename_admission},
             {"orders writer admits filenames before state and I/O changes", test_WriteLog_filename_admission},
             {"loader inputs survive shared-buffer changes and replay complete orders", test_LoadGame_owned_inputs},
             {"load rejects unavailable size instead of matching error sentinels", test_Load_requires_size_result}, {"thing records retain exact encrypted bytes and seed consumption", test_WriteRtThing_bytes},
             {"player partial record keeps exact bytes and seed consumption", test_WriteRtPlr_partial_bytes},
             {"planet history preserves exact encrypted bytes", test_WritePlanet_minimal_history_bytes},
             {"planet reads retain partial updates and physical scratch", test_FReadPlanet_partial_publication},
             {"score records preserve encrypted bytes and seed consumption", test_WriteRtScore_bytes},
             {"battle-plan deletion encodes only its two-byte header", test_battle_plan_deletion_wire},
             {"battle continuation bytes and boundaries", test_battle_continuations},
             {"fleet readers preserve scratch admission and incremental publication", test_fleet_scratch_admission},
             {"ship-design bytes preserve import admission and knowledge", test_design_wire_admission},
             {"UTF-8 records require complete in-record text", test_utf8_record_bounds},
             {"invalid saved names never publish a record", test_invalid_written_names},
             {"design encoding respects destination spans and keeps wire text", test_design_encoder_spans},
             {"maximum raw UTF-8 battle-plan names round trip", test_utf8_raw_battle_plan},
             {"design and battle-plan readers respect text record boundaries", test_utf8_design_and_plan_bounds},
             {"UTF-8 saved names and byte capacities", test_utf8_saved_names},
             {"SetVisPFInit host sentinel", test_SetVisPFInit_host},
             {"FWriteDataFile Claim Adjuster sees only habitat", test_FWriteDataFile_claim_adjuster_sees_only_habitat},
             {"SetVisPFFleets sees a cloaked starbase", test_SetVisPFFleets_cloaked_starbase},
             {"SetVisPFFleets long-range scanner sees a cloaked starbase", test_SetVisPFFleets_cloaked_starbase_long_range},
             {"WriteBOF writes version 2.85", test_WriteBOF_writes_version_2_85},
             {"FOpenFile reports unsupported versions and corrupt headers", test_FOpenFile_reports_unsupported_versions_and_corruption},
             {"FWriteDataFile masks other players' things", test_FWriteDataFile_masks_other_players_things},
             {NULL, NULL}};
