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
#include "acutest.h"
import stars.core;
#ifdef STARS_UI_SDL
import stars.ui;
#endif
import stars.errors;

#include "stars_test.h"
#include <utility>
#include <vector>

static std::string szDefinitionOpened;
static void CaptureDefinitionFile(APPSESSION &, std::string_view psz, MdOpenFlags) {
    szDefinitionOpened = psz;
    StarsThrowError(starsErrorFile, idsCantOpenFile);
}

static void test_DefinitionFilename_logging(void) {
#ifdef STARS_UI_SDL
    APPSESSION &app = ui::app;
#else
    APPSESSION &app = host::app;
#endif
    COMPATCALLBACKCONTEXTSCOPE callbackContext(&app);
    char szDir[cbTestPath];

    TEST_ASSERT(FStarsTestInit(app));
    TEST_ASSERT(FStarsTestDir("definition-input", szDir, sizeof(szDir)));
    std::string szFile = std::string(szDir) + chDirSep + "source-Ω.def";
    RECORDIO io = RecordIO();
    io.pfnStreamOpen = CaptureDefinitionFile;
    RECORDIOSCOPE recordScope(io);
    app.state.ini.fLogging = 1;
    for (const auto iStorage : {0, 1, 2}) {
        char *psz = szFile.data();
        if (iStorage == 1) {
            TEST_ASSERT(CchCopyUtf8(std::span{app.state.szBase}, szFile) >= 0);
            psz = app.state.szBase;
        } else if (iStorage == 2) {
            TEST_ASSERT(CchCopyUtf8(std::span{app.state.szWork}, szFile) >= 0);
            psz = app.state.szWork;
        }
        szDefinitionOpened.clear();
        TEST_CHECK(!GenNewGameFromFile(app, psz));
        TEST_ASSERT_(szDefinitionOpened == szFile, "opened %s instead of %s", szDefinitionOpened.c_str(), szFile.c_str());
        TEST_CHECK(app.state.hf == -1 && !FStarsRecoveryActive() && !FStarsErrorPending());
    }
    const std::string szGuarded = szFile + "!";
    szDefinitionOpened.clear();
    TEST_CHECK(!GenNewGameFromFile(app, std::string_view{szGuarded.data(), szFile.size()}));
    TEST_CHECK(szDefinitionOpened == szFile);
    for (const auto &szName : {std::string("source"), std::string("with.dot") + chDirSep + "source"}) {
        szFile = std::string(szDir) + chDirSep + szName;
        szDefinitionOpened.clear();
        TEST_CHECK(!GenNewGameFromFile(app, szFile));
        TEST_CHECK(szDefinitionOpened == szFile && std::string_view(app.state.szBase) == szFile);
    }
    const std::string szDirectory = std::string(szDir) + chDirSep;
    std::string szMaxBase = szDirectory + "éééééééééééééééé";
    TEST_ASSERT(szMaxBase.size() < 255);
    szMaxBase.append(255 - szMaxBase.size(), 'a');
    szDefinitionOpened.clear();
    TEST_CHECK(!GenNewGameFromFile(app, szMaxBase + ".def"));
    TEST_CHECK(szDefinitionOpened == szMaxBase + ".def" && std::string_view(app.state.szBase) == szMaxBase);
    TEST_CHECK(FFileExists((szMaxBase + ".log").c_str()));
    TEST_CHECK(RemoveNativeFile((szMaxBase + ".log").c_str()) == 0);
    std::string szLong = std::string(szDir) + chDirSep;
    for (int i = 0; i < 200; ++i) szLong += "東";
    szLong += ".def";
    app.state.ini.fLogging = 0;
    szDefinitionOpened.clear();
    TEST_CHECK(!GenNewGameFromFile(app, szLong));
    TEST_CHECK(szDefinitionOpened == szLong);
    TEST_CHECK(std::strlen(app.state.szWork) < sizeof(app.state.szWork) && FUtf8Valid(app.state.szWork));
    TEST_CHECK(szLong.starts_with(app.state.szWork));
    app.state.ini.fLogging = 1;
    const std::string szOversizeBase(256, 'a');
    const std::array<std::string_view, 4> rgszBad = {std::string_view{}, "\xff", std::string_view{"a\0b.def", 7}, szOversizeBase};
    for (const auto sz : rgszBad) {
        app.state.game.turn = 73;
        TEST_ASSERT(CchCopyUtf8(std::span{app.state.szWork}, "unchanged") >= 0);
        const std::string szBaseBefore = app.state.szBase;
        szDefinitionOpened.clear();
        TEST_CHECK(!GenNewGameFromFile(app, sz));
        TEST_CHECK(szDefinitionOpened.empty() && app.state.game.turn == 73);
        TEST_CHECK(std::string_view(app.state.szWork) == "unchanged" && std::string_view(app.state.szBase) == szBaseBefore);
        TEST_CHECK(app.state.idsFileError == idsUniverseCreationFileAppearsInvalid);
        TEST_CHECK(app.state.hf == -1 && !FStarsRecoveryActive() && !FStarsErrorPending());
    }
}

static void test_DefinitionCreation_logging(void) {
#ifdef STARS_UI_SDL
    APPSESSION &app = ui::app;
#else
    APPSESSION &app = host::app;
#endif
    COMPATCALLBACKCONTEXTSCOPE callbackContext(&app);
    char szDir[cbTestPath];

    TEST_ASSERT(FStarsTestInit(app));
    TEST_ASSERT(FStarsTestDir("definition-create", szDir, sizeof(szDir)));
    TEST_ASSERT(FStarsTestNewGame(app, szDir, 12345, nullptr, 0));
    const std::string szBase = app.state.szBase;
    const std::string szFile = szBase + ".def";
    const std::string szNoExt = std::string(szDir) + chDirSep + "source";
    std::string szDefinition;
    {
        NATIVEFILEOWNER lpfile(PfNativeOpen(szFile.c_str(), NATIVEFILEMODE::read), ICloseNativeFile);
        TEST_ASSERT(lpfile);
        const auto cb = CbNativeFile(lpfile.get());
        TEST_ASSERT(cb && *cb < 16000);
        szDefinition.resize(static_cast<std::size_t>(*cb));
        TEST_ASSERT(CbReadNativeFile(lpfile.get(), std::as_writable_bytes(std::span{szDefinition})) == szDefinition.size());
    }
    {
        NATIVEFILEOWNER lpfile(PfNativeOpen(szNoExt.c_str(), NATIVEFILEMODE::writeTruncate), ICloseNativeFile);
        TEST_ASSERT(lpfile && CbWriteNativeFile(lpfile.get(), std::as_bytes(std::span{szDefinition})) == szDefinition.size());
    }
    app.state.ini.fLogging = 1;
    for (const auto iStorage : {0, 1, 2, 3}) {
        const auto &szSource = iStorage == 3 ? szNoExt : szFile;
        std::string_view psz = szSource;
        if (iStorage == 1) {
            TEST_ASSERT(CchCopyUtf8(std::span{app.state.szBase}, szSource) >= 0);
            psz = app.state.szBase;
        } else if (iStorage == 2) {
            TEST_ASSERT(CchCopyUtf8(std::span{app.state.szWork}, szSource) >= 0);
            psz = app.state.szWork;
        }
        TEST_ASSERT(GenNewGameFromFile(app, psz));
        TEST_CHECK(std::string_view(app.state.szBase) == szBase);
        NATIVEFILEOWNER lpfile(PfNativeOpen(szSource.c_str(), NATIVEFILEMODE::read), ICloseNativeFile);
        TEST_ASSERT(lpfile);
        std::string szAfter(szDefinition.size(), '\0');
        TEST_CHECK(CbReadNativeFile(lpfile.get(), std::as_writable_bytes(std::span{szAfter})) == szAfter.size() && szAfter == szDefinition);
        lpfile.reset();
        TEST_ASSERT(FStarsTestLoadHost(app));
        TEST_CHECK(app.state.game.turn == 0 && std::string_view(app.state.game.szName) == "Unit Test");
        TEST_CHECK(app.state.hf == -1 && !FStarsRecoveryActive() && !FStarsErrorPending());
        DestroyCurGame(app);
    }
}

static void OpenClosedBatchSource(APPSESSION &app, std::string_view psz, MdOpenFlags md) {
    StreamOpen(app, psz, md);
    StreamClose(app);
}

static void test_command_line_switches(void) {
#ifdef STARS_UI_SDL
    APPSESSION &app = ui::app;
#else
    APPSESSION &app = host::app;
#endif
    COMPATCALLBACKCONTEXTSCOPE callbackContext(&app);
    TEST_ASSERT(FStarsTestInit(app));

    for (const auto *psz : {" -waclhx -dFpm? -g001 -s42 -p étoile game.hst ",
                            " -WACLHX -DfPM? -G1 -S42 -Pétoile game.hst "}) {
        app.state.ini.SetWFlags(0);
        app.state.ini.cTurnGen = 0;
        const auto parsed = ParseCmdLine(app, psz);
        TEST_CHECK(parsed.fValid && parsed.lSeed == 42);
        TEST_CHECK(app.state.ini.fWait && app.state.ini.fNewGame && app.state.ini.fLogging);
        TEST_CHECK(app.state.gd.fHotSeat && app.state.gd.fExitWindows);
        TEST_CHECK(app.state.ini.fDumpFleets && app.state.ini.fDumpPlanets && app.state.ini.fDumpMap);
        TEST_CHECK(app.state.ini.fGen && app.state.ini.cTurnGen == 0);
        TEST_CHECK(app.state.ini.fCmdLine && app.state.ini.fStartupFile && std::string_view(app.state.szBase) == "game.hst");
        TEST_CHECK(std::string_view(app.state.szPassLast) == "étoile" && app.state.lSaltLast == LSaltFromSz("étoile"));
    }
    TEST_CHECK(ParseCmdLine(app, "-g1001").fValid && app.state.ini.cTurnGen == 999);
    TEST_CHECK(ParseCmdLine(app, "-g123456 ").fValid && app.state.ini.cTurnGen == 999);
    TEST_CHECK(ParseCmdLine(app, "-g123456x").fValid && app.state.ini.cTurnGen == 999);
    TEST_CHECK(ParseCmdLine(app, "-g4").fValid && app.state.ini.cTurnGen == 3);
    app.state.ini.cTurnGen = 0;
    TEST_CHECK(ParseCmdLine(app, "-g0s42").lSeed == 42 && app.state.ini.cTurnGen == 0);
    TEST_CHECK(ParseCmdLine(app, "-s").lSeed == 0);
    TEST_CHECK(ParseCmdLine(app, "-s42x").lSeed == 42 && app.state.gd.fExitWindows);
    TEST_CHECK(ParseCmdLine(app, "-?").fValid);

    const char rgchEnd[] = "game.hst \0-g2";
    TEST_CHECK(ParseCmdLine(app, std::string_view(rgchEnd, sizeof(rgchEnd) - 1)).fValid && app.state.ini.cTurnGen == 0);
    const char rgchPathEnd[] = "game.hst\0-g2";
    TEST_CHECK(ParseCmdLine(app, std::string_view(rgchPathEnd, sizeof(rgchPathEnd) - 1)).fValid);
    TEST_CHECK(std::string_view(app.state.szBase) == "game.hst");
    const char rgchPasswordEnd[] = "-psecret\0-g2";
    TEST_CHECK(ParseCmdLine(app, std::string_view(rgchPasswordEnd, sizeof(rgchPasswordEnd) - 1)).fValid);
    TEST_CHECK(std::string_view(app.state.szPassLast) == "secret" && app.state.ini.cTurnGen == 0);
    TEST_CHECK(ParseCmdLine(app, "-p").fValid && app.state.szPassLast[0] == 0);
    const char rgchDumpEnd[] = "-dp\0-m";
    app.state.ini.SetWFlags(0);
    TEST_CHECK(ParseCmdLine(app, std::string_view(rgchDumpEnd, sizeof(rgchDumpEnd) - 1)).fValid);
    TEST_CHECK(app.state.ini.fDumpPlanets && !app.state.ini.fDumpMap);
    TEST_CHECK(ParseCmdLine(app, "-dfm").fValid && app.state.ini.fDumpFleets && app.state.ini.fDumpMap);
    TEST_CHECK(ParseCmdLine(app, "--save-format=cbor").fValid && app.state.saveFormat == SAVEFORMAT::cbor);
    TEST_CHECK(ParseCmdLine(app, "--save-format=json").fValid && app.state.saveFormat == SAVEFORMAT::json);
    TEST_CHECK(ParseCmdLine(app, "--save-format=binary").fValid && app.state.saveFormat == SAVEFORMAT::binary);
    TEST_CHECK(!ParseCmdLine(app, "--save-format=other").fValid);
    for (const auto psz : {"-b", "-bno-such-batch-file.stars-test", "-b no-such-batch-file.stars-test "}) {
        TEST_CHECK(!ParseCmdLine(app, psz).fValid && !app.state.ini.fBatch);
    }
    const char rgchBatchEnd[] = "-bno-such-batch-file.stars-test\0-g2";
    TEST_CHECK(!ParseCmdLine(app, std::string_view(rgchBatchEnd, sizeof(rgchBatchEnd) - 1)).fValid);

    if (chDirSep == '/') {
        TEST_CHECK(ParseCmdLine(app, "/tmp/game.hst").fValid && std::string_view(app.state.szBase) == "/tmp/game.hst");
    } else {
        TEST_CHECK(ParseCmdLine(app, "/g2").fValid && app.state.ini.cTurnGen == 1);
    }
    const std::string rgszBad[] = {"game.hst -p" + std::string(sizeof(app.state.szPassLast), 'p'),
                                   "game.hst -p\xff", "game.hst -b\xff", "game.hst " + std::string(sizeof(app.state.szBase), 'x')};
    for (const auto &sz : rgszBad) {
        TEST_CHECK(!ParseCmdLine(app, sz).fValid);
        TEST_CHECK(!app.state.ini.fCmdLine && !app.state.ini.fStartupFile && app.state.szBase[0] == 0);
    }
    app.state.ini.SetWFlags(0);
    app.state.ini.cTurnGen = 0;
    app.state.gd.fHotSeat = 0;
    app.state.gd.fExitWindows = 0;
    app.state.szPassLast[0] = 0;
    app.state.lSaltLast = 0;
}
static void test_BatchInput_contract(void) {
#ifdef STARS_UI_SDL
    APPSESSION &app = ui::app;
#else
    APPSESSION &app = host::app;
#endif
    COMPATCALLBACKCONTEXTSCOPE callbackContext(&app);
    char szDir[cbTestPath], szFile[cbTestPath + 64];
    struct CASE { std::string sz; std::size_t cbFirst; std::string szExpected = "alpha.hst"; };
    const CASE rgCases[] = {{"alpha.hst\r\nbeta.hst\r\n", 11}, {"alpha.hst\nbeta.hst\n", 10},
                            {std::string("alpha.hst\r\n") + std::string(32768 - 11, 'x'), 11},
                            {std::string("alpha.hst\r\n") + std::string(65536 - 11, 'x'), 11},
                            {std::string("alpha.hst\r\n") + std::string(65536 + 64 - 11, 'x'), 11},
                            {"alpha.hst", 9}, {"alpha-\xce\xa9.hst\n", 13, "alpha-\xce\xa9.hst"},
                            {std::string(sizeof(app.state.szBase) - 1, 'a') + "\n", sizeof(app.state.szBase), std::string(sizeof(app.state.szBase) - 1, 'a')}};

    TEST_ASSERT(FStarsTestInit(app));
    TEST_ASSERT(FStarsTestDir("batch-input", szDir, sizeof(szDir)));
    CchSnprintf(std::span{szFile}, "%s%sinput.txt", szDir, szDirSep);
    for (const auto &cs : rgCases) {
        NATIVEFILEOWNER lpfile(PfNativeOpen(szFile, NATIVEFILEMODE::writeTruncate), ICloseNativeFile);
        TEST_ASSERT(lpfile);
        TEST_ASSERT(CbWriteNativeFile(lpfile.get(), std::as_bytes(std::span{cs.sz})) == cs.sz.size());
        lpfile.reset();
        TEST_ASSERT(CchCopyUtf8(std::span{app.state.szBase}, szFile) >= 0);
        TEST_CHECK(FSetUpBatchProcessing(app));
        TEST_CHECK(std::string_view(app.state.szBase) == cs.szExpected);
        TEST_CHECK(static_cast<std::size_t>(app.state.lpchBatchMac - app.state.lpchBatch) == cs.sz.size() - cs.cbFirst);
        TEST_CHECK(app.state.hf == -1);
        TEST_CHECK(app.state.szBatch == cs.sz);
    }
    const std::string rgszBad[] = {"", "\n", "\r\n", std::string(sizeof(app.state.szBase), 'a') + "\n", "\xff\n", std::string("a\0b\n", 4)};
    for (const auto &sz : rgszBad) {
        NATIVEFILEOWNER lpfile(PfNativeOpen(szFile, NATIVEFILEMODE::writeTruncate), ICloseNativeFile);
        TEST_ASSERT(lpfile);
        TEST_ASSERT(CbWriteNativeFile(lpfile.get(), std::as_bytes(std::span{sz})) == sz.size());
        lpfile.reset();
        TEST_ASSERT(CchCopyUtf8(std::span{app.state.szBase}, szFile) >= 0);
        TEST_CHECK(!FSetUpBatchProcessing(app));
        TEST_CHECK(app.state.szBase[0] == 0 && app.state.hf == -1 && app.state.szBatch.empty());
        TEST_CHECK(app.state.lpchBatch == 0 && app.state.lpchBatchMac == 0);
    }
    TEST_ASSERT(CchCopyUtf8(std::span{app.state.szBase}, szFile) >= 0);
    {
        RECORDIO io = RecordIO();
        io.pfnStreamOpen = OpenClosedBatchSource;
        RECORDIOSCOPE recordScope(io);
        TEST_CHECK(!FSetUpBatchProcessing(app));
        TEST_CHECK(app.state.szBase[0] == 0 && app.state.hf == -1 && app.state.szBatch.empty());
        TEST_CHECK(app.state.lpchBatch == 0 && app.state.lpchBatchMac == 0 && !FStarsErrorPending());
    }
    if (std::cmp_less(std::string().max_size(), std::numeric_limits<std::int64_t>::max())) {
        RECORDIO io = RecordIO();
        io.pfnFileSize = [](std::int16_t hf) -> std::optional<std::int64_t> {
            TEST_CHECK(CbFileSize(hf).value_or(0) > 0);
            return std::numeric_limits<std::int64_t>::max();
        };
        RECORDIOSCOPE recordScope(io);
        TEST_ASSERT(CchCopyUtf8(std::span{app.state.szBase}, szFile) >= 0);
        const auto cAlertBefore = cStarsTestAlert;
        TEST_CHECK(!FSetUpBatchProcessing(app));
        TEST_CHECK(cStarsTestAlert == cAlertBefore + 1);
        TEST_CHECK(app.state.szBase[0] == 0 && app.state.hf == -1 && app.state.szBatch.empty());
        TEST_CHECK(app.state.lpchBatch == 0 && app.state.lpchBatchMac == 0 && !FStarsErrorPending());
    }
    {
        NATIVEFILEOWNER lpfile(PfNativeOpen(szFile, NATIVEFILEMODE::writeTruncate), ICloseNativeFile);
        TEST_ASSERT(lpfile);
        const auto &szBatch = rgCases[0].sz;
        TEST_ASSERT(CbWriteNativeFile(lpfile.get(), std::as_bytes(std::span{szBatch})) == szBatch.size());
    }
    TEST_ASSERT(CchCopyUtf8(std::span{app.state.szBase}, szFile) >= 0);
    TEST_CHECK(FSetUpBatchProcessing(app));
    TEST_CHECK(std::string_view(app.state.szBase) == rgCases[0].szExpected);
}

static void test_BatchRun_games(void) {
#ifdef STARS_UI_SDL
    APPSESSION &app = ui::app;
#else
    APPSESSION &app = host::app;
#endif
    COMPATCALLBACKCONTEXTSCOPE callbackContext(&app);
    char szFirst[cbTestPath], szSecond[cbTestPath], szFile[cbTestPath + 64];

    TEST_ASSERT(FStarsTestInit(app));
    TEST_ASSERT(FStarsTestDir("batch-first", szFirst, sizeof(szFirst)));
    TEST_ASSERT(FStarsTestNewGame(app, szFirst, 12345, nullptr, 0));
    const std::string szFirstBase(app.state.szBase);
    TEST_ASSERT(FStarsTestDir("batch-second", szSecond, sizeof(szSecond)));
    TEST_ASSERT(FStarsTestNewGame(app, szSecond, 67890, nullptr, 0));
    const std::string szSecondBase(app.state.szBase);
    CchSnprintf(std::span{szFile}, "%s%sinput.txt", szFirst, szDirSep);
    const std::string szInput = szFirstBase + "\n" + szSecondBase;
    {
        NATIVEFILEOWNER lpfile(PfNativeOpen(szFile, NATIVEFILEMODE::writeTruncate), ICloseNativeFile);
        TEST_ASSERT(lpfile && CbWriteNativeFile(lpfile.get(), std::as_bytes(std::span{szInput})) == szInput.size());
    }
    std::string szCmd = std::string("-b ") + szFile;
    TEST_ASSERT(ParseCmdLine(app, szCmd).fValid);
    TEST_CHECK(app.state.ini.fBatch && app.state.ini.fGen && app.state.ini.fStartupFile);
    TEST_CHECK(FRunCmdLine(app));
    TEST_CHECK(app.state.lpchBatch == app.state.lpchBatchMac && app.state.szBatch == szInput);
    for (const auto &szBase : {szFirstBase, szSecondBase}) {
        TEST_ASSERT(CchCopyUtf8(std::span{app.state.szBase}, szBase) >= 0);
        TEST_ASSERT(FStarsTestLoadHost(app));
        TEST_CHECK(app.state.game.turn == 1);
        DestroyCurGame(app);
    }
    // A rejected later path must stop the batch after the preceding game.
    const std::string szBadInput = szFirstBase + "\r\n" + std::string(sizeof(app.state.szBase), 'x');
    {
        NATIVEFILEOWNER lpfile(PfNativeOpen(szFile, NATIVEFILEMODE::writeTruncate), ICloseNativeFile);
        TEST_ASSERT(lpfile && CbWriteNativeFile(lpfile.get(), std::as_bytes(std::span{szBadInput})) == szBadInput.size());
    }
    TEST_ASSERT(ParseCmdLine(app, szCmd).fValid);
    TEST_CHECK(FRunCmdLine(app));
    TEST_CHECK(!app.state.ini.fBatch && !app.state.ini.fGen && app.state.szBase[0] == 0 && app.state.hf == -1);
    TEST_ASSERT(CchCopyUtf8(std::span{app.state.szBase}, szFirstBase) >= 0);
    TEST_ASSERT(FStarsTestLoadHost(app));
    TEST_CHECK(app.state.game.turn == 2);
}

static void test_BatchRun_conditional_orders(void) {
#ifdef STARS_UI_SDL
    APPSESSION &app = ui::app;
#else
    APPSESSION &app = host::app;
#endif
    COMPATCALLBACKCONTEXTSCOPE callbackContext(&app);
    char szPending[cbTestPath], szReady[cbTestPath];
    const char *rgszAi[] = {"#6 4"};

    for (const bool fReadyFirst : {false, true}) {
        TEST_CASE_("%s game first", fReadyFirst ? "ready" : "pending");
        TEST_ASSERT(FStarsTestInit(app));
        TEST_ASSERT(FStarsTestDir("batch-pending", szPending, sizeof(szPending)));
        TEST_ASSERT(FStarsTestNewGame(app, szPending, 12345, nullptr, 0));
        const std::string szPendingBase(app.state.szBase);
        TEST_ASSERT(FStarsTestLoadPlayer(app, 0));
        app.state.gd.fSubmit = 0;
        TEST_ASSERT(FWriteLogFile(app, szPendingBase, 0));

        TEST_ASSERT(FStarsTestDir("batch-ready", szReady, sizeof(szReady)));
        TEST_ASSERT(FStarsTestNewGame(app, szReady, 67890, rgszAi, 1));
        const std::string szReadyBase(app.state.szBase);
        TEST_ASSERT(FStarsTestLoadPlayer(app, 0));
        app.state.gd.fSubmit = 1;
        TEST_ASSERT(FWriteLogFile(app, szReadyBase, 0));
        app.state.gd.fSubmit = 0;
        DestroyCurGame(app);

        const std::string szBatch = std::string(szPending) + szDirSep + "conditional.txt";
        const auto &szFirst = fReadyFirst ? szReadyBase : szPendingBase;
        const auto &szSecond = fReadyFirst ? szPendingBase : szReadyBase;
        const std::string szInput = szFirst + ".hst\r\n" + szSecond + ".hst\r\n";
        {
            NATIVEFILEOWNER lpfile(PfNativeOpen(szBatch, NATIVEFILEMODE::writeTruncate), ICloseNativeFile);
            TEST_ASSERT(lpfile && CbWriteNativeFile(lpfile.get(), std::as_bytes(std::span{szInput})) == szInput.size());
        }
        app.state.vretExitValue = 0;
        TEST_ASSERT(ParseCmdLine(app, "-t -b " + szBatch).fValid);
        TEST_CHECK(FRunCmdLine(app));
        TEST_CHECK(app.state.vretExitValue == 1);

        TEST_ASSERT(CchCopyUtf8(std::span{app.state.szBase}, szReadyBase) >= 0);
        TEST_ASSERT(FStarsTestLoadHost(app));
        TEST_CHECK(app.state.game.turn == 1);
        TEST_ASSERT(CchCopyUtf8(std::span{app.state.szBase}, szPendingBase) >= 0);
        TEST_ASSERT(FStarsTestLoadHost(app));
        TEST_CHECK(app.state.game.turn == 0);
        TEST_CHECK(FFileExists(szPendingBase + ".x1"));
        DestroyCurGame(app);
    }
}

// test_generate_one_turn checks the turn-test plumbing: create a game, load
// its host file, generate a turn, and load the result.
static void test_generate_one_turn(void) {
#ifdef STARS_UI_SDL
    APPSESSION &app = ui::app;
#else
    APPSESSION &app = host::app;
#endif
    COMPATCALLBACKCONTEXTSCOPE callbackContext(&app);

    char        szDir[cbTestPath];
    const char *rgszAi[] = {"#1 4"};

    TEST_ASSERT(FStarsTestInit(app));
    TEST_ASSERT(FStarsTestDir("generate_one_turn", szDir, sizeof(szDir)));
    TEST_ASSERT(FStarsTestNewGame(app, szDir, 12345, rgszAi, 1));

    TEST_ASSERT(FStarsTestLoadHost(app));
    TEST_CHECK_(app.state.game.turn == 0, "turn %d", app.state.game.turn);
    TEST_CHECK_(app.state.game.cPlayer == 2, "players %d", app.state.game.cPlayer);
    TEST_CHECK(app.state.cPlanet > 0);

    TEST_ASSERT(FStarsTestGenerate(app));
    TEST_ASSERT(FStarsTestLoadHost(app));
    TEST_CHECK_(app.state.game.turn == 1, "turn %d", app.state.game.turn);
}

// FReadFile reads up to cbMax bytes of szFile into rgb and returns the count
// in *pcb.
static int16_t FReadFile(const char *szFile, uint8_t *rgb, size_t cbMax, size_t *pcb) {
    FILE *fp;

    fp = fopen(szFile, "rb");
    if (fp == NULL)
        return 0;
    *pcb = fread(rgb, 1, cbMax, fp);
    fclose(fp);
    return 1;
}

// When a player submits no turn, generation keeps a backup of the turn file
// the player last received. The copy's arguments were reversed (backup to
// live file, after the backup had been removed), so no backup was kept.
static void test_generate_backs_up_unsubmitted_turn(void) {
#ifdef STARS_UI_SDL
    APPSESSION &app = ui::app;
#else
    APPSESSION &app = host::app;
#endif
    COMPATCALLBACKCONTEXTSCOPE callbackContext(&app);

    char    szDir[cbTestPath];
    char    szFile[cbTestPath];
    uint8_t rgbBefore[16384];
    uint8_t rgbBackup[16384];
    size_t  cbBefore;
    size_t  cbBackup;

    TEST_ASSERT(FStarsTestInit(app));
    TEST_ASSERT(FStarsTestDir("generate_backs_up_unsubmitted_turn", szDir, sizeof(szDir)));
    TEST_ASSERT(FStarsTestNewGame(app, szDir, 12345, NULL, 0));
    snprintf(szFile, sizeof(szFile), "%s%sgame.m1", szDir, szDirSep);
    TEST_ASSERT(FReadFile(szFile, rgbBefore, sizeof(rgbBefore), &cbBefore));

    TEST_ASSERT(FStarsTestGenerate(app));
    snprintf(szFile, sizeof(szFile), "%s%sbackup%sgame.m1", szDir, szDirSep, szDirSep);
    TEST_ASSERT_(FReadFile(szFile, rgbBackup, sizeof(rgbBackup), &cbBackup), "no %s", szFile);
    TEST_CHECK(cbBackup == cbBefore && memcmp(rgbBackup, rgbBefore, cbBefore) == 0);
}

static std::vector<std::byte> RgbReadBackupFile(const std::string &szFile) {
    NATIVEFILEOWNER lpfile(PfNativeOpen(szFile.c_str(), NATIVEFILEMODE::read), ICloseNativeFile);
    TEST_ASSERT_(lpfile, "open %s", szFile.c_str());
    const auto cb = CbNativeFile(lpfile.get());
    TEST_ASSERT(cb && *cb < 65536);
    std::vector<std::byte> rgb(static_cast<std::size_t>(*cb));
    TEST_ASSERT(CbReadNativeFile(lpfile.get(), rgb) == rgb.size());
    return rgb;
}

static void test_verify_orders_read_failure(void) {
#ifdef STARS_UI_SDL
    APPSESSION &app = ui::app;
#else
    APPSESSION &app = host::app;
#endif
    COMPATCALLBACKCONTEXTSCOPE callbackContext(&app);
    char szDir[cbTestPath];
    static thread_local int cOpen;
    static thread_local int cFailedRead;
    static thread_local bool fFailRead;

    TEST_ASSERT(FStarsTestInit(app));
    TEST_ASSERT(FStarsTestDir("verify-orders-read-failure", szDir, sizeof(szDir)));
    TEST_ASSERT(FStarsTestNewGame(app, szDir, 12345, nullptr, 0));
    const std::string szBase = app.state.szBase;
    TEST_ASSERT(FStarsTestLoadPlayer(app, 0));
    app.state.gd.fSubmit = 1;
    TEST_ASSERT(FWriteLogFile(app, szBase, 0));
    TEST_ASSERT(FStarsTestLoadHost(app));
    VerifyTurns(app);
    TEST_ASSERT(app.state.rgOut[0] == 0);
    const auto rgbOrders = RgbReadBackupFile(szBase + ".x1");
    cOpen = 0;
    cFailedRead = 0;
    fFailRead = false;
    {
        RECORDIO io = RecordIO();
        io.pfnStreamOpen = [](APPSESSION &app, std::string_view szFile, MdOpenFlags md) {
            StreamOpen(app, szFile, md);
            if (szFile.ends_with(".x1") && ++cOpen == 2)
                fFailRead = true;
        };
        io.pfnReadRt = [](APPSESSION &app) {
            if (std::exchange(fFailRead, false)) {
                cFailedRead++;
                TEST_CHECK(app.state.hf != -1);
                StarsThrowError(starsErrorFile, idsGameFileAppearsCorruptUnableLoadFile);
            }
            ReadRt(app);
        };
        RECORDIOSCOPE recordScope(io);
        VerifyTurns(app);
    }
    TEST_CHECK(cOpen == 2 && cFailedRead == 1);
    TEST_CHECK(app.state.rgOut[0] == 3);
    TEST_CHECK(app.state.hf == -1 && !FStarsErrorPending());
    TEST_CHECK(RgbReadBackupFile(szBase + ".x1") == rgbOrders);
    VerifyTurns(app);
    TEST_CHECK(app.state.rgOut[0] == 0);
}

static void test_generation_faults_rollback(void) {
#ifdef STARS_UI_SDL
    APPSESSION &app = ui::app;
#else
    APPSESSION &app = host::app;
#endif
    COMPATCALLBACKCONTEXTSCOPE callbackContext(&app);
    char szDir[cbTestPath];
    static thread_local int cFault;
    static thread_local bool fFinalHostWrite;

    TEST_ASSERT(FStarsTestInit(app));
    TEST_ASSERT(FStarsTestDir("generation-faults-rollback", szDir, sizeof(szDir)));
    TEST_ASSERT(FStarsTestNewGame(app, szDir, 12345, nullptr, 0));
    TEST_ASSERT(FStarsTestGenerate(app));
    TEST_ASSERT(FStarsTestLoadPlayer(app, 0));
    const std::string szBase = app.state.szBase;
    app.state.gd.fSubmit = 1;
    TEST_ASSERT(FWriteLogFile(app, szBase, 0));
    TEST_ASSERT(FStarsTestLoadHost(app));
    const std::string szBackup = std::string(szDir) + chDirSep + "backup" + chDirSep + "game";
    const std::array rgszFile{szBase + ".xy", szBase + ".hst", szBase + ".m1", szBase + ".x1", szBackup + ".hst", szBackup + ".m1"};
    std::array<std::vector<std::byte>, rgszFile.size()> rgrgbBefore;
    std::ranges::transform(rgszFile, rgrgbBefore.begin(), RgbReadBackupFile);
    const auto turnBefore = app.state.game.turn;
    const auto *lpPlanetsBefore = app.state.lpPlanets;

    for (int iFault = 0; iFault < 3; iFault++) {
        TEST_CASE(iFault == 0 ? "turn working memory" : iFault == 1 ? "backup path memory" : "save-family commit");
        cFault = 0;
        const auto cAlertBefore = cStarsTestAlert;
        if (iFault == 0) {
            HEAPIO io = HeapIO();
            io.pfnAllocate = [](APPSESSION &app, std::uint16_t cb, HeapType ht) -> void * {
                if (ht == htMisc && cb == 1000 * sizeof(XFERFULL)) {
                    cFault++;
                    throw std::bad_alloc{};
                }
                return LpAlloc(app, cb, ht);
            };
            HEAPIOSCOPE heapScope(io);
            TEST_CHECK(!FGenerateTurn(app));
        } else if (iFault == 1) {
            TURNIO io = TurnIO();
            io.pfnCreateBackupDir = [](APPSESSION &) -> std::string {
                cFault++;
                throw std::bad_alloc{};
            };
            TURNIOSCOPE turnScope(io);
            TEST_CHECK(!FGenerateTurn(app));
        } else {
            fFinalHostWrite = false;
            RECORDIO io = RecordIO();
            io.pfnFCreateFile = [](APPSESSION &app, DtFileType dt, std::int16_t iPlayer, std::optional<std::string_view> szFile) {
                const auto fCreated = FCreateFile(app, dt, iPlayer, szFile);
                if (fCreated && dt == dtHost)
                    fFinalHostWrite = true;
                return fCreated;
            };
            io.pfnStreamClose = [](APPSESSION &app) {
                StreamClose(app);
                if (std::exchange(fFinalHostWrite, false)) {
                    // The final file closed successfully. Abandon a participant in its enclosing transaction.
                    NATIVEFAMILY family(app.state.szBase, true);
                    TEST_CHECK(bool(family));
                    cFault++;
                }
            };
            RECORDIOSCOPE recordScope(io);
            TEST_CHECK(!FGenerateTurn(app));
        }
        TEST_CHECK(cFault == 1);
        if (iFault != 2)
            TEST_CHECK(cStarsTestAlert == cAlertBefore + 1);
        TEST_CHECK(app.state.game.turn == turnBefore && app.state.lpPlanets == lpPlanetsBefore);
        TEST_CHECK(!app.state.gd.fGeneratingTurn && app.state.hf == -1 && !FStarsErrorPending());
        for (std::size_t i = 0; i < rgszFile.size(); i++) {
            TEST_CHECK_(RgbReadBackupFile(rgszFile[i]) == rgrgbBefore[i], "%s", rgszFile[i].c_str());
        }
        TEST_CHECK(!FFileExists(szBackup + ".x1"));
    }
    TEST_ASSERT(FGenerateTurn(app));
    TEST_ASSERT(FStarsTestLoadHost(app));
    TEST_CHECK(app.state.game.turn == turnBefore + 1);
}

static void test_generation_rejects_unreplayable_orders(void) {
#ifdef STARS_UI_SDL
    APPSESSION &app = ui::app;
#else
    APPSESSION &app = host::app;
#endif
    COMPATCALLBACKCONTEXTSCOPE callbackContext(&app);
    char szDir[cbTestPath];
    constexpr std::int16_t idMissing = 511;

    TEST_ASSERT(FStarsTestInit(app));
    TEST_ASSERT(FStarsTestDir("generation-unreplayable-orders", szDir, sizeof(szDir)));
    TEST_ASSERT(FStarsTestNewGame(app, szDir, 12345, nullptr, 0));
    const std::string szBase = app.state.szBase;
    TEST_ASSERT(FStarsTestLoadPlayer(app, 0));
    app.state.gd.fSubmit = 0;
    TEST_ASSERT(FWriteLogFile(app, szBase, 0));
    TEST_ASSERT(FStarsTestLoadHost(app));
    app.state.gd.fGeneratingTurn = 1;
    VerifyTurns(app);
    TEST_CHECK_(app.state.rgOut[0] == 2, "partial turn status %d", app.state.rgOut[0]);
    app.state.gd.fGeneratingTurn = 0;

    TEST_ASSERT(FStarsTestLoadPlayer(app, 0));
    TEST_ASSERT(!LpflFromId(app, idMissing));
    std::array<std::byte, cbWireShipInt> rgb{};
    TEST_ASSERT(FEncodeRtShipInt(RTSHIPINT{.id = idMissing, .i = 1}, rgb));
    WriteMemRt(app, rtLogFleetOrderDelete, rgb);
    app.state.gd.fSubmit = 1;
    TEST_ASSERT(FWriteLogFile(app, szBase, 0));

    const auto rgbHost = RgbReadBackupFile(szBase + ".hst");
    const auto rgbTurn = RgbReadBackupFile(szBase + ".m1");
    const auto rgbOrders = RgbReadBackupFile(szBase + ".x1");
    const auto *lpPlanetsBefore = app.state.lpPlanets;
    const auto cAlertBefore = cStarsTestAlert;
    TEST_CHECK(!FGenerateTurn(app));
    TEST_CHECK(cStarsTestAlert > cAlertBefore);
    TEST_CHECK(std::string_view(szStarsTestAlert).find("corrupt") != std::string_view::npos);
    TEST_CHECK(app.state.game.turn == 0 && app.state.idPlayer == 0 && app.state.lpPlanets == lpPlanetsBefore);
    TEST_CHECK(RgbReadBackupFile(szBase + ".hst") == rgbHost);
    TEST_CHECK(RgbReadBackupFile(szBase + ".m1") == rgbTurn);
    TEST_CHECK(RgbReadBackupFile(szBase + ".x1") == rgbOrders);

    TEST_ASSERT(FStarsTestLoadHost(app));
    VerifyTurns(app);
    TEST_CHECK(app.state.rgOut[0] == 3);
    TEST_ASSERT(RemoveNativeFile(szBase + ".x1") == 0);
    TEST_ASSERT(FGenerateTurn(app));
    TEST_ASSERT(FStarsTestLoadHost(app));
    TEST_CHECK(app.state.game.turn == 1 && !FStarsErrorPending());
}

static void test_generate_backup_path_capacity(void) {
#ifdef STARS_UI_SDL
    APPSESSION &app = ui::app;
#else
    APPSESSION &app = host::app;
#endif
    COMPATCALLBACKCONTEXTSCOPE callbackContext(&app);
    char szDir[cbTestPath];

    TEST_ASSERT(FStarsTestInit(app));
    for (const auto cch : {250u, 255u}) {
        TEST_ASSERT(FStarsTestDir("backup-path-capacity", szDir, sizeof(szDir)));
        TEST_ASSERT(FStarsTestNewGame(app, szDir, 12345, nullptr, 0));
        const std::string szOld = app.state.szBase;
        const std::string szDirectory = std::string(szDir) + chDirSep;
        // Exercise byte capacities without requiring Windows paths over 259 UTF-16 units.
        const std::string szPrefix = "éééééééé";
        TEST_ASSERT(szDirectory.size() + szPrefix.size() < cch);
        const std::string szName = szPrefix + std::string(cch - szDirectory.size() - szPrefix.size(), 'a');
        const std::string szBase = szDirectory + szName;
        for (const auto *pszExt : {".xy", ".hst", ".m1", ".h1"}) {
            if (FFileExists((szOld + pszExt).c_str()))
                TEST_ASSERT(ReplaceNativeFile((szOld + pszExt).c_str(), (szBase + pszExt).c_str()) == 0);
        }
        TEST_ASSERT(CchCopyUtf8(std::span{app.state.szBase}, szBase) >= 0);
        const auto rgbBefore = RgbReadBackupFile(szBase + ".m1");
        TEST_ASSERT(FStarsTestGenerate(app));
        TEST_CHECK(std::string_view(app.state.szBase) == szBase);
        const std::string szBackup = szDirectory + "backup" + chDirSep + szName;
        TEST_ASSERT(szBackup.size() > 255);
        TEST_CHECK(RgbReadBackupFile(szBackup + ".m1") == rgbBefore);
        TEST_CHECK(FFileExists((szBackup + ".hst").c_str()));
        TEST_CHECK(!FFileExists((szBackup + ".x1").c_str()));
        TEST_ASSERT(FStarsTestLoadHost(app));
        TEST_CHECK(app.state.game.turn == 1);
        DestroyCurGame(app);
    }
}

static void test_backup_directory_names(void) {
#ifdef STARS_UI_SDL
    APPSESSION &app = ui::app;
#else
    APPSESSION &app = host::app;
#endif
    COMPATCALLBACKCONTEXTSCOPE callbackContext(&app);
    char szDir[cbTestPath];
    const struct { std::int16_t c; const char *psz; } rgCases[] = {
        {0, "backup"}, {1, "backup"}, {2, "backup1"}, {99, "backup69"},
        {100, "backup.045"}, {1000, "backup.345"}, {32767, "backup.12345"}};

    TEST_ASSERT(FStarsTestInit(app));
    TEST_ASSERT(FStarsTestDir("backup-directory-names", szDir, sizeof(szDir)));
    // Keep the byte boundary while fitting Windows' MAX_PATH - 12 directory limit.
    std::string szDirectory = std::string(szDir) + chDirSep + "éééééééééééééééé";
    TEST_ASSERT(szDirectory.size() < 250);
    szDirectory.append(250 - szDirectory.size(), 'a');
    TEST_ASSERT(FEnsureNativeDir(szDirectory.c_str()));
    szDirectory += chDirSep;
    const std::string szBase = szDirectory + "game";
    TEST_ASSERT(szBase.size() == 255 && CchCopyUtf8(std::span{app.state.szBase}, szBase) >= 0);
    app.state.game.turn = 12345;
    for (const auto &cs : rgCases) {
        app.state.vcBackupDirs = cs.c;
        const std::string szExpected = szDirectory + cs.psz + chDirSep;
        if (FNativeDirectoryExists(szExpected.c_str()))
            TEST_ASSERT(RemoveNativePath(szExpected.c_str()) == 0);
        const auto szBackup = CreateBackupDir(app);
        TEST_CHECK(szBackup == szExpected);
        TEST_CHECK(FNativeDirectoryExists(szBackup.c_str()));
        TEST_CHECK(std::string_view(app.state.szBase) == szBase);
        TEST_CHECK(app.state.game.turn == 12345);
        TEST_CHECK(RemoveNativePath(szBackup.c_str()) == 0);
    }
}

// SetFleetDest gives a fleet at a planet one waypoint at warp 9: toward
// another fleet when lpflTarget is set, otherwise to a point dx ly east.
static void SetFleetDest(APPSESSION &app, FLEET *lpfl, FLEET *lpflTarget, int16_t dx) {
    ORDER *lpord;

    lpfl->rgwtMin[4] = LGetFleetStat(app, lpfl, 1);
    lpfl->cord = 2;
    lpfl->lpplord->iordMac = 2;
    lpord = &lpfl->lpplord->rgord()[1];
    memset(lpord, 0, sizeof(ORDER));
    lpord->iWarp = 9;
    lpord->fValidTask = 1;
    lpord->grTask = grTaskNone;
    if (lpflTarget) {
        lpord->grobj = grobjFleet;
        lpord->id = lpflTarget->id;
        lpord->pt = lpflTarget->pt;
    } else {
        lpord->grobj = grobjOther;
        lpord->id = idPlanetDeepSpace;
        lpord->pt.x = lpfl->pt.x + dx;
        lpord->pt.y = lpfl->pt.y;
    }
}

// "Stuck" pursuit: A chases B, which chases C. When A caught up with B,
// MoveFleets marked B done although it hadn't finished its own pursuit, so
// B stopped where A caught it.
static void test_MoveFleets_caught_pursuer_keeps_moving(void) {
#ifdef STARS_UI_SDL
    APPSESSION &app = ui::app;
#else
    APPSESSION &app = host::app;
#endif
    COMPATCALLBACKCONTEXTSCOPE callbackContext(&app);

    char    szDir[cbTestPath];
    PLANET *lppl;
    FLEET  *lpflA;
    FLEET  *lpflB;
    FLEET  *lpflC;
    POINT16 ptStart;
    int16_t ish;
    int16_t rgid[3];

    TEST_ASSERT(FStarsTestInit(app));
    TEST_ASSERT(FStarsTestDir("MoveFleets_stuck", szDir, sizeof(szDir)));
    TEST_ASSERT(FStarsTestNewGame(app, szDir, 12345, NULL, 0));
    TEST_ASSERT(FStarsTestLoadHost(app));
    lppl = LpplStarsTestHomeworld(app, 0);
    TEST_ASSERT(lppl != NULL);
    for (ish = 0; ish < 16 && app.state.rglpshdef[0][ish].fFree; ish++) {
    }
    TEST_ASSERT(ish < 16);
    // Fleets move in fleet order, so A goes before B and B before C.
    rgid[0] = LpflStarsTestAddFleet(app, 0, lppl->id, ish, 1)->id;
    rgid[1] = LpflStarsTestAddFleet(app, 0, lppl->id, ish, 1)->id;
    rgid[2] = LpflStarsTestAddFleet(app, 0, lppl->id, ish, 1)->id;
    lpflA = LpflFromId(app, rgid[0]);
    lpflB = LpflFromId(app, rgid[1]);
    lpflC = LpflFromId(app, rgid[2]);
    ptStart = lpflC->pt;
    SetFleetDest(app, lpflC, NULL, 200);
    SetFleetDest(app, lpflB, lpflC, 0);
    SetFleetDest(app, lpflA, lpflB, 0);

    MoveFleets(app);
    lpflA = LpflFromId(app, rgid[0]);
    lpflB = LpflFromId(app, rgid[1]);
    lpflC = LpflFromId(app, rgid[2]);
    TEST_ASSERT(lpflA != NULL && lpflB != NULL && lpflC != NULL);
    TEST_ASSERT_(lpflC->pt.x > ptStart.x + 20, "C moved %d ly", lpflC->pt.x - ptStart.x);
    TEST_CHECK_(lpflB->pt.x == lpflC->pt.x && lpflB->pt.y == lpflC->pt.y, "B stopped %d ly from the start", lpflB->pt.x - ptStart.x);
    TEST_CHECK_(lpflA->pt.x == lpflB->pt.x && lpflA->pt.y == lpflB->pt.y, "A stopped %d ly from the start", lpflA->pt.x - ptStart.x);
}

// A lost target can split into several fleets at its last coordinates. The
// pursuer uses its battle plan to choose the heaviest qualifying formation.
static void test_pursuit_after_target_splits(void) {
#ifdef STARS_UI_SDL
    APPSESSION &app = ui::app;
#else
    APPSESSION &app = host::app;
#endif
    COMPATCALLBACKCONTEXTSCOPE callbackContext(&app);
    char szDir[cbTestPath];
    const char *rgszAi[] = {"#1 4"};
    constexpr HulDef rghul[] = {ihuldefCruiser, ihuldefSmallFreighter, ihuldefB17Bomber, ihuldefFuelTransport};
    constexpr int16_t rgcsh[] = {1, 50, 1, 1};
    constexpr MdTarget rgmd[] = {mdTargetArmedShips, mdTargetUnarmedShips, mdTargetBombersFreighters, mdTargetFuelTransports, mdTargetFreighters};
    constexpr int rgBefore[] = {0, 1, 1, 3, 1}, rgEscorted[] = {1, 2, 1, 3, 1};
    constexpr int16_t idLost = (1 << 9) | 400;
    POINT16 ptSplit{1200, 1200};
    int16_t rgid[4], ish = 0;

    TEST_ASSERT(FStarsTestInit(app));
    TEST_ASSERT(FStarsTestDir("pursuit_split", szDir, sizeof(szDir)));
    TEST_ASSERT(FStarsTestNewGame(app, szDir, 12345, rgszAi, 1));
    TEST_ASSERT(FStarsTestLoadHost(app));
    TEST_ASSERT(!LpflFromId(app, idLost));
    for (int i = 0; i < 4; ++i) {
        auto &design = app.state.rglpshdef[1][12 + i];
        TEST_ASSERT(design.fFree);
        design.fFree = false;
        design.hul = LphuldefFromId(rghul[i])->hul;
        auto *lpfl = LpflStarsTestAddFleet(app, 1, idPlanetDeepSpace, 12 + i, rgcsh[i]);
        lpfl->pt = lpfl->lpplord->rgord()[0].pt = ptSplit;
        rgid[i] = lpfl->id;
    }
    while (ish < 16 && app.state.rglpshdef[0][ish].fFree) ++ish;
    TEST_ASSERT(ish < 16);
    auto *lpfl = LpflStarsTestAddFleet(app, 0, LpplStarsTestHomeworld(app, 0)->id, ish, 1);
    SetFleetDest(app, lpfl, LpflFromId(app, rgid[0]), 0);
    auto &ord = lpfl->lpplord->rgord()[1];
    for (bool fEscort : {false, true}) {
        if (fEscort)
            LpflFromId(app, rgid[1])->rgcsh[12] = 1;
        for (int i = 0; i < 5; ++i) {
            TEST_CASE_("target class %d, escorted convoy %d", rgmd[i], fEscort);
            app.state.rglpbtlplan[0][lpfl->iplan].mdTarget1 = rgmd[i];
            ord.id = idLost;
            ValidateWaypoints(app);
            const auto *match = LpflFromId(app, rgid[fEscort ? rgEscorted[i] : rgBefore[i]]);
            TEST_CHECK(ord.grobj == grobjFleet && ord.id == match->id && match->fTargeted());
            TEST_CHECK(ord.pt.x == ptSplit.x && ord.pt.y == ptSplit.y);
        }
    }
    ord.id = idLost;
    ord.fNoAutoTrack = 1;
    ValidateWaypoints(app);
    TEST_CHECK(ord.id == idLost && ord.pt.x == ptSplit.x && ord.pt.y == ptSplit.y);
}

// East/West speed bump immunity (reported for 2.6j): a fleet at warp 9
// crossing another player's speed bump field should be stopped, whichever
// way it travels. With a 14% chance per light-year, 80 light-years inside
// the field all but guarantee a hit.
static void test_FTravelThroughMineFields_speed_bump_any_direction(void) {
#ifdef STARS_UI_SDL
    APPSESSION &app = ui::app;
#else
    APPSESSION &app = host::app;
#endif
    COMPATCALLBACKCONTEXTSCOPE callbackContext(&app);

    char                 szDir[cbTestPath];
    const char          *rgszAi[] = {"#1 4"};
    static const int16_t rgdxy[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
    PLANET              *lppl;
    FLEET               *lpfl;
    THING               *lpth;
    POINT16              pt;
    int16_t              ish;
    int16_t              idir;
    int16_t              dTravel;
    MINEFIELDTRAVELRESULT travel;

    for (idir = 0; idir < 4; idir++) {
        TEST_CASE_("direction %d,%d", rgdxy[idir][0], rgdxy[idir][1]);
        TEST_ASSERT(FStarsTestInit(app));
        TEST_ASSERT(FStarsTestDir("FTravelThroughMineFields_speed_bump", szDir, sizeof(szDir)));
        TEST_ASSERT(FStarsTestNewGame(app, szDir, 12345, rgszAi, 1));
        TEST_ASSERT(FStarsTestLoadHost(app));
        lppl = LpplStarsTestHomeworld(app, 0);
        TEST_ASSERT(lppl != NULL);
        for (ish = 0; ish < 16 && app.state.rglpshdef[0][ish].fFree; ish++) {
        }
        TEST_ASSERT(ish < 16);
        lpfl = LpflStarsTestAddFleet(app, 0, lppl->id, ish, 1);
        pt = lpfl->pt;
        SetFleetDest(app, lpfl, NULL, 0);
        lpfl->lpplord->rgord()[1].pt.x = pt.x + 81 * rgdxy[idir][0];
        lpfl->lpplord->rgord()[1].pt.y = pt.y + 81 * rgdxy[idir][1];
        lpth = LpthNew(app, 1, ithMinefield);
        lpth->pt().SetX(pt.x + 40 * rgdxy[idir][0]);
        lpth->pt().SetY(pt.y + 40 * rgdxy[idir][1]);
        lpth->thm().SetCMines(10000);
        lpth->thm().SetIType(mineSpeedBump);
        lpth->thm().SetGrbitPlr(1 << 1);

        dTravel = 81;
        travel = FTravelThroughMineFields(app, lpfl, dTravel, NULL);
        TEST_CHECK_(!travel.fSafe, "the fleet crossed the field");
        dTravel = *travel.dTravel;
        TEST_CHECK_(dTravel < 81, "the fleet travelled %d ly", dTravel);
    }
}

static std::int16_t iMineRoll;
static int cMineRolls;

static std::int16_t RollMineEncounter(APPSESSION &, std::int16_t cMax) {
    TEST_CHECK(cMax == 1000);
    cMineRolls++;
    return iMineRoll;
}

static void test_minefield_interval_limit_and_last_mines(void) {
#ifdef STARS_UI_SDL
    APPSESSION &app = ui::app;
#else
    APPSESSION &app = host::app;
#endif
    COMPATCALLBACKCONTEXTSCOPE callbackContext(&app);
    char szDir[cbTestPath];
    const char *rgszAi[] = {"#1 4"};

    TEST_ASSERT(FStarsTestInit(app));
    TEST_ASSERT(FStarsTestDir("minefield-intervals", szDir, sizeof(szDir)));
    TEST_ASSERT(FStarsTestNewGame(app, szDir, 12345, rgszAi, 1));
    TEST_ASSERT(FStarsTestLoadHost(app));
    while (app.state.cThing != 0) FreeLpth(app, app.state.lpThings);
    auto *lpfl = LpflFromId(app, 0);
    TEST_ASSERT(lpfl && lpfl->rgcsh[0] == 1);
    const POINT16 pt = lpfl->pt;
    SetFleetDest(app, lpfl, nullptr, 0);
    auto &ord = lpfl->lpplord->rgord()[1];
    ord.pt = pt;
    TEST_CHECK(FTravelThroughMineFields(app, lpfl, 81, nullptr).fSafe);
    ord.pt.x += 81;
    app.state.rgplr[1].rgAttr[rsMajorAdv] = raMines;
    auto &shdef = app.state.rglpshdef[0][0];
    shdef.grbitPlr &= ~2;

    auto addField = [&](std::int16_t dx) {
        auto *lpth = LpthNew(app, 1, ithMinefield);
        if (lpth) {
            lpth->pt().SetX(pt.x + dx);
            lpth->pt().SetY(pt.y);
            lpth->thm().SetCMines(4);
            lpth->thm().SetIType(mineSpeedBump);
        }
        return lpth;
    };
    for (const auto dx : {12, 20, 28, 36, 44, 52, 60, 68, 76, 4}) {
        TEST_ASSERT(addField(dx));
    }
    auto random = RandomIO();
    random.pfnRandom = RollMineEncounter;
    RANDOMIOSCOPE scope(random);
    iMineRoll = 999;
    cMineRolls = 0;
    const auto clear = FTravelThroughMineFields(app, lpfl, 81, nullptr);
    TEST_CHECK(clear.fSafe && clear.dTravel == 81 && app.state.cThing == 10);
    TEST_CHECK_(cMineRolls == 32, "checked %d ly inside the eight 4-ly intervals", cMineRolls);

    while (app.state.cThing != 0) FreeLpth(app, app.state.lpThings);
    auto *lpth = addField(20);
    TEST_ASSERT(lpth);
    const auto id = lpth->idFull();
    iMineRoll = 0;
    const auto hit = FTravelThroughMineFields(app, lpfl, 81, nullptr);
    TEST_CHECK(!hit.fSafe && hit.dTravel == 18);
    TEST_CHECK(!app.state.cThing && !LpthFromId(app, id));
    TEST_CHECK(!lpfl->fDead && lpfl->rgcsh[0] == 1 && (shdef.grbitPlr & 2));
}

static void test_packet_decays_during_launch_move(void) {
#ifdef STARS_UI_SDL
    APPSESSION &app = ui::app;
#else
    APPSESSION &app = host::app;
#endif
    COMPATCALLBACKCONTEXTSCOPE callbackContext(&app);
    char szDir[cbTestPath];

    TEST_ASSERT(FStarsTestInit(app));
    TEST_ASSERT(FStarsTestDir("packet-launch-decay", szDir, sizeof(szDir)));
    TEST_ASSERT(FStarsTestNewGame(app, szDir, 12345, nullptr, 0));
    TEST_ASSERT(FStarsTestLoadHost(app));
    while (app.state.cThing != 0) FreeLpth(app, app.state.lpThings);
    const auto *lppl = LpplStarsTestHomeworld(app, 0);
    TEST_ASSERT(lppl);
    const POINT16 pt = app.state.rgptPlan[lppl->id];
    const auto wtIron = lppl->rgwtMin[0];
    for (const auto wt : {0, 5, 20}) {
        auto *lpth = LpthNew(app, 0, ithMineralPacket);
        TEST_ASSERT(lpth);
        lpth->pt().SetX(pt.x + 100);
        lpth->pt().SetY(pt.y);
        lpth->thp().SetIdPlanet(lppl->id);
        lpth->thp().SetIWarp(3);
        lpth->thp().SetIDecayRate(decay10Pct);
        lpth->thp().SetRgwtMin(0, wt);
        const auto id = lpth->idFull();
        MoveThings(app, 1);
        TEST_CHECK(lppl->rgwtMin[0] == wtIron);
        lpth = LpthFromId(app, id);
        if (wt < 10) {
            TEST_CHECK(!lpth && !app.state.cThing);
        } else {
            TEST_ASSERT(lpth && app.state.cThing == 1);
            TEST_CHECK(lpth->thp().rgwtMin(0) == 10 && lpth->pt().x() == pt.x + 76 && lpth->pt().y() == pt.y);
        }
    }
}

// With a seed that does not select a course change, a trader sends no messages.
// It must still move when no retargeting message was selected this pass.
static void test_MoveThings_trader_without_retargeting_moves(void) {
#ifdef STARS_UI_SDL
    APPSESSION &app = ui::app;
#else
    APPSESSION &app = host::app;
#endif
    COMPATCALLBACKCONTEXTSCOPE callbackContext(&app);

    char szDir[cbTestPath];
    THING *lpth;

    TEST_ASSERT(FStarsTestInit(app));
    TEST_ASSERT(FStarsTestDir("MoveThings_trader", szDir, sizeof(szDir)));
    TEST_ASSERT(FStarsTestNewGame(app, szDir, 12345, NULL, 0));
    TEST_ASSERT(FStarsTestLoadHost(app));
    while (app.state.cThing != 0) FreeLpth(app, app.state.lpThings);
    lpth = LpthNew(app, 0, ithMysteryTrader);
    TEST_ASSERT(lpth != NULL);
    lpth->pt().Set({1200, 1200});
    lpth->tht().ptDest().Set({2000, 1200});
    lpth->tht().SetIWarp(9);
    PushRandom(app, 123456, 789012);
    TEST_ASSERT(Random(app, 25) != 0);
    PopRandom(app);
    PushRandom(app, 123456, 789012);
    MoveThings(app, 0);
    PopRandom(app);
    TEST_CHECK(lpth->pt().x() == 1281 && lpth->pt().y() == 1200);
    TEST_CHECK(lpth->tht().ptDest().x() == 2000 && lpth->tht().ptDest().y() == 1200);
}

static std::vector<std::pair<std::int16_t, MessageId>> rgPacketNotices;

static std::int16_t CapturePacketNotice(APPSESSION &, std::int16_t iplr, MessageId idm, MsgGoto, std::int16_t,
                                        std::int16_t, std::int16_t, std::int16_t, std::int16_t, std::int16_t, std::int16_t) {
    if (idm >= idmMineralPacketHasPermanentlyDefault && idm <= idmMineralPacketHas2)
        rgPacketNotices.emplace_back(iplr, idm);
    return 1;
}

static std::int16_t TerraformingRoll(APPSESSION &, std::int16_t c) {
    return c == 200 || c == 10 ? 0 : c - 1;
}

static void test_MoveThings_packet_terraform_notices(void) {
#ifdef STARS_UI_SDL
    APPSESSION &app = ui::app;
#else
    APPSESSION &app = host::app;
#endif
    COMPATCALLBACKCONTEXTSCOPE callbackContext(&app);
    char szDir[cbTestPath];

    TEST_ASSERT(FStarsTestInit(app));
    TEST_ASSERT(FStarsTestDir("packet-terraform-notices", szDir, sizeof(szDir)));
    const std::string szRace = std::string(szDir) + szDirSep + "human.r1";
    const char *rgszPlayer[] = {szRace.c_str()};
    TEST_ASSERT(FStarsTestNewGame(app, szDir, 12345, rgszPlayer, 1));
    TEST_ASSERT(FStarsTestLoadHost(app));
    auto *lppl = LpplStarsTestHomeworld(app, 1);
    TEST_ASSERT(lppl);
    SetRaceStat(&app.state.rgplr[0], rsMajorAdv, raMassAccel);
    std::ranges::fill(app.state.rgplr[0].rgTech, 26);
    app.state.rgplr[0].rgEnvVarMin[0] = 30;
    app.state.rgplr[0].rgEnvVar[0] = 50;
    lppl->fStarbase = false;
    lppl->cDefenses = 0;
    lppl->rgwtMin[3] = 100000;
    lppl->rgEnvVarOrig[0] = lppl->rgEnvVar[0] = 60;
    while (app.state.cThing != 0) FreeLpth(app, app.state.lpThings);
    auto *lpth = LpthNew(app, 0, ithMineralPacket);
    TEST_ASSERT(lpth);
    lpth->pt().Set(app.state.rgptPlan[lppl->id]);
    lpth->thp().SetIdPlanet(lppl->id);
    lpth->thp().SetIWarp(7);
    lpth->thp().SetRgwtMin(0, 100);
    lpth->thp().SetWtMax(100);

    RANDOMIO randomIO = RandomIO();
    randomIO.pfnRandom = TerraformingRoll;
    RANDOMIOSCOPE randomScope(randomIO);
    TURNIO turnIO = TurnIO();
    turnIO.pfnMessage = CapturePacketNotice;
    TURNIOSCOPE turnScope(turnIO);
    rgPacketNotices.clear();
    MoveThings(app, 0);

    TEST_CHECK(lppl->iPlayer == 1 && lppl->rgEnvVarOrig[0] == 59 && lppl->rgEnvVar[0] == 59);
    const std::vector<std::pair<std::int16_t, MessageId>> rgExpected = {
        {0, idmMineralPacketHasPermanentlyDefault}, {1, idmMineralPacketHasPermanentlyDefault2},
        {0, idmMineralPacketHas}, {1, idmMineralPacketHas2},
    };
    TEST_CHECK(rgPacketNotices == rgExpected);
}

TEST_LIST = {{"batch command iterates owned LF paths and stops on invalid names", test_BatchRun_games}, {"batch input preserves names and full file sizes", test_BatchInput_contract}, {"MoveThings trader without retargeting moves", test_MoveThings_trader_without_retargeting_moves},
             {"packet terraforming notifies the sender and the colony owner", test_MoveThings_packet_terraform_notices},
             {"conditional batch advances only the game with submitted orders", test_BatchRun_conditional_orders},
             {"definition filename survives logging and shared-buffer aliases", test_DefinitionFilename_logging},
             {"definition creation succeeds with logging and the command-line basename", test_DefinitionCreation_logging},
             {"generate one turn", test_generate_one_turn},
             {"generate backs up an unsubmitted turn", test_generate_backs_up_unsubmitted_turn},
             {"unreplayable orders abort generation and preserve the save family", test_generation_rejects_unreplayable_orders},
             {"orders read failure after validation is recoverable", test_verify_orders_read_failure},
             {"generation faults roll back the save family and allow retry", test_generation_faults_rollback},
             {"generate preserves full UTF-8 backup paths", test_generate_backup_path_capacity},
             {"backup directories preserve rotation names at the path boundary", test_backup_directory_names},
             {"pursuit retargets split fleets by battle plan and escort", test_pursuit_after_target_splits},
             {"MoveFleets caught pursuer keeps moving", test_MoveFleets_caught_pursuer_keeps_moving},
             {"FTravelThroughMineFields speed bump stops a fleet any direction", test_FTravelThroughMineFields_speed_bump_any_direction},
             {"eight crossing intervals and the last mines in a speed trap", test_minefield_interval_limit_and_last_mines},
             {"a post-production packet can decay before delivery", test_packet_decays_during_launch_move},
             {"turn command line handles switches, delimiters and invalid fields", test_command_line_switches},
             {NULL, NULL}};
