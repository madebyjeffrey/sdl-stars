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
#include "stars_test.h"
import stars.win32;
#include <SDL3/SDL_stdinc.h>
import stars.core;
import stars.ui;
import stars.errors;
#include <algorithm>
#include <array>
#include <string_view>
#include <string>
#include <utility>

static void TestNewGameTitleBounds(void) {
    APPSESSION &app = ui::app;
    COMPATCALLBACKCONTEXTSCOPE callbackContext(&app);
    HWND hwnd;
    TEST_ASSERT(FStarsTestInit(app));
    const std::array<std::string, 7> rgszBase = {std::string(33, 'a'), "short-Ω", std::string(31, 'b'),
        std::string(30, 'c') + "Ω", std::string(29, 'd') + "😀", std::string(255, 'e'), ""};
    for (const auto &szBase : rgszBase) {
        TEST_ASSERT(CchCopyUtf8(std::span{app.state.szBase}, szBase) >= 0);
        CchCopyUtf8(std::span{app.state.game.szName}, "Before");
        hwnd = ui::CreateDialog(app.lpui->hInst, win32::MAKEINTRESOURCE(IDD_NEW_GAME_1), nullptr, NewGameDlg, 0);
        TEST_ASSERT(hwnd);
        TEST_ASSERT(ui::SetWindowText(win32::GetDlgItem(hwnd, IDC_NEW_GAME_NAME), ""));
        const GDATA gdSav = app.state.gd;
        TEST_CHECK(NewGameDlg(hwnd, win32::WM_COMMAND, win32::MAKEWPARAM(IDC_NEXT, win32::BN_CLICKED), 0) == 1);
        const std::string szExpected = szBase.substr(0, CchUtf8Prefix(szBase, sizeof(app.state.game.szName) - 1));
        TEST_ASSERT_(std::string_view(app.state.game.szName) == szExpected, "fallback title [%s] exceeds or differs from [%s]", app.state.game.szName, szExpected.c_str());
        TEST_CHECK(FUtf8Valid(std::string_view(app.state.game.szName)));
        TEST_CHECK(std::memcmp(&app.state.gd, &gdSav, sizeof(gdSav)) == 0);
        TEST_CHECK(std::string_view(app.state.szBase) == szBase);
        TEST_CHECK(ui::DestroyWindow(hwnd));
    }
    for (const auto id : {IDC_NEXT, IDCANCEL}) {
        CchCopyUtf8(std::span{app.state.game.szName}, "Original");
        hwnd = ui::CreateDialog(app.lpui->hInst, win32::MAKEINTRESOURCE(IDD_NEW_GAME_1), nullptr, NewGameDlg, 0);
        TEST_ASSERT(hwnd);
        TEST_ASSERT(ui::SetWindowText(win32::GetDlgItem(hwnd, IDC_NEW_GAME_NAME), "Chosen-Ω"));
        TEST_CHECK(NewGameDlg(hwnd, win32::WM_COMMAND, win32::MAKEWPARAM(id, win32::BN_CLICKED), 0) == 1);
        TEST_CHECK(std::string_view(app.state.game.szName) == (id == IDCANCEL ? "Original" : "Chosen-Ω"));
        TEST_CHECK(ui::DestroyWindow(hwnd));
    }
    StarsCompatProcessExit();
}

static void TestTextBoundaries(void) {
    HWND hwnd, hwndEdit;
    WNDCLASSA wc = {};
    std::optional<std::size_t> cch;
    char sz[32];
    wc.lpfnWndProc = ui::DefWindowProc; wc.lpszClassName = "StarsNativeTitleProbe";
    wc.hInstance = win32::GetModuleHandleA(NULL); TEST_ASSERT(win32::RegisterClassA(&wc));
    hwnd = ui::CreateWindowEx(0, wc.lpszClassName, "Native title", win32::WS_OVERLAPPED, 0, 0, 200, 100, NULL, NULL, win32::GetModuleHandleA(NULL), NULL);
    TEST_ASSERT(hwnd);
    hwndEdit = ui::CreateWindowEx(0, "EDIT", "", win32::WS_CHILD, 0, 0, 180, 24, hwnd, NULL, win32::GetModuleHandleA(NULL), NULL);
    TEST_ASSERT(hwndEdit && ControlIO().pfnSetWindowText(hwndEdit, "\xc3\xa9\xe2\x82\xac"));
    const auto cchEmpty = CchGetUtf8WindowText(hwndEdit, std::span<char>{});
    TEST_CHECK(cchEmpty && *cchEmpty == 0);
    cch = CchGetUtf8WindowText(hwndEdit, std::span{sz});
    TEST_CHECK(cch && *cch == 5 && strcmp(sz, "\xc3\xa9\xe2\x82\xac") == 0);
    TEST_ASSERT(FSetNativeWindowTitle(hwnd, "caf\xc3\xa9-\xce\xa9"));
    TEST_CHECK(win32::GetWindowTextA(hwnd, sz, sizeof(sz)) == 8 && strcmp(sz, "caf\xc3\xa9-\xce\xa9") == 0);
    TEST_CHECK(ui::DestroyWindow(hwnd));
    StarsCompatProcessExit();
}

static void TestReturnToTitleFileFamily(void) {
    APPSESSION &app = ui::app;
    COMPATCALLBACKCONTEXTSCOPE callbackContext(&app);
    const std::array<std::pair<std::string_view, std::string_view>, 3> rgszCases = {{
        {"/tmp/dir.with.dot/game-\xce\xa9.m2", "/tmp/dir.with.dot/game-\xce\xa9"},
        {"/tmp/dir.with.dot/extensionless", "/tmp/dir.with.dot/extensionless"},
        {"/tmp/dir.with.dot/file.with.dots.h1", "/tmp/dir.with.dot/file.with.dots"},
    }};
    TEST_ASSERT(FStarsTestInit(app));
    TEST_ASSERT(InitMDIApp(app));
    TEST_ASSERT(InitInstance(app, win32::SW_HIDE));
    TEST_ASSERT(app.lpui->hwndFrame);
    app.state.idPlayer = iplrNone;
    app.state.game.fDirty = 0;
    app.state.gd.fTutorial = 0;
    for (const auto &[szPath, szExpected] : rgszCases) {
        TEST_ASSERT(CchCopyUtf8(std::span{app.state.szWork}, szPath) >= 0);
        CommandHandler(app, app.lpui->hwndFrame, IDM_FILE_RETURN_TO_TITLE);
        TEST_CHECK_(std::string_view(app.state.szBase) == szExpected, "base [%s] expected [%.*s]", app.state.szBase, static_cast<int>(szExpected.size()), szExpected.data());
    }
    StarsCompatProcessExit();
}
static INT_PTR idLibraryNameDialog;
static INT_PTR ProbeLibraryNameDialog(HINSTANCE hinst, LPCSTR pszTemplate, HWND hwndParent, DLGPROC lpfn, LPARAM lParam) {
    HWND hwnd;
    const auto rgchName = *reinterpret_cast<std::span<char, 256> *>(lParam);
    std::array<char, 256> rgchBefore;
    std::ranges::copy(rgchName, rgchBefore.begin());
    TEST_CHECK(std::string_view(rgchName.data()) == "Before");
    if (idLibraryNameDialog < 0) return idLibraryNameDialog;
    hwnd = ui::CreateDialog(hinst, pszTemplate, hwndParent, lpfn, lParam);
    TEST_CHECK(hwnd != nullptr);
    if (!hwnd) return -1;
    TEST_CHECK(std::string_view(rgchName.data()) == "Before");
    TEST_CHECK(ui::SetWindowText(win32::GetDlgItem(hwnd, IDC_EDIT1), "Choice-\xc3\xa9"));
    ui::SendMessage(hwnd, win32::WM_COMMAND, win32::MAKEWPARAM(idLibraryNameDialog > 0 ? IDOK : IDCANCEL, win32::BN_CLICKED), 0);
    if (idLibraryNameDialog > 0) {
        TEST_CHECK(std::string_view(rgchName.data()) == "Choice-\xc3\xa9");
        TEST_CHECK(std::equal(rgchName.begin() + 10, rgchName.end(), rgchBefore.begin() + 10));
    } else TEST_CHECK(std::ranges::equal(rgchName, rgchBefore));
    ui::DestroyWindow(hwnd);
    return idLibraryNameDialog;
}

static void TestLibraryNameDialog(void) {
    APPSESSION &app = ui::app;
    COMPATCALLBACKCONTEXTSCOPE callbackContext(&app);
    char szDir[cbTestPath];
    TEST_ASSERT(FStarsTestInit(app));
    TEST_ASSERT(FStarsTestDir("library_name_dialog", szDir, sizeof(szDir)));
    TEST_ASSERT(SDL_SetEnvironmentVariable(SDL_GetEnvironment(), "STARS_LIBRARY_DIR", szDir, true));
    CONTROLIO control;
    control.pfnDialogBox = ProbeLibraryNameDialog;
    CONTROLIOSCOPE controlScope(control);
    idLibraryNameDialog = 0;
    TEST_CHECK(!FChooseSeparateCopyName(app, nullptr, "Before"));
    idLibraryNameDialog = 1;
    TEST_CHECK(FChooseSeparateCopyName(app, nullptr, "Before"));
    idLibraryNameDialog = -1;
    TEST_CHECK(!FChooseSeparateCopyName(app, nullptr, "Before"));
    StarsCompatProcessExit();
}

static std::string szPlanetTitleName, szPlanetTitleCaptured;
static PLANETNAMERESULT PszPlanetTitleName(APPSESSION &app, std::int16_t id) {
    PLANETNAMERESULT szResult{};
    TEST_CHECK(id == 0);
    CchCopyUtf8(std::span{app.state.szWork}, szPlanetTitleName);
    szResult.cch = CchCopyUtf8Prefix(std::span{szResult.rgch}, app.state.szWork);
    return szResult;
}
static std::int16_t CchPlanetTitlePrefix(APPSESSION &, StringId id, std::span<char> out) {
    TEST_CHECK(id == idsPlanet2);
    return static_cast<std::int16_t>(CchCopyUtf8(out, "Planet "));
}
static std::array<char, cchCatalogText> SzPlanetTitleCatalog(APPSESSION &, StringId id) {
    TEST_CHECK(id == idsPlanetView);
    std::array<char, cchCatalogText> sz{};
    CchCopyUtf8(std::span{sz}, "Planet View");
    return sz;
}
static BOOL CapturePlanetTitle(HWND hwnd, const char *psz) {
    TEST_CHECK(!hwnd);
    szPlanetTitleCaptured = psz;
    return 1;
}
static void TestPlanetTitleCapacity(void) {
    APPSESSION &app = ui::app;
    COMPATCALLBACKCONTEXTSCOPE callbackContext(&app);
    TEXTIO text;
    text.pfnPlanetName = PszPlanetTitleName;
    text.pfnCchGetString = CchPlanetTitlePrefix;
    text.pfnCompressed = SzPlanetTitleCatalog;
    TEXTIOSCOPE textScope(text);
    CONTROLIO control;
    control.pfnSetWindowText = CapturePlanetTitle;
    CONTROLIOSCOPE controlScope(control);
    app.state.sel.grobj = grobjPlanet;
    app.state.sel.pl.id = 0;
    for (const auto &sz : {std::string("Alba"), std::string(29, 'A') + "\xc3\xa9", std::string(359, 'Z')}) {
        szPlanetTitleName = sz;
        SetPlanetTitleBar(app, nullptr);
        TEST_CHECK(szPlanetTitleCaptured == "Planet " + sz);
        TEST_CHECK(std::string_view(app.state.szWork) == sz);
        TEST_CHECK(FUtf8Valid(szPlanetTitleCaptured));
    }
    app.state.sel.grobj = grobjNone;
    SetPlanetTitleBar(app, nullptr);
    TEST_CHECK(szPlanetTitleCaptured == "Planet View");
}

static int dxScannerLabel;
static bool fLongScannerCatalog;
static BOOL ScannerLabelRect(HWND, RECT *prc) { *prc = {0, 0, dxScannerLabel, 160}; return 1; }
static std::int16_t ScannerLabelCatalog(APPSESSION &app, StringId ids, std::span<char> out) {
    if (fLongScannerCatalog) {
        TEST_CHECK(ids == idsLightYears || ids == idsFrom);
        return static_cast<std::int16_t>(CchCopyUtf8(out, std::string(255, ids == idsFrom ? 'F' : 'L')));
    }
    return CchGetString(app, ids, out);
}
static void TestScannerLocationLabel(void) {
    APPSESSION &app = ui::app;
    COMPATCALLBACKCONTEXTSCOPE callbackContext(&app);
    HDC hscreen, hdc, hdcExpected;
    HBITMAP hbm, hbmExpected;
    HGDIOBJ hbmSav, hbmExpectedSav, hfontSav;
    RECT rcClip;
    bool fSame;
    char szCaption[] = "";
    SBAR sbar{};
    TEST_ASSERT(FStarsTestInit(app));
    TEST_ASSERT(FGetSystemColors(app));
    hscreen = win32::GetDC(nullptr);
    TEST_ASSERT(hscreen);
    hdc = win32::CreateCompatibleDC(hscreen); hdcExpected = win32::CreateCompatibleDC(hscreen);
    hbm = win32::CreateCompatibleBitmap(hscreen, 8192, 160); hbmExpected = win32::CreateCompatibleBitmap(hscreen, 8192, 160);
    TEST_ASSERT(hdc && hdcExpected && hbm && hbmExpected);
    hbmSav = win32::SelectObject(hdc, hbm); hbmExpectedSav = win32::SelectObject(hdcExpected, hbmExpected);
    hfontSav = win32::SelectObject(hdcExpected, app.lpui->rghfontArial8[1]);
    win32::SetTextColor(hdcExpected, app.lpui->crButtonText);
    win32::SetBkColor(hdcExpected, app.lpui->crButtonFace);
    win32::SetBkMode(hdcExpected, win32::TRANSPARENT);
    app.lpui->dySBar = 64;
    app.state.sel.grobj = grobjPlanet; app.state.sel.id = 0; app.state.sel.pt = {3, 4};
    sbar.psz = szCaption;
    CONTROLIO control;
    control.pfnGetClientRect = ScannerLabelRect;
    CONTROLIOSCOPE controlScope(control);
    TEXTIO text;
    text.pfnPlanetName = PszPlanetTitleName;
    text.pfnCchGetString = ScannerLabelCatalog;
    TEXTIOSCOPE textScope(text);
    for (const auto dx : {8192, 300}) {
        dxScannerLabel = dx;
        for (const auto &sz : {std::string("Alba"), std::string(29, 'P') + "Ω", std::string(99, 'Q'), std::string(357, 'Z') + "Ω"}) {
            szPlanetTitleName = sz;
            DrawScannerSBar(app, hdc, nullptr, &sbar, 0);
            const std::string szExpected = std::string("5.0 ") + (dx >= 350 ? "light years" : "ly") + " from " + sz;
            rcClip = {6, 134, dx - 6, 154};
            TEST_ASSERT(win32::FillRect(hdcExpected, &rcClip, app.lpui->hbrButtonFace));
            TEST_ASSERT(win32::ExtTextOutA(hdcExpected, 7, 134, win32::ETO_CLIPPED, &rcClip, szExpected.c_str(), static_cast<UINT>(szExpected.size()), nullptr));
            fSame = true;
            for (int y = rcClip.top; y < rcClip.bottom; ++y)
                for (int x = rcClip.left; x < rcClip.right; ++x)
                    if (win32::GetPixel(hdc, x, y) != win32::GetPixel(hdcExpected, x, y)) fSame = false;
            TEST_CHECK_(fSame, "scanner location label differs at width %d, name bytes %zu", dx, sz.size());
        }
    }
    dxScannerLabel = 8192; fLongScannerCatalog = true;
    szPlanetTitleName = std::string(357, 'Z') + "Ω";
    DrawScannerSBar(app, hdc, nullptr, &sbar, 0);
    const std::string szExpected = "5.0 " + std::string(255, 'L') + std::string(255, 'F') + szPlanetTitleName;
    rcClip = {6, 134, dxScannerLabel - 6, 154};
    TEST_ASSERT(win32::FillRect(hdcExpected, &rcClip, app.lpui->hbrButtonFace));
    TEST_ASSERT(win32::ExtTextOutA(hdcExpected, 7, 134, win32::ETO_CLIPPED, &rcClip, szExpected.c_str(), static_cast<UINT>(szExpected.size()), nullptr));
    fSame = true;
    for (int y = rcClip.top; y < rcClip.bottom; ++y)
        for (int x = rcClip.left; x < rcClip.right; ++x)
            if (win32::GetPixel(hdc, x, y) != win32::GetPixel(hdcExpected, x, y)) fSame = false;
    TEST_CHECK(fSame);
    win32::SelectObject(hdcExpected, hfontSav);
    win32::SelectObject(hdc, hbmSav); win32::SelectObject(hdcExpected, hbmExpectedSav);
    TEST_CHECK(win32::DeleteObject(hbm) && win32::DeleteObject(hbmExpected));
    TEST_CHECK(win32::DeleteDC(hdc) && win32::DeleteDC(hdcExpected));
    TEST_CHECK(win32::ReleaseDC(nullptr, hscreen));
    StarsCompatProcessExit();
}

static BOOL ProbeCaptionRect(HWND, RECT *prc) { *prc = {0, 0, 480, 120}; return 1; }
static BOOL ProbeCaptionPosition(HWND, HWND, int, int, int, int, UINT) { return 1; }
static void TestMineralAndTutorialText(void) {
    APPSESSION &app = ui::app;
    COMPATCALLBACKCONTEXTSCOPE callbackContext(&app);
    TEST_ASSERT(FStarsTestInit(app));
    CONTROLIO control;
    control.pfnGetClientRect = ProbeCaptionRect;
    control.pfnSetWindowPos = ProbeCaptionPosition;
    CONTROLIOSCOPE controlScope(control);
    TEXTIO text;
    text.pfnPlanetName = PszPlanetTitleName;
    TEXTIOSCOPE textScope(text);
    const auto selSav = app.state.sel;
    app.state.sel.scan.grobj = grobjPlanet;
    app.state.sel.scan.idpl = 0;
    for (const auto &sz : {std::string("Alba"), std::string(29, 'P') + "\xc3\xa9"}) {
        szPlanetTitleName = sz;
        SetMineralTitleBar(app, nullptr);
        TEST_CHECK(std::string_view(app.lpui->szMineralTitle) == sz + " Summary");
        TEST_CHECK(std::string_view(app.state.szWork) == sz + " Summary");
    }
    FLEET fl{};
    FLEET *rgpfl[] = {&fl, nullptr};
    auto szFleet = std::to_array("FFFFFFFFFFFFFFFFFFFFFFFFFFFFF\xc3\xa9");
    const auto rglpflSav = app.state.rglpfl;
    const auto cFleetSav = app.state.cFleet;
    const auto idPlayerSav = app.state.idPlayer;
    fl.lpszName = szFleet.data();
    app.state.rglpfl = rgpfl; app.state.cFleet = 1; app.state.idPlayer = 0;
    app.state.sel.scan.grobj = grobjFleet; app.state.sel.scan.ifl = 0;
    SetMineralTitleBar(app, nullptr);
    TEST_CHECK(std::string_view(app.lpui->szMineralTitle) == std::string(szFleet.data()) + " Summary");
    app.state.rglpfl = rglpflSav; app.state.cFleet = cFleetSav;
    THING th{};
    const auto lpthSav = app.state.lpThings;
    const auto cThingSav = app.state.cThing;
    th.SetIth(ithWormhole);
    app.state.lpThings = &th; app.state.cThing = 1;
    app.state.sel.scan.grobj = grobjThing; app.state.sel.scan.ith = 0;
    SetMineralTitleBar(app, nullptr);
    TEST_CHECK(std::string_view(app.lpui->szMineralTitle) == "Wormhole Summary");
    app.state.lpThings = lpthSav; app.state.cThing = cThingSav;
    app.state.sel = selSav; app.state.idPlayer = idPlayerSav;
    const auto zipSav = app.state.vrgZip[0];
    const auto tutorSav = app.state.tutor;
    app.state.tutor.fAutoComplete = 1;
    std::fill(std::begin(app.state.vrgZip[0].szName), std::end(app.state.vrgZip[0].szName), 'q');
    for (int i = 0; i < 5; i++) app.state.vrgZip[0].txp.rgia[i].SetCQuan(100 + i);
    TEST_CHECK(FCheckZip(app, 0, std::span<const ITEMACTION, 5>{rgiaUnloadAllCol}, idsDropcol));
    TEST_CHECK(app.state.vrgZip[0].fValid && std::string_view(app.state.vrgZip[0].szName) == "DropCol");
    for (int i = 0; i < 5; i++) {
        TEST_CHECK(app.state.vrgZip[0].txp.rgia[i].iAction() == rgiaUnloadAllCol[i].iAction());
        TEST_CHECK(app.state.vrgZip[0].txp.rgia[i].cQuan() == 100 + i);
        TEST_CHECK(app.state.vrgZip[0].szName[8 + i] == 'q');
    }
    app.state.vrgZip[0] = zipSav; app.state.tutor = tutorSav;
    StarsCompatProcessExit();
}

static std::string szRawMessageCaptured;
static BOOL CaptureRawMessage(HWND, const char *psz) { szRawMessageCaptured = psz; return 1; }
static void TestRawMessageDisplay(void) {
    APPSESSION &app = ui::app;
    COMPATCALLBACKCONTEXTSCOPE callbackContext(&app);
    WNDCLASSA wc{};
    HWND hwnd;
    std::array<std::uint8_t, 2048> rgbText;
    std::string szBody, szExpected;
    TEST_ASSERT(FStarsTestInit(app));
    wc.lpfnWndProc = ui::DefWindowProc; wc.lpszClassName = "StarsRawMessageProbe";
    wc.hInstance = win32::GetModuleHandleA(nullptr); TEST_ASSERT(win32::RegisterClassA(&wc));
    hwnd = ui::CreateWindowEx(0, wc.lpszClassName, "Message", win32::WS_OVERLAPPED, 0, 0, 200, 100, nullptr, nullptr, wc.hInstance, nullptr);
    TEST_ASSERT(hwnd);
    for (int i = 0; i < 500; i++) szBody += "\xc3\xa9";
    CchCopyUtf8Prefix(std::span{app.state.rgplr[0].szNames}, "Senders-\xc3\xa9");
    CchCopyUtf8Prefix(std::span{app.state.rgplr[1].szNames}, "Receivers-\xce\xa9");
    CchCopyUtf8Prefix(std::span{app.state.rgplr[0].szName}, "Sender");
    CchCopyUtf8Prefix(std::span{app.state.rgplr[1].szName}, "Receiver");
    szExpected = "From:  " + std::string(PszPlayerName(app, 0, 1, 1, 1, 0, nullptr).data()) + "\r\nTo:  " + PszPlayerName(app, 1, 1, 1, 1, 0, nullptr).data() + "\r\n" + szBody;
    MSGPLR *lpmp = LpmsgplrAlloc(app, sizeof(MSGPLR) + szBody.size() + 1);
    lpmp->iPlrFrom = 0; lpmp->iPlrTo = 2; lpmp->cLen = -1001; lpmp->lpmsgplrNext = nullptr;
    TEST_ASSERT(CchCopyUtf8(std::span{reinterpret_cast<char *>(lpmp->rgbMsg()), szBody.size() + 1}, szBody) == 1000);
    const auto lpbSav = app.lpui->lpb2k;
    rgbText.fill(0x5a); app.lpui->lpb2k = rgbText.data();
    app.state.vlpmsgplrIn = lpmp; app.state.cMsg = 0; app.state.iMsgCur = 0; app.state.gd.fSendMsgMode = 0;
    app.lpui->szMsgTitle[0] = 0; app.lpui->rcMsgTitle = {0, 0, 100, 20}; app.lpui->rcMsgText = {0, 20, 20, 30};
    CONTROLIO control;
    control.pfnSetWindowText = CaptureRawMessage; control.pfnSetWindowPos = ProbeCaptionPosition;
    CONTROLIOSCOPE controlScope(control);
    win32::InvalidateRect(hwnd, nullptr, 1);
    MessageWndProc(hwnd, win32::WM_PAINT, 0, 0);
    TEST_CHECK(szRawMessageCaptured == szExpected);
    TEST_CHECK(std::string_view(reinterpret_cast<char *>(rgbText.data())) == szExpected);
    TEST_CHECK(std::all_of(rgbText.begin() + szExpected.size() + 1, rgbText.end(), [](std::uint8_t b) { return b == 0x5a; }));
    app.lpui->lpb2k = lpbSav; app.state.vlpmsgplrIn = nullptr;
    TEST_CHECK(ui::DestroyWindow(hwnd));
    StarsCompatProcessExit();
}

static void TestShipCloneNameBounds(void) {
    APPSESSION &app = ui::app;
    COMPATCALLBACKCONTEXTSCOPE callbackContext(&app);
    struct CASE { std::string_view szBefore, szAfter; };
    const CASE rgCases[] = {
        {"", " (2)"}, {")", ") (2)"}, {"1)", "1) (2)"}, {"(2)", "(3)"},
        {"Scout", "Scout (2)"}, {"Scout (2)", "Scout (3)"}, {"Scout (9)", "Scout (0)"},
        {"Scout (A)", "Scout (A) (2)"}, {"\xc3\xa9)", "\xc3\xa9) (2)"}
    };
    TEST_ASSERT(FStarsTestInit(app));
    for (const auto &cs : rgCases) {
        std::array<char, 32> rgchName;
        rgchName.fill('q');
        TEST_ASSERT(CchCopyUtf8(std::span{rgchName}, cs.szBefore) >= 0);
        MakeNewName(app, std::span<char, 32>{rgchName});
        TEST_CHECK(std::string_view(rgchName.data()) == cs.szAfter);
        TEST_MSG("before [%.*s], expected [%.*s], got [%s]", static_cast<int>(cs.szBefore.size()), cs.szBefore.data(),
                 static_cast<int>(cs.szAfter.size()), cs.szAfter.data(), rgchName.data());
        TEST_CHECK(FUtf8Valid(std::string_view(rgchName.data())));
        TEST_CHECK(std::all_of(rgchName.begin() + std::max(cs.szBefore.size(), cs.szAfter.size()) + 1,
                               rgchName.end(), [](char ch) { return ch == 'q'; }));
    }
    std::array<char, 32> rgchUnterminated;
    rgchUnterminated.fill('q');
    MakeNewName(app, std::span<char, 32>{rgchUnterminated});
    TEST_CHECK(std::all_of(rgchUnterminated.begin(), rgchUnterminated.end(), [](char ch) { return ch == 'q'; }));
    struct {
        std::array<char, 2> rgchBefore;
        std::array<char, 32> rgchName;
        std::array<char, 2> rgchAfter;
    } storage{{'(', '9'}, {')', 0}, {'x', 'y'}};
    MakeNewName(app, std::span<char, 32>{storage.rgchName});
    TEST_CHECK(std::string_view(storage.rgchName.data()) == ") (2)");
    TEST_CHECK(storage.rgchBefore[0] == '(' && storage.rgchBefore[1] == '9');
    TEST_CHECK(storage.rgchAfter[0] == 'x' && storage.rgchAfter[1] == 'y');
    StarsCompatProcessExit();
}

static void TestTextFitViews(void) {
    APPSESSION &app = ui::app;
    COMPATCALLBACKCONTEXTSCOPE callbackContext(&app);
    WNDCLASSA wc{};
    HWND hwnd, hwndSav;
    HDC hdc;
    HGDIOBJ hfontSav;
    std::int16_t dxOne, dxTwo;
    std::array<char, 12> rgch;
    TEST_ASSERT(FStarsTestInit(app));
    wc.lpfnWndProc = ui::DefWindowProc; wc.lpszClassName = "StarsTextFitProbe";
    wc.hInstance = win32::GetModuleHandleA(nullptr); TEST_ASSERT(win32::RegisterClassA(&wc));
    hwnd = ui::CreateWindowEx(0, wc.lpszClassName, "Text fit", win32::WS_OVERLAPPED, 0, 0, 200, 100, nullptr, nullptr, wc.hInstance, nullptr);
    TEST_ASSERT(hwnd);
    hwndSav = app.lpui->hwndFrame; app.lpui->hwndFrame = hwnd;
    hdc = win32::GetDC(hwnd); TEST_ASSERT(hdc);
    hfontSav = win32::SelectObject(hdc, app.lpui->rghfontArial8[0]);
    dxOne = LOWORD(GetTextExtent(hdc, "\xc3\xa9", 2));
    dxTwo = LOWORD(GetTextExtent(hdc, "\xc3\xa9\xc3\xa9", 4));
    win32::SelectObject(hdc, hfontSav); win32::ReleaseDC(hwnd, hdc);
    TEST_ASSERT(dxOne > 0 && dxTwo > dxOne);
    rgch.fill('q'); CchCopyUtf8(std::span{rgch}, "\xc3\xa9\xc3\xa9");
    TEST_CHECK(FStringFitsScreen(app, std::span{rgch}.first(5), dxTwo));
    TEST_CHECK(std::string_view(rgch.data()) == "\xc3\xa9\xc3\xa9");
    TEST_CHECK(!FStringFitsScreen(app, std::span{rgch}.first(5), dxOne));
    TEST_CHECK(std::string_view(rgch.data()) == "\xc3\xa9");
    TEST_CHECK(std::all_of(rgch.begin() + 5, rgch.end(), [](char ch) { return ch == 'q'; }));
    rgch[0] = 0;
    TEST_CHECK(FStringFitsScreen(app, std::span{rgch}.first(1), 0));
    rgch.fill('q'); rgch[3] = 0;
    win32::SetLastError(win32::ERROR_ACCESS_DENIED);
    TEST_CHECK(!FStringFitsScreen(app, std::span{rgch}.first(3), dxOne));
    TEST_CHECK(win32::GetLastError() == win32::ERROR_ACCESS_DENIED);
    TEST_CHECK(!FStringFitsScreen(app, {}, dxOne));
    TEST_CHECK(win32::GetLastError() == win32::ERROR_ACCESS_DENIED);
    TEST_CHECK(rgch[0] == 'q' && rgch[1] == 'q' && rgch[2] == 'q' && rgch[3] == 0);
    TEST_CHECK(std::all_of(rgch.begin() + 4, rgch.end(), [](char ch) { return ch == 'q'; }));
    app.lpui->hwndFrame = hwndSav;
    TEST_CHECK(ui::DestroyWindow(hwnd));
    StarsCompatProcessExit();
}

static void TestTutorialFragmentSpan(void) {
    APPSESSION &app = ui::app;
    COMPATCALLBACKCONTEXTSCOPE callbackContext(&app);
    std::array<char, 256> rgch;
    std::array<char, 1> rgchShort;
    std::array<char, 6> rgchCached = {'c', 'a', 'c', 'h', 'e', 0};
    TEST_ASSERT(FStarsTestInit(app));
    app.lpui->iLastTutGet = -1;
    for (std::uint16_t idt = 0; idt < 640; idt++) {
        rgch.fill(static_cast<char>(0x5a));
        const auto cch = CchTutorString(app, std::span{rgch}, static_cast<TutorId>(idt));
        TEST_ASSERT(cch);
        TEST_CHECK(*cch < rgch.size());
        TEST_CHECK(rgch[*cch] == 0);
    }
    rgchShort[0] = 'q';
    TEST_CHECK(!CchTutorString(app, std::span{rgchShort}, idtWelcomeStarsTutorialWillGuideThrough36));
    TEST_CHECK(rgchShort[0] == 0);
    TEST_CHECK(!CchTutorString(app, {}, idtWelcomeStarsTutorialWillGuideThrough36));
    app.lpui->iLastTutGet = idtWelcomeStarsTutorialWillGuideThrough36;
    TEST_CHECK(CchTutorString(app, std::span{rgchCached}, idtWelcomeStarsTutorialWillGuideThrough36) == 5);
    StarsCompatProcessExit();
}

static std::string szSavedFormat;
static BOOL WriteSavePreference(LPCSTR section, LPCSTR key, LPCSTR value, LPCSTR) {
    if (std::string_view(section) != "Files" || std::string_view(key) != "SaveFormat") return 0;
    szSavedFormat = value; return 1;
}
static DWORD ReadSavePreference(LPCSTR section, LPCSTR key, LPCSTR fallback, LPSTR out, DWORD size, LPCSTR) {
    const auto text = std::string_view(section) == "Files" && std::string_view(key) == "SaveFormat" ? std::string_view(szSavedFormat) : std::string_view(fallback);
    const auto count = CchCopyUtf8(std::span(out, static_cast<std::size_t>(size)), text);
    return count < 0 ? 0 : static_cast<DWORD>(count);
}
static void TestSaveFormatPreference() {
    APPSESSION &app = ui::app;
    COMPATCALLBACKCONTEXTSCOPE callbackContext(&app);
    TEST_ASSERT(FStarsTestInit(app));
    TEST_ASSERT(InitMDIApp(app));
    TEST_ASSERT(InitInstance(app, win32::SW_HIDE));
    PROFILETEXTIO io; io.pfnWriteString = WriteSavePreference; io.pfnReadString = ReadSavePreference;
    PROFILETEXTIOSCOPE profiles(io);
    for (int i = 0; i < 3; i++) {
        CommandHandler(app, app.lpui->hwndFrame, IDM_SAVE_FORMAT_BINARY + i);
        TEST_CHECK(app.state.saveFormat == static_cast<SAVEFORMAT>(i));
        app.state.saveFormat = SAVEFORMAT::binary;
        ReadIniSettings(app);
        TEST_CHECK(app.state.saveFormat == static_cast<SAVEFORMAT>(i));
    }
    TEST_CHECK(ParseCmdLine(app, "--save-format=json").fValid && app.state.saveFormat == SAVEFORMAT::json);
    TEST_CHECK(szSavedFormat == "cbor");
    app.state.saveFormat = SAVEFORMAT::binary;
    StarsCompatProcessExit();
}

TEST_LIST = {{"save-format menu persists a preference and permits CLI override", TestSaveFormatPreference},
             {"scanner location label renders complete text within source capacities", TestScannerLocationLabel},
             {"new-game blank title fits its field and preserves the complete basename", TestNewGameTitleBounds},
             {"text fitting preserves exact glyph limits and UTF-8 field tails", TestTextFitViews},
             {"tutorial fragment decoding stays within caller spans", TestTutorialFragmentSpan},
             {"ship clone suffix handles empty and short UTF-8 names within its field", TestShipCloneNameBounds},
             {"raw player message paints its full UTF-8 byte budget within the display buffer", TestRawMessageDisplay},
             {"mineral captions and tutorial preset keep complete text and field widths", TestMineralAndTutorialText},
             {"planet title retains complete UTF-8 names beyond its former local buffer", TestPlanetTitleCapacity}, {"library-name dialog preserves accepted text and cancelled storage", TestLibraryNameDialog},
             {"native path captions and UTF-8 password fields", TestTextBoundaries},
             {"returning to title retains the complete current file family", TestReturnToTitleFileFamily},
             {NULL, NULL}};
