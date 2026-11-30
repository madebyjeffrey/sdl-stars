#include <algorithm>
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
#include <type_traits>
#include <variant>
#include <vector>
#include "acutest.h"
import stars.core;
#ifdef STARS_UI_SDL
import stars.ui;
#endif
import stars.errors;
#include <array>
#include <string_view>
#include <string>

static int cRaceInputOpen;
static std::string szRaceInputOpened;
static void OpenRaceInputAndMutate(APPSESSION &app, std::string_view psz, MdOpenFlags md) {
    ++cRaceInputOpen;
    szRaceInputOpened = psz;
    StreamOpen(app, psz, md);
    CchCopyUtf8(std::span{app.state.szWork}, "changed-by-open");
    CchCopyUtf8(std::span{app.state.szBase}, "changed-by-open");
}
[[maybe_unused]] static char szTestLiteral2[] = "New-race-pass";
[[maybe_unused]] static char szTestLiteral3[] = "Replacement";
[[maybe_unused]] static char szTestLiteral4[] = "Shortened-race";

#include "stars_test.h"
[[maybe_unused]] static auto szTestLiteral1 = [] {
    auto sz = std::to_array("data/humanoid.r1");
    sz[4] = chDirSep;
    return sz;
}();

#ifdef STARS_UI_SDL
import stars.win32;
#include <SDL3/SDL_clipboard.h>
#endif

static void test_RaceFile_owned_input(void) {
#ifdef STARS_UI_SDL
    APPSESSION &app = ui::app;
#else
    APPSESSION &app = host::app;
#endif
    COMPATCALLBACKCONTEXTSCOPE callbackContext(&app);
    TEST_ASSERT(FStarsTestInit(app));
    RECORDIO io = RecordIO();
    io.pfnStreamOpen = OpenRaceInputAndMutate;
    RECORDIOSCOPE recordScope(io);
    for (int i = 0; i < 2; ++i) {
        char *szFile = i == 0 ? app.state.szWork : app.state.szBase;
        TEST_ASSERT(CchCopyUtf8(std::span{szFile, i == 0 ? sizeof(app.state.szWork) : sizeof(app.state.szBase)},
            szTestLiteral1.data()) >= 0);
        cRaceInputOpen = 0;
        TEST_ASSERT(FWasRaceFile(app, szFile, 0));
        TEST_CHECK(cRaceInputOpen == 1 && szRaceInputOpened == szTestLiteral1.data());
        TEST_ASSERT_(std::string_view(app.state.szRaceFile) == "humanoid.r1", "race filename changed to [%s] during loading", app.state.szRaceFile);
        TEST_CHECK(app.state.hf == -1 && app.state.fFileErrSilent == 1);
        TEST_CHECK(!FStarsRecoveryActive() && !FStarsErrorPending());
    }
    const std::string szGuarded = std::string(szTestLiteral1.data()) + "!";
    TEST_ASSERT(FWasRaceFile(app, std::string_view{szGuarded.data(), szGuarded.size() - 1}, 0));
    TEST_CHECK(szRaceInputOpened == szTestLiteral1.data());
    TEST_CHECK(std::string_view(app.state.szRaceFile) == "humanoid.r1");
}

static int cRaceInputClose;
static std::string szRaceInputDiagnostic;
static void CaptureRaceInput(APPSESSION &, std::string_view psz, MdOpenFlags md) {
    TEST_CHECK(md == mdRead);
    ++cRaceInputOpen;
    szRaceInputOpened = psz;
}
static void ReadInvalidRaceInput(APPSESSION &app) {
    app.state.hdrCur = {};
    app.state.hdrCur.rt = rtEOF;
    CchCopyUtf8(std::span{app.state.szWork}, "changed-by-read");
}
static void CloseRaceInput(APPSESSION &app) {
    ++cRaceInputClose;
    StreamClose(app);
    CchCopyUtf8(std::span{app.state.szWork}, "changed-by-close");
}
static MESSAGETEXTRESULT CaptureRaceInputDiagnostic(APPSESSION &app, StringId ids, std::span<const std::int16_t> pParams) {
    TEST_CHECK(ids == idsFileDoesBelongVersionStars && pParams.empty());
    szRaceInputDiagnostic = app.state.szWork;
    return PszFormatIds(app, ids, pParams);
}
static void test_RaceFile_input_bounds(void) {
#ifdef STARS_UI_SDL
    APPSESSION &app = ui::app;
#else
    APPSESSION &app = host::app;
#endif
    COMPATCALLBACKCONTEXTSCOPE callbackContext(&app);
    TEST_ASSERT(FStarsTestInit(app));
    RECORDIO io = RecordIO();
    io.pfnStreamOpen = CaptureRaceInput;
    io.pfnReadRt = ReadInvalidRaceInput;
    io.pfnStreamClose = CloseRaceInput;
    RECORDIOSCOPE recordScope(io);
    TEXTIO text = TextIO();
    text.pfnFormat = CaptureRaceInputDiagnostic;
    TEXTIOSCOPE textScope(text);
    app.state.fFileErrSilent = 0;
    CchCopyUtf8(std::span{app.state.szWork}, "preserved");
    const std::array<std::string_view, 3> rgszBad = {"", "\xff", std::string_view{"race.r1\0tail", 12}};
    cRaceInputOpen = cRaceInputClose = 0;
    for (const auto sz : rgszBad) {
        TEST_CHECK(FWasRaceFile(app, sz, 0) == 0);
        TEST_CHECK(cRaceInputOpen == 0 && cRaceInputClose == 0 && cStarsTestAlert == 0);
        TEST_CHECK(std::string_view(app.state.szWork) == "preserved" && app.state.fFileErrSilent == 0);
    }
    const std::array<std::string, 3> rgszFile = {"bad-Ω.r1", std::string(358, 'a') + "Ω.r1", std::string(1024, 'b') + ".r1"};
    for (const auto &sz : rgszFile) {
        const auto vplrSav = app.state.vplr;
        cRaceInputOpen = cRaceInputClose = 0;
        TEST_CHECK(FWasRaceFile(app, sz, 0) == -1);
        TEST_CHECK(cRaceInputOpen == 1 && cRaceInputClose == 1 && szRaceInputOpened == sz);
        TEST_CHECK(szRaceInputDiagnostic == sz.substr(0, CchUtf8Prefix(sz, sizeof(app.state.szWork) - 1)));
        TEST_CHECK(FUtf8Valid(szRaceInputDiagnostic));
        TEST_CHECK(std::memcmp(&app.state.vplr, &vplrSav, sizeof(vplrSav)) == 0);
        TEST_CHECK(app.state.hf == -1 && app.state.fFileErrSilent == 0);
        TEST_CHECK(!FStarsRecoveryActive() && !FStarsErrorPending());
    }
}

static int16_t FWriteLegacyRaceFixture(APPSESSION &app, char *szFile, int16_t verMinor, const char *szName, const char *szNames,
                                       int16_t fPlural, int16_t fCompressed, int32_t lSalt) {
    RTBOF rtbof = {};
    std::byte rgbBof[cbWireBof];
    PLAYER plr;
    uint8_t rgb[cbWirePlayer + 80];
    uint8_t *pb;
    int16_t cOut;
    int16_t i;
    uint16_t icksum;

    plr = app.state.vplr;
    plr.det = detAll;
    plr.lSalt = lSalt;
    memset(plr.szName, 0, sizeof(plr.szName));
    memset(plr.szNames, 0, sizeof(plr.szNames));
    strcpy(plr.szName, szName);
    if (fPlural) strcpy(plr.szNames, szNames);
    icksum = IRaceChecksum(&plr);

    if (!FEncodePlayer(plr, std::as_writable_bytes(std::span(rgb)).first(cbWirePlayer))) return 0;
    pb = rgb + cbWirePlayerPrefix;
    for (i = 15; i >= 0 && plr.rgmdRelation[i] == 0; i--) {
    }
    *pb++ = (uint8_t)(i + 1);
    memmove(pb, plr.rgmdRelation, i + 1);
    pb += i + 1;
    cOut = 31;
    const auto cbPacked1 = fCompressed ? FCompressUserString(app, (char *)szName, std::as_writable_bytes(std::span((char *)pb + 1, static_cast<std::size_t>(cOut)))) : std::nullopt;
    if (cbPacked1) cOut = static_cast<std::int16_t>(*cbPacked1);
    if (fCompressed && cbPacked1) {
        *pb = (uint8_t)cOut;
        pb += cOut + 1;
    } else {
        *pb++ = 0;
        strcpy((char *)pb, szName);
        pb += strlen(szName) + 1;
    }
    if (fPlural) {
        cOut = 31;
        const auto cbPacked2 = fCompressed ? FCompressUserString(app, (char *)szNames, std::as_writable_bytes(std::span((char *)pb + 1, static_cast<std::size_t>(cOut)))) : std::nullopt;
        if (cbPacked2) cOut = static_cast<std::int16_t>(*cbPacked2);
        if (fCompressed && cbPacked2) {
            *pb = (uint8_t)cOut;
            pb += cOut + 1;
        } else {
            *pb++ = 0;
            strcpy((char *)pb, szNames);
            pb += strlen(szNames) + 1;
        }
    }

    strncpy(rtbof.rgid, "J3J3", sizeof(rtbof.rgid));
    rtbof.verMajor = 2;
    rtbof.verMinor = verMinor;
    rtbof.dt = dtRace;
    StreamOpen(app, szFile, mdCreate);
    FEncodeBof(rtbof, rgbBof);
    WriteRt(app, rtBOF, std::as_bytes(std::span{rgbBof}).first(static_cast<std::size_t>(cbWireBof)));
    WriteRt(app, rtPlr, std::as_bytes(std::span{rgb}).first(static_cast<std::size_t>(pb - rgb)));
    WriteRtEof(app, icksum);
    StreamClose(app);
    return 1;
}

static size_t CbReadFixture(const char *szFile, uint8_t *rgb, size_t cbMax) {
    FILE *pf;
    size_t cb;
    pf = fopen(szFile, "rb");
    if (!pf) return 0;
    cb = fread(rgb, 1, cbMax, pf);
    if (!feof(pf)) cb = 0;
    fclose(pf);
    return cb;
}

static void test_FWasRaceFile_imports_unprotected_legacy_designs(void) {
#ifdef STARS_UI_SDL
    APPSESSION &app = ui::app;
#else
    APPSESSION &app = host::app;
#endif
    COMPATCALLBACKCONTEXTSCOPE callbackContext(&app);

    char szDir[cbTestPath], szFile[cbTestPath + 64], szSaved[cbTestPath + 64], szNewGameRace[cbTestPath + 64], szDef[cbTestPath + 64];
    uint8_t rgbBefore[512], rgbAfter[512];
    size_t cbBefore;
    PLAYER plrExpected;
    FILE *pf;
    uint16_t icksum;
    int i;

    TEST_ASSERT(FStarsTestInit(app));
    TEST_ASSERT(FStarsTestDir("legacy_race_import", szDir, sizeof(szDir)));
    TEST_ASSERT(FWasRaceFile(app, szTestLiteral1.data(), 0));
    plrExpected = app.state.vplr;
    snprintf(szFile, sizeof(szFile), "%s%srace249.r1", szDir, szDirSep);
    TEST_ASSERT(FWriteLegacyRaceFixture(app, szFile, 49, "R\xe9", "", 0, 0, 0));
    cbBefore = CbReadFixture(szFile, rgbBefore, sizeof(rgbBefore));
    TEST_ASSERT(cbBefore > 0);
    TEST_CHECK(FWasRaceFile(app, szFile, 0) == 1);
    TEST_CHECK(strcmp(app.state.vplr.szName, "R\xc3\xa9") == 0);
    TEST_CHECK(strcmp(app.state.vplr.szNames, "R\xc3\xa9s") == 0);
    TEST_CHECK(memcmp(app.state.vplr.rgAttr, plrExpected.rgAttr, sizeof(app.state.vplr.rgAttr)) == 0);
    TEST_CHECK(app.state.vplr.grbitAttr == plrExpected.grbitAttr && app.state.vplr.pctIdealGrowth == plrExpected.pctIdealGrowth);
    TEST_CHECK(CbReadFixture(szFile, rgbAfter, sizeof(rgbAfter)) == cbBefore && memcmp(rgbBefore, rgbAfter, cbBefore) == 0);

    snprintf(szFile, sizeof(szFile), "%s%srace254.r1", szDir, szDirSep);
    TEST_ASSERT(FWriteLegacyRaceFixture(app, szFile, 54, "R\xe9", "", 0, 1, 0));
    TEST_CHECK(FWasRaceFile(app, szFile, 0) == 1);
    TEST_CHECK(strcmp(app.state.vplr.szName, "R\xc3\xa9") == 0 && strcmp(app.state.vplr.szNames, "R\xc3\xa9s") == 0);

    snprintf(szFile, sizeof(szFile), "%s%srace255.r1", szDir, szDirSep);
    TEST_ASSERT(FWriteLegacyRaceFixture(app, szFile, 55, "R\xe9", "R\xe9s", 1, 1, 0));
    TEST_CHECK(FWasRaceFile(app, szFile, 0) == 1);
    TEST_CHECK(strcmp(app.state.vplr.szName, "R\xc3\xa9") == 0 && strcmp(app.state.vplr.szNames, "R\xc3\xa9s") == 0);

    snprintf(szFile, sizeof(szFile), "%s%srace284.r1", szDir, szDirSep);
    strcpy(szNewGameRace, szFile);
    TEST_ASSERT(FWriteLegacyRaceFixture(app, szFile, 84, "R\xe9", "R\xe9s", 1, 0, 0));
    TEST_CHECK(FWasRaceFile(app, szFile, 0) == 1);
    TEST_CHECK(strcmp(app.state.vplr.szName, "R\xc3\xa9") == 0 && strcmp(app.state.vplr.szNames, "R\xc3\xa9s") == 0);

    snprintf(szSaved, sizeof(szSaved), "%s%ssaved.r1", szDir, szDirSep);
    TEST_ASSERT(FCreateFile(app, dtRace, iplrNone, szSaved));
    WriteRtPlr(app, &app.state.vplr);
    icksum = IRaceChecksum(&app.state.vplr);
    WriteRtEof(app, icksum);
    StreamClose(app);
    TEST_CHECK(FWasRaceFile(app, szSaved, 0) == 1);
    TEST_CHECK(strcmp(app.state.vplr.szName, "R\xc3\xa9") == 0 && strcmp(app.state.vplr.szNames, "R\xc3\xa9s") == 0);

    snprintf(szDef, sizeof(szDef), "%s%slegacy.def", szDir, szDirSep);
    pf = fopen(szDef, "wb"); TEST_ASSERT(pf);
    fprintf(pf, "Legacy Race\r\n0 0 1 12345\r\n0 0 0 0 0 0 0\r\n1\r\n%s\r\n1 60\r\n1 26 4\r\n", szNewGameRace);
    for (i = 0; i < 8; i++) fprintf(pf, "0\r\n");
    fprintf(pf, "%s%slegacy.xy\r\n", szDir, szDirSep);
    fclose(pf);
    TEST_CHECK(GenNewGameFromFile(app, szDef));
    TEST_CHECK(strcmp(app.state.rgplr[0].szName, "R\xc3\xa9") == 0);
    TEST_CHECK(strcmp(app.state.rgplr[0].szNames, "R\xc3\xa9s") == 0);

    snprintf(szFile, sizeof(szFile), "%s%sexpand.r1", szDir, szDirSep);
    {
        char szLongName[21];
        memset(szLongName, (char)0xe9, 20);
        szLongName[20] = 0;
        TEST_ASSERT(FWriteLegacyRaceFixture(app, szFile, 84, szLongName, "Expanded", 1, 0, 0));
    }
    pf = fopen(szDef, "wb"); TEST_ASSERT(pf);
    fprintf(pf, "Legacy Race\r\n0 0 1 12345\r\n0 0 0 0 0 0 0\r\n1\r\n%s\r\n1 60\r\n1 26 4\r\n", szFile);
    for (i = 0; i < 8; i++) fprintf(pf, "0\r\n");
    fprintf(pf, "%s%slegacy.xy\r\n", szDir, szDirSep);
    fclose(pf);
    iStarsTestAlertResponse = win32::IDNO;
    TEST_CHECK(!GenNewGameFromFile(app, szDef));

    TEST_ASSERT(FWriteLegacyRaceFixture(app, szFile, 84, "Protected", "Protecteds", 1, 0, 1234));
    pf = fopen(szDef, "wb"); TEST_ASSERT(pf);
    fprintf(pf, "Legacy Race\r\n0 0 1 12345\r\n0 0 0 0 0 0 0\r\n1\r\n%s\r\n1 60\r\n1 26 4\r\n", szFile);
    for (i = 0; i < 8; i++) fprintf(pf, "0\r\n");
    fprintf(pf, "%s%slegacy.xy\r\n", szDir, szDirSep);
    fclose(pf);
    iStarsTestAlertResponse = 0;
    fStarsTestAcceptLegacyRacePassword = 1;
    strcpy(szStarsTestLegacyRacePassword, "New-race-pass");
    TEST_CHECK(GenNewGameFromFile(app, szDef));
    TEST_CHECK(app.state.rgplr[0].lSalt == LSaltFromSz(szTestLiteral2));
    TEST_CHECK(app.state.rgplr[0].lSalt != 1234);
    fStarsTestAcceptLegacyRacePassword = 0;
    TEST_CHECK(!GenNewGameFromFile(app, szDef));
    TEST_CHECK(cStarsTestLegacyRacePasswordPrompt == 2);
}

static void test_FWasRaceFile_legacy_replaces_protected_password_and_confirms_shortening(void) {
#ifdef STARS_UI_SDL
    APPSESSION &app = ui::app;
#else
    APPSESSION &app = host::app;
#endif
    COMPATCALLBACKCONTEXTSCOPE callbackContext(&app);

    char szDir[cbTestPath], szFile[cbTestPath + 64], szSaved[cbTestPath + 64];
    char szName[32], szNames[32];
    uint8_t rgbBefore[512], rgbAfter[512];
    size_t cbBefore;
    FILE *pf;
    int ch;
    HDR hdr;
    uint16_t icksum;
    int i;

    TEST_ASSERT(FStarsTestInit(app));
    TEST_ASSERT(FStarsTestDir("legacy_race_decisions", szDir, sizeof(szDir)));
    TEST_ASSERT(FWasRaceFile(app, szTestLiteral1.data(), 0));
    app.state.fFileErrSilent = 0;
    snprintf(szFile, sizeof(szFile), "%s%sprotected.r1", szDir, szDirSep);
    TEST_ASSERT(FWriteLegacyRaceFixture(app, szFile, 84, "Protected", "Protecteds", 1, 0, 1234));
    cbBefore = CbReadFixture(szFile, rgbBefore, sizeof(rgbBefore));
    TEST_ASSERT(cbBefore > 0);
    app.state.fFileErrSilent = 1;
    TEST_CHECK(FWasRaceFile(app, szFile, 0) == -1);
    TEST_CHECK(cStarsTestLegacyRacePasswordPrompt == 1);
    fStarsTestAcceptLegacyRacePassword = 1;
    strcpy(szStarsTestLegacyRacePassword, "Replacement");
    TEST_CHECK(FWasRaceFile(app, szFile, 0) == 1);
    TEST_CHECK(app.state.vplr.lSalt == LSaltFromSz(szTestLiteral3) && app.state.vplr.lSalt != 1234);
    TEST_CHECK(strcmp(app.state.szRacePass, "Replacement") == 0);
    TEST_CHECK(CbReadFixture(szFile, rgbAfter, sizeof(rgbAfter)) == cbBefore);
    TEST_CHECK(memcmp(rgbBefore, rgbAfter, cbBefore) == 0);
    snprintf(szSaved, sizeof(szSaved), "%s%sreplaced.r1", szDir, szDirSep);
    TEST_ASSERT(FCreateFile(app, dtRace, iplrNone, szSaved));
    WriteRtPlr(app, &app.state.vplr);
    icksum = IRaceChecksum(&app.state.vplr);
    WriteRtEof(app, icksum);
    StreamClose(app);
    strcpy(app.state.vszDefPass, "Replacement");
    TEST_CHECK(FWasRaceFile(app, szSaved, 1) == 1);
    TEST_CHECK(app.state.vplr.lSalt == LSaltFromSz(szTestLiteral3));
    app.state.vszDefPass[0] = 0;

    snprintf(szFile, sizeof(szFile), "%s%sbadsum.r1", szDir, szDirSep);
    TEST_ASSERT(FWriteLegacyRaceFixture(app, szFile, 84, "BadSum", "BadSums", 1, 0, 1234));
    pf = fopen(szFile, "r+b"); TEST_ASSERT(pf);
    TEST_ASSERT(fseek(pf, -1, SEEK_END) == 0);
    ch = fgetc(pf); TEST_ASSERT(ch != EOF);
    TEST_ASSERT(fseek(pf, -1, SEEK_END) == 0);
    TEST_ASSERT(fputc(ch ^ 1, pf) != EOF);
    fclose(pf);
    cStarsTestLegacyRacePasswordPrompt = 0;
    TEST_CHECK(FWasRaceFile(app, szFile, 0) == 0);
    TEST_CHECK(cStarsTestLegacyRacePasswordPrompt == 0);

    snprintf(szFile, sizeof(szFile), "%s%struncated.r1", szDir, szDirSep);
    TEST_ASSERT(FWriteLegacyRaceFixture(app, szFile, 84, "Truncated", "Truncateds", 1, 1, 0));
    pf = fopen(szFile, "r+b"); TEST_ASSERT(pf);
    memset(&hdr, 0, sizeof(hdr));
    hdr.cb = 3;
    hdr.rt = rtEOF;
    TEST_ASSERT(fseek(pf, -4, SEEK_END) == 0);
    TEST_ASSERT(fwrite(&hdr, sizeof(hdr), 1, pf) == 1);
    fclose(pf);
    TEST_CHECK(FWasRaceFile(app, szFile, 0) == 0);

    for (i = 0; i < 20; i++) szName[i] = (char)0xe9;
    szName[20] = 0;
    for (i = 0; i < 21; i++) szNames[i] = (char)0xe9;
    szNames[21] = 0;
    snprintf(szFile, sizeof(szFile), "%s%sexpand.r1", szDir, szDirSep);
    TEST_ASSERT(FWriteLegacyRaceFixture(app, szFile, 84, szName, szNames, 1, 0, 0));
    iStarsTestAlertResponse = win32::IDYES;
    TEST_CHECK(FWasRaceFile(app, szFile, 0) == 1);
    TEST_CHECK(strlen(app.state.vplr.szName) <= 31 && strlen(app.state.vplr.szNames) <= 31);
    TEST_CHECK(FUtf8Valid(app.state.vplr.szName) && FUtf8Valid(app.state.vplr.szNames));
    TEST_CHECK(strlen(app.state.vplr.szName) == 30 && strlen(app.state.vplr.szNames) == 30);
    TEST_CHECK(strstr(szStarsTestAlert, "Singular:") != NULL);

    // When both decisions are needed, accept the shortened names before
    // accepting the password; cancelling the names stops before that prompt.
    TEST_ASSERT(FWriteLegacyRaceFixture(app, szFile, 84, szName, szNames, 1, 0, 1234));
    iStarsTestAlertResponse = win32::IDYES;
    fStarsTestAcceptLegacyRacePassword = 1;
    strcpy(szStarsTestLegacyRacePassword, "Shortened-race");
    cStarsTestLegacyRacePasswordPrompt = 0;
    TEST_CHECK(FWasRaceFile(app, szFile, 0) == 1);
    TEST_CHECK(cStarsTestLegacyRacePasswordPrompt == 1);
    TEST_CHECK(app.state.vplr.lSalt == LSaltFromSz(szTestLiteral4));

    TEST_ASSERT(FWriteLegacyRaceFixture(app, szFile, 84, szName, szNames, 1, 0, 1234));
    iStarsTestAlertResponse = win32::IDNO;
    cStarsTestLegacyRacePasswordPrompt = 0;
    fStarsTestAcceptLegacyRacePassword = 0;
    TEST_CHECK(FWasRaceFile(app, szFile, 0) == -1);
    TEST_CHECK(cStarsTestLegacyRacePasswordPrompt == 0);

    iStarsTestAlertResponse = win32::IDNO;
    fStarsTestAcceptLegacyRacePassword = 0;
    TEST_CHECK(FWasRaceFile(app, szFile, 0) == -1);
}

static void test_LInnateRaceHabitability_double_rounding(void) {
#ifdef STARS_UI_SDL
    APPSESSION &app = ui::app;
#else
    APPSESSION &app = host::app;
#endif
    COMPATCALLBACKCONTEXTSCOPE callbackContext(&app);

    PLAYER plr = {};
    int8_t rgAttr[16] = {10, 10, 10, 10, 10, 5, 10, 0, 1, 1, 1, 1, 1, 1, 9, 0};
    int8_t rgLo[3] = {31, 61, 9};
    int8_t rgHi[3] = {71, 97, 73};
    int i;

    TEST_ASSERT(FStarsTestInit(app));
    memcpy(plr.rgAttr, rgAttr, sizeof(rgAttr));
    plr.pctIdealGrowth = 10;
    for (i = 0; i < 3; i++) {
        plr.rgEnvVarMin[i] = rgLo[i];
        plr.rgEnvVarMax[i] = rgHi[i];
        plr.rgEnvVar[i] = (rgLo[i] + rgHi[i]) / 2;
    }
    // Extended intermediates returned 1470286; binary64 crosses this boundary.
    TEST_CHECK(LInnateRaceHabitability(app, &plr) == 1470287);
    TEST_CHECK(CAdvantagePoints(app, &plr) == 541);
}

static void test_RaceGrbit_high_bit(void) {
    PLAYER plr = {};

    SetRaceGrbit(&plr, (RaceGrbit)(0), 1);
    SetRaceGrbit(&plr, (RaceGrbit)(31), 1);
    TEST_CHECK(plr.grbitAttr == std::uint32_t{0x80000001});
    TEST_CHECK(GetRaceGrbit(&plr, (RaceGrbit)(31)));
    SetRaceGrbit(&plr, (RaceGrbit)(31), 0);
    TEST_CHECK(plr.grbitAttr == 1);
    TEST_CHECK(!GetRaceGrbit(&plr, (RaceGrbit)(31)));
    TEST_CHECK(GetRaceGrbit(&plr, (RaceGrbit)(0)));
}

// Race file corruption: the race wizard reads a name into a buffer that still
// holds a longer one, and IRaceChecksum included the stale bytes after the
// terminator. They aren't saved, so the file failed its checksum on load.
static void test_IRaceChecksum_ignores_stale_name_bytes(void) {
#ifdef STARS_UI_SDL
    APPSESSION &app = ui::app;
#else
    APPSESSION &app = host::app;
#endif
    COMPATCALLBACKCONTEXTSCOPE callbackContext(&app);

    char     szDir[cbTestPath];
    char     szFile[cbTestPath + 64];
    PLAYER   plr;
    uint16_t icksum;

    TEST_ASSERT(FStarsTestInit(app));
    TEST_ASSERT(FStarsTestDir("IRaceChecksum_stale_name", szDir, sizeof(szDir)));
    TEST_ASSERT(FWasRaceFile(app, szTestLiteral1.data(), 0));
    plr = app.state.vplr;
    strcpy(plr.szName, "Longname");
    strcpy(plr.szNames, "Longnames");
    // A shorter name typed over them, as GetDlgItemText leaves the buffers.
    strcpy(plr.szName, "Bo");
    strcpy(plr.szNames, "Bos");

    // Save as FSaveRace does.
    snprintf(szFile, sizeof(szFile), "%s%sshort.r1", szDir, szDirSep);
    TEST_ASSERT(FCreateFile(app, dtRace, iplrNone, szFile));
    WriteRtPlr(app, &plr);
    icksum = IRaceChecksum(&plr);
    WriteRtEof(app, icksum);
    StreamClose(app);

    TEST_CHECK(FWasRaceFile(app, szFile, 0));
    TEST_CHECK(strcmp(app.state.vplr.szNames, "Bos") == 0);
}

// ReadRtPlr took the relation count and uncompressed name lengths from the
// record, so a corrupt one overran rgmdRelation into szName and the names
// into the rest of the PLAYER.
static void test_ReadRtPlr_bounds_record_lengths(void) {
#ifdef STARS_UI_SDL
    APPSESSION &app = ui::app;
#else
    APPSESSION &app = host::app;
#endif
    COMPATCALLBACKCONTEXTSCOPE callbackContext(&app);

    struct {
        PLAYER plr;
        char   rgchGuard[64];
    } buf;
    uint8_t rgb[300];
    char    szLong[33];
    int16_t iOff;
    int16_t cOut;
    int     i;

    // 40 relations, an uncompressed "Bob" and a 60-character plural name.
    memset(rgb, 0, sizeof(rgb));
    rgb[6] = detAll;
    iOff = cbWirePlayerPrefix;
    rgb[iOff++] = 40;
    memset(&rgb[iOff], 1, 40);
    iOff += 40;
    iOff++;
    strcpy((char *)&rgb[iOff], "Bob");
    iOff += 4;
    memset(&rgb[iOff + 1], 'N', 60);
    app.state.wVersFile = 0;
    app.state.wVersFile = (app.state.wVersFile & 31) | (85u << 5) | (2u << 12);

    memset(&buf, 0x55, sizeof(buf));
    ReadRtPlr(app, &buf.plr, std::span(rgb));
    for (i = 0; i < 16; i++)
        TEST_CHECK(buf.plr.rgmdRelation[i] == 1);
    TEST_CHECK(strcmp(buf.plr.szName, "Bob") == 0);
    for (i = 4; i < (int)sizeof(buf.plr.szName); i++)
        TEST_CHECK(buf.plr.szName[i] == 0);
    TEST_CHECK(buf.plr.szNames[0] == 0);
    TEST_CHECK(app.state.idsFileError == idsGameFileAppearsCorruptUnableLoadFile);
    for (i = 0; i < (int)sizeof(buf.rgchGuard); i++)
        TEST_CHECK(buf.rgchGuard[i] == 0x55);

    // A compressed plural name of 32 characters, one more than a save holds.
    memset(szLong, 'a', 32);
    szLong[32] = 0;
    cOut = 64;
    const auto cbPacked3 = FCompressUserString(app, szLong, std::as_writable_bytes(std::span((char *)&rgb[iOff + 1], static_cast<std::size_t>(cOut))));
    if (cbPacked3) cOut = static_cast<std::int16_t>(*cbPacked3);
    TEST_ASSERT(cbPacked3);
    rgb[iOff] = (uint8_t)cOut;
    memset(&buf, 0x55, sizeof(buf));
    ReadRtPlr(app, &buf.plr, std::span(rgb));
    TEST_CHECK(buf.plr.szNames[0] == 0);
    for (i = 0; i < (int)sizeof(buf.rgchGuard); i++)
        TEST_CHECK(buf.rgchGuard[i] == 0x55);
}

#ifdef STARS_UI_SDL
static INT_PTR idLegacyPasswordDialog;
static const char *pszLegacyPasswordDialog;
static INT_PTR LegacyPasswordDialog(HINSTANCE hinst, LPCSTR pszTemplate, HWND hwndParent, DLGPROC lpfn, LPARAM lParam) {
    HWND hwnd;

    if (idLegacyPasswordDialog < 0) return idLegacyPasswordDialog;
    hwnd = ui::CreateDialog(hinst, pszTemplate, hwndParent, lpfn, lParam);
    TEST_CHECK(hwnd != nullptr);
    if (!hwnd) return -1;
    if (idLegacyPasswordDialog > 0) {
        TEST_CHECK(ui::SetWindowText(win32::GetDlgItem(hwnd, IDC_EDIT1), pszLegacyPasswordDialog));
        TEST_CHECK(ui::SetWindowText(win32::GetDlgItem(hwnd, IDC_PASSWORD_CONFIRM), pszLegacyPasswordDialog));
    }
    ui::SendMessage(hwnd, win32::WM_COMMAND, win32::MAKEWPARAM(idLegacyPasswordDialog > 0 ? IDOK : IDCANCEL, win32::BN_CLICKED), 0);
    ui::DestroyWindow(hwnd);
    return idLegacyPasswordDialog;
}

static void test_LegacyPassword_owned_result(void) {
    APPSESSION &app = ui::app;
    COMPATCALLBACKCONTEXTSCOPE callbackContext(&app);
    TEST_ASSERT(FStarsTestInit(app));
    CONTROLIO control;
    control.pfnDialogBox = LegacyPasswordDialog;
    CONTROLIOSCOPE controlScope(control);
    idLegacyPasswordDialog = 1;
    pszLegacyPasswordDialog = "1234567890123\xc3\xa9";
    const auto szFirst = FPromptLegacyRacePassword(app);
    TEST_ASSERT(szFirst);
    TEST_CHECK(std::string_view(szFirst->data()) == pszLegacyPasswordDialog);
    TEST_CHECK(szFirst->back() == 0);
    idLegacyPasswordDialog = 0;
    TEST_CHECK(!FPromptLegacyRacePassword(app));
    idLegacyPasswordDialog = -1;
    TEST_CHECK(!FPromptLegacyRacePassword(app));
    idLegacyPasswordDialog = 1;
    pszLegacyPasswordDialog = "new-\xc3\xa9";
    const auto szSecond = FPromptLegacyRacePassword(app);
    TEST_ASSERT(szSecond);
    TEST_CHECK(std::string_view(szSecond->data()) == pszLegacyPasswordDialog);
    TEST_CHECK(std::string_view(szFirst->data()) == "1234567890123\xc3\xa9");
}

static void test_NewPasswordDlg_utf8_limit(void) {
#ifdef STARS_UI_SDL
    APPSESSION &app = ui::app;
#else
    APPSESSION &app = host::app;
#endif
    COMPATCALLBACKCONTEXTSCOPE callbackContext(&app);

    HWND hwnd;
    HWND hwndEdit;
    HWND hwndOrdinary;
    char szPass[20];
    std::array<char, 16> szReplacement{};
    const char *pszTooLong = "1234567890123456";
    const char *pszUnicodeTooLong = "\xf0\x9f\x98\x80\xf0\x9f\x98\x80\xf0\x9f\x98\x80\xf0\x9f\x98\x80";
    const char *pszExact = "1234567890123\xc3\xa9";
    int16_t idPlayerSave;
    int16_t fLogOffSave;

    TEST_ASSERT(FStarsTestInit(app));
    idPlayerSave = app.state.idPlayer;
    fLogOffSave = app.state.fLogOff;
    app.state.idPlayer = 0;
    app.state.fLogOff = 1;
    hwnd = ui::CreateDialog(app.lpui->hInst, win32::MAKEINTRESOURCE(IDD_NEW_PASSWORD), NULL, NewPasswordDlg, 0);
    TEST_ASSERT(hwnd != NULL);
    hwndEdit = win32::GetDlgItem(hwnd, IDC_EDIT1);
    TEST_ASSERT(hwndEdit != NULL);
    TEST_ASSERT(SDL_SetClipboardText(pszTooLong));
    ui::SendMessage(hwndEdit, win32::WM_PASTE, 0, 0);
    TEST_CHECK(win32::GetWindowTextA(hwndEdit, szPass, sizeof(szPass)) == 0);
    TEST_CHECK(StarsCompatTextInputRejected(hwndEdit));
    szPass[0] = 'x';
    TEST_CHECK(!CchGetUtf8WindowText(hwndEdit, std::span{szPass}));
    TEST_CHECK(szPass[0] == 0);
    ui::SendMessage(hwndEdit, win32::WM_CHAR, '\b', 0);
    ui::SendMessage(hwndEdit, win32::WM_KEYDOWN, win32::VK_DELETE, 0);
    TEST_CHECK(StarsCompatTextInputRejected(hwndEdit));
    cStarsTestAlert = 0;
    ui::SendMessage(hwnd, win32::WM_COMMAND, win32::MAKEWPARAM(IDOK, win32::BN_CLICKED), (LPARAM)win32::GetDlgItem(hwnd, IDOK));
    TEST_CHECK(cStarsTestAlert == 1);
    TEST_CHECK(strstr(szStarsTestAlert, "enter it again") != NULL);
    TEST_CHECK(win32::IsWindow(hwnd));

    TEST_ASSERT(SDL_SetClipboardText(pszExact));
    ui::SendMessage(hwndEdit, win32::WM_PASTE, 0, 0);
    TEST_CHECK(win32::GetWindowTextA(hwndEdit, szPass, sizeof(szPass)) == 15);
    TEST_CHECK(FUtf8Valid(szPass));
    TEST_CHECK(!StarsCompatTextInputRejected(hwndEdit));

    hwndEdit = win32::GetDlgItem(hwnd, IDC_PASSWORD_CONFIRM);
    TEST_ASSERT(hwndEdit != NULL);
    TEST_ASSERT(SDL_SetClipboardText(pszUnicodeTooLong));
    ui::SendMessage(hwndEdit, win32::WM_PASTE, 0, 0);
    TEST_CHECK(win32::GetWindowTextA(hwndEdit, szPass, sizeof(szPass)) == 0);
    TEST_CHECK(StarsCompatTextInputRejected(hwndEdit));
    ui::SendMessage(hwndEdit, win32::WM_CHAR, '\b', 0);
    ui::SendMessage(hwndEdit, win32::WM_KEYDOWN, win32::VK_DELETE, 0);
    TEST_CHECK(StarsCompatTextInputRejected(hwndEdit));
    ui::SendMessage(hwnd, win32::WM_COMMAND, win32::MAKEWPARAM(IDOK, win32::BN_CLICKED), (LPARAM)win32::GetDlgItem(hwnd, IDOK));
    TEST_CHECK(cStarsTestAlert == 2);
    TEST_CHECK(strstr(szStarsTestAlert, "enter it again") != NULL);
    TEST_CHECK(win32::IsWindow(hwnd));

    TEST_ASSERT(SDL_SetClipboardText(pszExact));
    ui::SendMessage(hwndEdit, win32::WM_PASTE, 0, 0);
    TEST_CHECK(win32::GetWindowTextA(hwndEdit, szPass, sizeof(szPass)) == 15);
    TEST_CHECK(FUtf8Valid(szPass));
    TEST_CHECK(!StarsCompatTextInputRejected(hwndEdit));

    TEST_ASSERT(ui::SetWindowText(hwndEdit, "different"));
    ui::SendMessage(hwnd, win32::WM_COMMAND, win32::MAKEWPARAM(IDOK, win32::BN_CLICKED), (LPARAM)win32::GetDlgItem(hwnd, IDOK));
    TEST_CHECK(cStarsTestAlert == 3);
    TEST_CHECK(strstr(szStarsTestAlert, "not the same") != NULL);
    TEST_CHECK(win32::IsWindow(hwnd));
    TEST_ASSERT(ui::SetWindowText(hwndEdit, pszExact));
    ui::SendMessage(hwnd, win32::WM_COMMAND, win32::MAKEWPARAM(IDOK, win32::BN_CLICKED), (LPARAM)win32::GetDlgItem(hwnd, IDOK));
    TEST_CHECK(cStarsTestAlert == 3);
    TEST_CHECK(win32::IsWindow(hwnd));
    hwndOrdinary = ui::CreateWindowEx(0, "EDIT", "", win32::WS_CHILD, 0, 0, 100, 24, hwnd, NULL, app.lpui->hInst, NULL);
    TEST_ASSERT(hwndOrdinary != NULL);
    ui::SendMessage(hwndOrdinary, win32::EM_LIMITTEXT, 15, 0);
    TEST_ASSERT(SDL_SetClipboardText(pszTooLong));
    ui::SendMessage(hwndOrdinary, win32::WM_PASTE, 0, 0);
    TEST_CHECK(win32::GetWindowTextA(hwndOrdinary, szPass, sizeof(szPass)) == 15);
    TEST_CHECK(!StarsCompatTextInputRejected(hwndOrdinary));
    hwndEdit = ui::CreateDialog(app.lpui->hInst, win32::MAKEINTRESOURCE(IDD_NEW_PASSWORD), NULL, NewPasswordDlg,
                                  reinterpret_cast<LPARAM>(&szReplacement));
    TEST_ASSERT(hwndEdit != NULL);
    TEST_ASSERT(ui::SetWindowText(win32::GetDlgItem(hwndEdit, IDC_EDIT1), pszExact));
    TEST_ASSERT(ui::SetWindowText(win32::GetDlgItem(hwndEdit, IDC_PASSWORD_CONFIRM), pszExact));
    ui::SendMessage(hwndEdit, win32::WM_COMMAND, win32::MAKEWPARAM(IDOK, win32::BN_CLICKED), (LPARAM)win32::GetDlgItem(hwndEdit, IDOK));
    TEST_CHECK(strcmp(szReplacement.data(), pszExact) == 0);
    ui::DestroyWindow(hwndEdit);
    szReplacement[0] = 0;
    hwndEdit = ui::CreateDialog(app.lpui->hInst, win32::MAKEINTRESOURCE(IDD_NEW_PASSWORD), NULL, NewPasswordDlg,
                                  reinterpret_cast<LPARAM>(&szReplacement));
    TEST_ASSERT(hwndEdit != NULL);
    cStarsTestAlert = 0;
    ui::SendMessage(hwndEdit, win32::WM_COMMAND, win32::MAKEWPARAM(IDOK, win32::BN_CLICKED), (LPARAM)win32::GetDlgItem(hwndEdit, IDOK));
    TEST_CHECK(cStarsTestAlert == 1);
    TEST_CHECK(strstr(szStarsTestAlert, "replacement password is required") != NULL);
    TEST_CHECK(win32::IsWindow(hwndEdit));
    ui::DestroyWindow(hwndEdit);
    app.state.idPlayer = idPlayerSave;
    app.state.fLogOff = fLogOffSave;
    ui::DestroyWindow(hwnd);
}

// Random race: the Random template is only the random-race bit, which
// GenerateWorld replaces with a random race. Choosing Custom on the first
// wizard page keeps the race being edited, so a race that had been Random
// kept the bit and was still replaced, however it was customized.
static void test_RaceWizardDlg1_custom_clears_random(void) {
#ifdef STARS_UI_SDL
    APPSESSION &app = ui::app;
#else
    APPSESSION &app = host::app;
#endif
    COMPATCALLBACKCONTEXTSCOPE callbackContext(&app);

    HWND hwnd;
    HWND hwndCtl;

    TEST_ASSERT(FStarsTestInit(app));
    app.state.vplr = vrgplrDef[6];
    TEST_ASSERT(GetRaceGrbit(&app.state.vplr, ibitRaceAIPlayer) != 0);
    strcpy(app.state.vplr.szName, "Randomite");
    strcpy(app.state.vplr.szNames, "Randomites");
    hwnd = ui::CreateDialog(app.lpui->hInst, win32::MAKEINTRESOURCE(IDD_RACE_WIZARD_1), NULL, RaceWizardDlg1, 0);
    TEST_ASSERT(hwnd != NULL);
    win32::CheckRadioButton(hwnd, IDC_RACE_HUMANOID, IDC_RACE_CUSTOM, IDC_RACE_CUSTOM);
    hwndCtl = win32::GetDlgItem(hwnd, IDC_RACE_CUSTOM);
    ui::SendMessage(hwnd, win32::WM_COMMAND, win32::MAKEWPARAM(IDC_RACE_CUSTOM, win32::BN_CLICKED), (LPARAM)hwndCtl);
    ui::SendMessage(hwnd, win32::WM_COMMAND, win32::MAKEWPARAM(IDC_NEXT, win32::BN_CLICKED), (LPARAM)win32::GetDlgItem(hwnd, IDC_NEXT));
    ui::DestroyWindow(hwnd);
    TEST_CHECK_(GetRaceGrbit(&app.state.vplr, ibitRaceAIPlayer) == 0, "the custom race is still random");
}

static void test_RaceWizardDlg2_paints_habitat_and_increases_growth(void) {
#ifdef STARS_UI_SDL
    APPSESSION &app = ui::app;
#else
    APPSESSION &app = host::app;
#endif
    COMPATCALLBACKCONTEXTSCOPE callbackContext(&app);

    RECT rgrc[17];
    HWND hwnd;
    HDC hdc;
    int16_t i;
    POINT16 ptGrowth;
    std::int16_t pctGrowth;

    TEST_ASSERT(FStarsTestInit(app));
    hdc = win32::GetDC(NULL);
    TEST_ASSERT(hdc != NULL);
    TEST_ASSERT(FCreateFonts(app, hdc));
    win32::ReleaseDC(NULL, hdc);
    app.state.vplr = vrgplrDef[0];
    app.lpui->vrgrcRCW = rgrc;
    app.lpui->iPanelActive = rwPageHabitability;
    app.state.fRCWReadOnly = 0;
    hwnd = ui::CreateDialog(app.lpui->hInst, win32::MAKEINTRESOURCE(IDD_RACE_WIZARD_2), NULL, RaceWizardDlg2, 0);
    TEST_ASSERT(hwnd != NULL);
    TEST_CHECK(app.lpui->crcRCW == 17);
    ui::ShowWindow(hwnd, win32::SW_SHOW);
    TEST_CHECK(ui::UpdateWindow(hwnd));
    ptGrowth = {static_cast<std::int16_t>((app.lpui->vrgrcRCW[15].left + app.lpui->vrgrcRCW[15].right) / 2),
                static_cast<std::int16_t>((app.lpui->vrgrcRCW[15].top + app.lpui->vrgrcRCW[15].bottom) / 2)};
    pctGrowth = app.state.vplr.pctIdealGrowth;
    TEST_ASSERT(win32::PostMessageA(hwnd, win32::WM_LBUTTONUP, 0, win32::MAKELPARAM(ptGrowth.x, ptGrowth.y)));
    TEST_CHECK(FTrackRaceDlg2(app, hwnd, ptGrowth, 0));
    TEST_CHECK(app.state.vplr.pctIdealGrowth == pctGrowth + 1);
    for (i = 0; i < 3; i++) {
        win32::CheckDlgButton(hwnd, IDC_IMMUNE_TO_GRAVITY + i, win32::BST_CHECKED);
        ui::SendMessage(hwnd, win32::WM_COMMAND, win32::MAKEWPARAM(IDC_IMMUNE_TO_GRAVITY + i, win32::BN_CLICKED),
                    (LPARAM)win32::GetDlgItem(hwnd, IDC_IMMUNE_TO_GRAVITY + i));
        TEST_CHECK(app.state.vplr.rgEnvVarMax[i] == envImmune);
    }
    DrawRace2(app, hwnd, NULL, -1);
    TEST_CHECK(IrcRaceDlgHitTest(app, ptGrowth) == 15);
    ptGrowth = {static_cast<std::int16_t>((rgrc[16].left + rgrc[16].right) / 2),
                static_cast<std::int16_t>((rgrc[16].top + rgrc[16].bottom) / 2)};
    TEST_CHECK(IrcRaceDlgHitTest(app, ptGrowth) == 16);
    TEST_ASSERT(win32::PostMessageA(hwnd, win32::WM_LBUTTONUP, 0, win32::MAKELPARAM(ptGrowth.x, ptGrowth.y)));
    TEST_CHECK(FTrackRaceDlg2(app, hwnd, ptGrowth, 0));
    TEST_CHECK(app.state.vplr.pctIdealGrowth == pctGrowth);
    for (i = 0; i < 3; i++) {
        win32::CheckDlgButton(hwnd, IDC_IMMUNE_TO_GRAVITY + i, win32::BST_UNCHECKED);
        ui::SendMessage(hwnd, win32::WM_COMMAND, win32::MAKEWPARAM(IDC_IMMUNE_TO_GRAVITY + i, win32::BN_CLICKED),
                    (LPARAM)win32::GetDlgItem(hwnd, IDC_IMMUNE_TO_GRAVITY + i));
        TEST_CHECK(app.state.vplr.rgEnvVarMin[i] == 20 && app.state.vplr.rgEnvVarMax[i] == 80);
    }
    win32::InvalidateRect(hwnd, NULL, 1);
    TEST_CHECK(ui::UpdateWindow(hwnd));
    ui::DestroyWindow(hwnd);
    app.lpui->vrgrcRCW = NULL;
}
#endif

static void test_IRaceChecksum_wire_image(void) {
    std::byte rgb[192];
    PLAYER plr{};
    for (int i = 0; i < 192; i++) rgb[i] = static_cast<std::byte>((i * 73 + 11) & 255);
    TEST_ASSERT(FDecodePlayer(rgb, plr));
    TEST_CHECK(IRaceChecksum(&plr) == 0x80c0);
}

// A generated design must be playable and reproducible from its seed.
static void test_random_race_designs(void) {
#ifdef STARS_UI_SDL
    APPSESSION &app = ui::app;
#else
    APPSESSION &app = host::app;
#endif
    COMPATCALLBACKCONTEXTSCOPE callbackContext(&app);
    unsigned grTraits = 0;
    bool fImmune = false, fBounded = false;
    TEST_ASSERT(FStarsTestInit(app));
    for (unsigned seed = 1; seed <= 256; ++seed) {
        PLAYER design = vrgplrDef[0];
        TEST_CASE_("seed %u", seed);
        CchCopyUtf8(std::span{design.szName}, "Test society");
        PLAYER control = design;
        Randomize(app, seed);
        CreateRandomRace(app, &design);
        Randomize(app, seed);
        CreateRandomRace(app, &control);
        TEST_CHECK(std::string_view{design.szName} == "Test society");
        TEST_CHECK(CAdvantagePoints(app, &design) >= 0);
        TEST_CHECK(design.pctIdealGrowth >= 1 && design.pctIdealGrowth <= 20);
        TEST_ASSERT(design.rgAttr[rsMajorAdv] >= 0 && design.rgAttr[rsMajorAdv] < raMax);
        grTraits |= 1u << design.rgAttr[rsMajorAdv];
        TEST_CHECK(design.pctIdealGrowth == control.pctIdealGrowth && design.grbitAttr == control.grbitAttr);
        TEST_CHECK(std::ranges::equal(design.rgAttr, control.rgAttr));
        for (int i = 0; i < 3; ++i) {
            int min = design.rgEnvVarMin[i], max = design.rgEnvVarMax[i], ideal = design.rgEnvVar[i];
            TEST_CHECK(min == control.rgEnvVarMin[i] && max == control.rgEnvVarMax[i] && ideal == control.rgEnvVar[i]);
            if (ideal == envImmune) {
                fImmune = true;
                TEST_CHECK(min == envImmune && max == envImmune);
            } else {
                fBounded = true;
                TEST_CHECK(0 <= min && min <= ideal && ideal <= max && max <= 100);
            }
        }
    }
    TEST_CHECK(grTraits == (1u << raMax) - 1 && fImmune && fBounded);
}

// The small galaxy distinguishes a normal homeworld start from the second
// colonies granted to Packet Physics and Interstellar Traveler.
static void CheckPrimaryTraitStartingWorlds(bool fTiny) {
#ifdef STARS_UI_SDL
    APPSESSION &app = ui::app;
#else
    APPSESSION &app = host::app;
#endif
    COMPATCALLBACKCONTEXTSCOPE callbackContext(&app);
    constexpr std::int8_t rgTech[raMax][6] = {
        {0,0,0,0,0,0}, {0,0,0,0,5,0}, {1,6,1,0,0,0}, {1,1,1,2,0,6}, {0,0,0,0,0,0},
        {0,0,2,0,0,2}, {4,0,0,0,0,0}, {0,0,5,5,0,0}, {1,0,0,0,0,0}, {3,3,3,3,3,3}};
    char szDir[cbTestPath], szPath[cbTestPath + 48], szDef[cbTestPath + 48];
    std::array<int16_t, raMax> rgidHome{};
    TEST_ASSERT(FStarsTestInit(app));
    TEST_ASSERT(FStarsTestDir(fTiny ? "tiny_trait_bonuses" : "all_primary_traits", szDir, sizeof(szDir)));
    TEST_ASSERT(FWasRaceFile(app, szTestLiteral1.data(), 0) == 1);
    const PLAYER base = app.state.vplr;
    for (int i = 0; i < raMax; ++i) {
        app.state.vplr = base;
        app.state.vplr.rgAttr[rsMajorAdv] = static_cast<int8_t>(i);
        app.state.vplr.pctIdealGrowth = 8;
        if (fTiny) {
            app.state.vplr.grbitAttr = static_cast<RaceTraitBits>(grbitRaceTech3 | grbitRaceCheapEngines | grbitRaceIFE | grbitRaceLowStartingPop);
            app.state.vplr.rgAttr[rsUseLeftover] = static_cast<int8_t>(i % 5);
            for (int j : {0, 2, 5})
                app.state.vplr.rgAttr[rsTechBonus1 + j] = 0;
        }
        snprintf(app.state.vplr.szName, sizeof(app.state.vplr.szName), "Society %d", i);
        snprintf(app.state.vplr.szNames, sizeof(app.state.vplr.szNames), "Societies %d", i);
        TEST_ASSERT(CAdvantagePoints(app, &app.state.vplr) >= 0);
        snprintf(szPath, sizeof(szPath), "%s%strait%d.r1", szDir, szDirSep, i);
        TEST_ASSERT(FCreateFile(app, dtRace, iplrNone, szPath));
        WriteRtPlr(app, &app.state.vplr);
        WriteRtEof(app, IRaceChecksum(&app.state.vplr));
        StreamClose(app);
    }
    snprintf(szDef, sizeof(szDef), "%s%sgame.def", szDir, szDirSep);
    FILE *pf = fopen(szDef, "wb");
    TEST_ASSERT(pf);
    fprintf(pf, "Primary traits\r\n%d 3 1 3937\r\n0 0 0 0 0 1 0\r\n%d\r\n", fTiny ? 0 : 1, raMax);
    for (int i = 0; i < raMax; ++i) fprintf(pf, "%s%strait%d.r1\r\n", szDir, szDirSep, i);
    for (int i = 0; i < 8; ++i) fprintf(pf, "0\r\n");
    fprintf(pf, "%s%sgame.xy\r\n", szDir, szDirSep);
    TEST_ASSERT(fclose(pf) == 0);
    TEST_ASSERT(GenNewGameFromFile(app, szDef));
    DestroyCurGame(app);
    snprintf(app.state.szBase, sizeof(app.state.szBase), "%s%sgame", szDir, szDirSep);
    TEST_ASSERT(FStarsTestLoadHost(app));
    for (int i = 0; i < raMax; ++i) {
        TEST_CASE_("primary trait %d", i);
        const auto *lppl = LpplStarsTestHomeworld(app, i);
        TEST_ASSERT(lppl);
        rgidHome[i] = lppl->id;
        TEST_CHECK(lppl->fStarbase);
        const auto &plr = app.state.rgplr[i];
        for (int j = 0; j < 6; ++j) {
            int expected = rgTech[i][j];
            if (fTiny && (j == 0 || j == 2 || j == 5))
                expected = std::max(expected, i == raNone ? 4 : 3);
            if (fTiny && j == 2) expected += 2;
            TEST_CHECK_(plr.rgTech[j] == expected, "player %d field %d level %d, expected %d", i, j, plr.rgTech[j], expected);
        }
        if (fTiny) {
            const int cPoints = std::min<int>(50, CAdvantagePoints(app, &app.state.rgplr[i]));
            TEST_CHECK(lppl->rgwtMin[3] == 175);
            TEST_CHECK(lppl->cMines == (i == raMacintosh ? 0 : 10 + (i % 5 == 2 ? cPoints / 2 : 0)));
            TEST_CHECK(lppl->cFactories == (i == raMacintosh ? 0 : 10 + (i % 5 == 3 ? cPoints / 5 : 0)));
            TEST_CHECK(lppl->cDefenses == (i == raMacintosh ? 0 : 10 + (i % 5 == 4 ? (cPoints + 5) / 10 : 0)));
        }
        const auto cOwned = std::count_if(app.state.lpPlanets, app.state.lpPlanets + app.state.cPlanet,
                                          [i](const PLANET &p) { return p.iPlayer == i; });
        TEST_CHECK(cOwned == (!fTiny && (i == raMassAccel || i == raStargate) ? 2 : 1));
    }
    TEST_ASSERT(FStarsTestGenerate(app));
    for (int i = 0; i < raMax; ++i) {
        TEST_ASSERT(FStarsTestLoadPlayer(app, i));
        const auto *lppl = LpplStarsTestHomeworld(app, i);
        TEST_ASSERT(lppl);
        TEST_CHECK(lppl->id == rgidHome[i] && app.state.game.turn == 1 && app.state.idPlayer == i);
        TEST_CHECK(app.state.rgplr[i].rgAttr[rsMajorAdv] == i);
    }
}

static void test_primary_trait_starting_worlds(void) {
    CheckPrimaryTraitStartingWorlds(false);
}

static void test_tiny_trait_bonuses(void) {
    CheckPrimaryTraitStartingWorlds(true);
}

// These designs seed the 16-seat endurance campaign through the ordinary
// race-file reader, including the first seat which cannot use a #AI entry.
static void test_endurance_race_files(void) {
#ifdef STARS_UI_SDL
    APPSESSION &app = ui::app;
#else
    APPSESSION &app = host::app;
#endif
    struct Entry { const char *name; RaceAttribute trait; AiRace ai; };
    constexpr Entry roster[] = {
        {"Amaranth", raCheapCol, idAiRobotoid}, {"Beryl", raStealth, idAiTurinDrone},
        {"Caldera", raAttack, idAiAutomitron}, {"Dolomite", raTerra, idAiRototill},
        {"Esker", raDefend, idAiAutomitron}, {"Fjord", raMines, idAiTurinDrone},
        {"Garnet", raMassAccel, idAiCybertron}, {"Helix", raStargate, idAiRobotoid},
        {"Indigo", raMacintosh, idAiMacinti}, {"Jasper", raNone, idAiRobotoid},
        {"Kestrel", raCheapCol, idAiAutomitron}, {"Larch", raStealth, idAiTurinDrone},
        {"Mica", raAttack, idAiRobotoid}, {"Nacre", raTerra, idAiRototill},
        {"Onyx", raDefend, idAiAutomitron}, {"Pyrite", raMines, idAiRototill}
    };
    char szDir[cbTestPath], szPath[cbTestPath + 48];

    COMPATCALLBACKCONTEXTSCOPE callbackContext(&app);
    TEST_ASSERT(FStarsTestInit(app));
    TEST_ASSERT(FStarsTestDir("endurance_races", szDir, sizeof(szDir)));
    TEST_ASSERT(FWasRaceFile(app, szTestLiteral1.data(), 0) == 1);
    const PLAYER base = app.state.vplr;
    for (int i = 0; i < 16; ++i) {
        const auto &entry = roster[i];
        PLAYER plr = base;
        plr.rgAttr[rsMajorAdv] = static_cast<int8_t>(entry.trait);
        plr.pctIdealGrowth = i < 10 ? 9 : 12;
        snprintf(plr.szName, sizeof(plr.szName), "%s", entry.name);
        snprintf(plr.szNames, sizeof(plr.szNames), "%ss", entry.name);
        TEST_ASSERT(CAdvantagePoints(app, &plr) >= 0);
        plr.fAi = 1;
        plr.idAi = entry.ai;
        const int cVariants = entry.ai == idAiCybertron ? 2 : 1;
        for (int variant = 0; variant < cVariants; ++variant) {
            plr.lvlAi = variant ? lvlAiEasy : static_cast<AiLevel>(i % 4);
            if (variant)
                snprintf(szPath, sizeof(szPath), "%s%spacket-easy.r1", szDir, szDirSep);
            else
                snprintf(szPath, sizeof(szPath), "%s%srace%02d.r1", szDir, szDirSep, i + 1);
            TEST_ASSERT(FCreateFile(app, dtRace, iplrNone, szPath));
            WriteRtPlr(app, &plr);
            WriteRtEof(app, IRaceChecksum(&plr));
            StreamClose(app);
            TEST_ASSERT(FWasRaceFile(app, szPath, 0) == 1);
            const PLAYER &read = app.state.vplr;
            TEST_CHECK(read.fAi && read.idAi == entry.ai && read.lvlAi == plr.lvlAi);
            TEST_CHECK(read.rgAttr[rsMajorAdv] == entry.trait && read.pctIdealGrowth == plr.pctIdealGrowth);
            TEST_CHECK(std::string_view(read.szName) == entry.name);
        }
    }
}

TEST_LIST = {{"sixteen distinct computer race designs round-trip for the endurance campaign", test_endurance_race_files},
             {"seeded random designs are playable and repeatable", test_random_race_designs},
             {"tiny game applies purchased technology, installations and population to all ten traits", test_tiny_trait_bonuses},
             {"ten primary traits survive race creation, hosting and the returned turns", test_primary_trait_starting_worlds},
             {"race file owns its filename across shared-buffer callbacks", test_RaceFile_owned_input},
             {"race file admits whole UTF-8 paths and bounds diagnostic text", test_RaceFile_input_bounds},
             {"race checksum uses the fixed 192-byte wire image", test_IRaceChecksum_wire_image},
             {"race attribute high bit", test_RaceGrbit_high_bit},
             {"LInnateRaceHabitability binary64 rounding", test_LInnateRaceHabitability_double_rounding},
             {"FWasRaceFile imports unprotected legacy race designs", test_FWasRaceFile_imports_unprotected_legacy_designs},
             {"FWasRaceFile replaces protected legacy passwords and confirms name shortening", test_FWasRaceFile_legacy_replaces_protected_password_and_confirms_shortening},
             {"IRaceChecksum ignores stale name bytes", test_IRaceChecksum_ignores_stale_name_bytes},
             {"ReadRtPlr bounds record lengths", test_ReadRtPlr_bounds_record_lengths},
#ifdef STARS_UI_SDL
             {"legacy password prompt returns owned text or cancellation", test_LegacyPassword_owned_result},
             {"NewPasswordDlg keeps Unicode passwords within the login limit", test_NewPasswordDlg_utf8_limit},
             {"RaceWizardDlg1 Custom clears the random-race bit", test_RaceWizardDlg1_custom_clears_random},
             {"RaceWizardDlg2 paints habitat bars and increases growth", test_RaceWizardDlg2_paints_habitat_and_increases_growth},
#endif
             {NULL, NULL}};

#ifdef STARS_UI_SDL
import stars.core;
static const PLAYERCHOICEIO ioRace = [] { PLAYERCHOICEIO io; io.pfnFPromptLegacyRacePassword = FStarsTestPromptLegacyRacePassword; return io; }();
static PLAYERCHOICEIOSCOPE raceChoiceScope(ioRace);
#endif
