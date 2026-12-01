#include <SDL3/SDL.h>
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
#include <utility>
#include <variant>
#include <vector>
/* Real game/race I/O through the native portal or a portable chooser adapter. */
import stars.ui;
import stars.core;
import stars.errors;
import stars.win32;

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static BOOL fPassed, fRunning, fUsePortal, fUnexpectedMessageBox;
static BOOL fTypedChooserCancel;
static UINT_PTR idTimer;
static int cAlerts, cReplaceChoices;
static int cUnexpectedMessages;
#define CHECK(f) do { if (!(f)) { fprintf(stderr, "file workflow line %d: %s\n", __LINE__, #f); goto done; } } while (0)
static int cTypedGameOpens, cTypedUserRaceSaves, cTypedRaceOpens, cTypedLibraryRaceSaves, cTypedOrderSaves;

static win32::files::FILESELECTIONRESULT IChooseTypedWorkflowFile(HWND, const win32::files::FILESELECTIONREQUEST &request) {
    const char *pszFile;
    if (fTypedChooserCancel) return win32::files::FILESELECTIONCANCELLED{};
    if (request.mode == win32::files::FILESELECTIONMODE::open && request.rgFilters.size() == 1 &&
        request.rgFilters[0].szPattern == "*.m1") {
        pszFile = PszCompatEnvironment("STARS_TEST_GAME_PATH");
    } else if (request.mode == win32::files::FILESELECTIONMODE::open && !request.rgFilters.empty() &&
               (request.rgFilters[0].szPattern == "*.M*;*.HST;*.R*" || request.rgFilters[0].szPattern == "*.R*")) {
        cTypedGameOpens++;
        if (cTypedGameOpens == 1) return win32::files::FILESELECTIONCANCELLED{};
        pszFile = PszCompatEnvironment(cTypedGameOpens == 2 ? "STARS_TEST_GAME_PATH" : "STARS_TEST_RACE_PATH");
    } else if (request.mode == win32::files::FILESELECTIONMODE::save && request.rgFilters.size() == 1 &&
               request.rgFilters[0].szPattern == "*.R*" && request.szDefaultExtension == "r1" &&
               request.fRequireWritable) {
        cTypedUserRaceSaves++;
        if (cTypedUserRaceSaves == 1) return win32::files::FILESELECTIONCANCELLED{};
        pszFile = PszCompatEnvironment(cTypedUserRaceSaves == 2 ? "STARS_TEST_RACE_PATH" : "STARS_TEST_RACE_REPEAT_PATH");
    } else if (request.rgFilters.size() == 2 && request.rgFilters[0].szPattern == "*.r1;*.r2;*.r3" &&
               request.rgFilters[1].szPattern == "*.*" && request.mode == win32::files::FILESELECTIONMODE::open) {
        cTypedRaceOpens++;
        pszFile = PszCompatEnvironment(cTypedRaceOpens == 1 ? "STARS_TEST_RACE_REPEAT_PATH" : "STARS_TEST_RACE_PATH");
    } else if (request.rgFilters.size() == 2 && request.rgFilters[0].szPattern == "*.r1;*.r2;*.r3" &&
               request.rgFilters[1].szPattern == "*.*" && request.mode == win32::files::FILESELECTIONMODE::save &&
               request.szInitialPath == "Managed.r1") {
        cTypedLibraryRaceSaves++;
        pszFile = PszCompatEnvironment("STARS_TEST_RACE_EXPORT_PATH");
    } else if (request.mode == win32::files::FILESELECTIONMODE::open && request.rgFilters.size() == 3 &&
               request.rgFilters[0].szPattern == "*.ZIP;*.XY;*.M*;*.HST;*.R*") {
        pszFile = PszCompatEnvironment("STARS_TEST_RACE_PATH");
    } else if (request.mode == win32::files::FILESELECTIONMODE::save && request.rgFilters.size() == 2 &&
               request.rgFilters[0].szPattern == "*.x1" && request.szDefaultExtension == "x1") {
        cTypedOrderSaves++;
        if (cTypedOrderSaves == 1) return win32::files::FILESELECTIONCANCELLED{};
        pszFile = PszCompatEnvironment("STARS_TEST_EXPORT_CHOICE");
    } else {
        return win32::files::FILESELECTIONFAILURE{win32::files::FILESELECTIONERROR::backendFailure};
    }
    if (!pszFile) return win32::files::FILESELECTIONFAILURE{win32::files::FILESELECTIONERROR::backendFailure};
    return win32::files::FILESELECTIONSELECTED{pszFile, 0, false};
}

static const char *PszWorkflowFilename(const char *pszFile) {
    const char *pch = pszFile + strlen(pszFile);
    while (pch > pszFile && pch[-1] != '/' && pch[-1] != '\\') pch--;
    return pch;
}

static BOOL FEqualFiles(const char *pszLeft, const char *pszRight) {
    NATIVEFILE *pfLeft = PfOpenNativeFile(pszLeft, NATIVEFILEMODE::read), *pfRight = PfOpenNativeFile(pszRight, NATIVEFILEMODE::read);
    unsigned char rgbLeft[4096], rgbRight[4096];
    size_t cbLeft, cbRight;
    BOOL fEqual = pfLeft && pfRight;
    if (!fEqual) goto LDone;
    do {
        cbLeft = CReadNative(std::span{rgbLeft}, pfLeft);
        cbRight = CReadNative(std::span{rgbRight}, pfRight);
        if (cbLeft != cbRight || memcmp(rgbLeft, rgbRight, cbLeft)) { fEqual = 0; break; }
    } while (cbLeft != 0);
LDone:
    if (pfLeft) ICloseNativeFile(pfLeft);
    if (pfRight) ICloseNativeFile(pfRight);
    return fEqual;
}
static BOOL FCopyFile(const char *pszSource, const char *pszTarget) {
    NATIVEFILE *pfSource = PfOpenNativeFile(pszSource, NATIVEFILEMODE::read), *pfTarget = PfOpenNativeFile(pszTarget, NATIVEFILEMODE::writeTruncate);
    unsigned char rgb[4096];
    size_t cb;
    BOOL fCopied = pfSource && pfTarget;
    if (!fCopied) goto LDone;
    while ((cb = CReadNative(std::span{rgb}, pfSource)) != 0) {
        if (CWriteNative(std::span{rgb}.first(cb), pfTarget) != cb) { fCopied = 0; break; }
    }
    if (FNativeStreamError(pfSource)) fCopied = 0;
LDone:
    if (pfSource) ICloseNativeFile(pfSource);
    if (pfTarget && ICloseNativeFile(pfTarget) != 0) fCopied = 0;
    return fCopied;
}
int StarsTest_MessageBoxA(HWND, LPCSTR pszText, LPCSTR pszCaption, UINT type) {
    const char *pszExport = PszCompatEnvironment("STARS_TEST_EXPORT_EXPECTED");
    if ((type & win32::MB_YESNO) && pszExport && strstr(pszText, pszExport)) {
        if (!(type & win32::MB_DEFBUTTON2)) return win32::IDNO;
        return ++cReplaceChoices == 1 ? win32::IDNO : win32::IDYES;
    }
    fprintf(stderr, "Unexpected file workflow message box (%s): %s\n", pszCaption, pszText);
    fUnexpectedMessageBox = 1;
    return win32::IDCANCEL;
}
int16_t StarsTest_PromptPassword(APPSESSION &) { return 1; }
int16_t StarsTest_AlertSz(APPSESSION &, std::string_view sz, int16_t mbType) {
    (void)mbType; fprintf(stderr, "File workflow alert: %.*s\n", static_cast<int>(sz.size()), sz.data()); cAlerts++;
    return IDOK;
}
static void  FileWorkflow(HWND hwnd, UINT msg, UINT_PTR id, DWORD dwTime) {
    APPSESSION &app = AppCompatCallbackContext();

    HWND hwndDialog;
    HWND hwndParentSav;
    PLAYER plrSav;
    PLAYER plrManaged;
    char szRaceSav[sizeof(app.state.szRaceFile)];
    char szBaseSav[sizeof(app.state.szBase)];
    char szWorkSav[sizeof(app.state.szWork)];
    char szManagedRace[512];
    char szImportedRace[512];
    char szRaceOriginal[512];
    char szRaceLibrary[256];
    char szRaceBounded[512];
    const char *pszExport = PszCompatEnvironment("STARS_TEST_EXPORT_EXPECTED");
    const char *pszPreviousExport = PszCompatEnvironment("STARS_TEST_EXPORT_PREVIOUS");
    const char *pszManagedOrders = PszCompatEnvironment("STARS_TEST_MANAGED_ORDERS");
    const char *pszManagedTurn = PszCompatEnvironment("STARS_TEST_MANAGED_TURN");
    const char *pszExportFailure = PszCompatEnvironment("STARS_TEST_EXPORT_FAILURE_TARGET");
    std::optional<std::int64_t> cbRaceLibrary;
    std::optional<std::int64_t> cbExport;
    int16_t fSubmitSav;
    int16_t fStartupSav;
    int16_t fStartupLong;
    int16_t fSilentSav;
    int16_t fSilentLong;
    BOOL fGeneratedOversize;
    std::size_t cchRace;
    const char *pszRace = PszCompatEnvironment("STARS_TEST_RACE_PATH");
    const char *pszRaceRepeat = PszCompatEnvironment("STARS_TEST_RACE_REPEAT_PATH");
    int32_t lid;
    (void)hwnd; (void)msg; (void)dwTime;
    if (fRunning) {
        for (hwndDialog = win32::GetWindow(app.lpui->hwndTitle, win32::GW_HWNDFIRST); hwndDialog; hwndDialog = win32::GetWindow(hwndDialog, win32::GW_HWNDNEXT)) {
            if (hwndDialog->fDialog && hwndDialog->lpfnDlg == LibraryNameDlg && win32::IsWindowVisible(hwndDialog)) {
                ui::SendMessage(hwndDialog, win32::WM_COMMAND, IDOK, 0);
                return;
            }
        }
        return;
    }
    fRunning = 1;
    CHECK(pszRace && pszRaceRepeat && win32::IsWindow(app.lpui->hwndTitle));
    {
        win32::files::FILESELECTIONREQUEST request;
        win32::files::FILESELECTIONRESULT result;
        char szCwdBefore[512], szCwdAfter[512], szGameCanonical[512];
        const char *pszGame = PszCompatEnvironment("STARS_TEST_GAME_PATH");

        CHECK(pszGame && CchNativeCwd(std::span{szCwdBefore}));
        request.mode = win32::files::FILESELECTIONMODE::open;
        request.szInitialPath = pszGame;
        request.rgFilters.push_back({"Game files", "*.m1"});
        request.cbPathMax = 512;
        request.fMustExist = true;
        request.fChangeCurrentDirectory = false;
        result = win32::files::SelectFile(app.lpui->hwndTitle, request);
        CHECK(std::holds_alternative<win32::files::FILESELECTIONSELECTED>(result));
        const auto &selected = std::get<win32::files::FILESELECTIONSELECTED>(result);
        CHECK(CchCanonicalNativePath(pszGame, std::span{szGameCanonical}));
        CHECK(selected.szPath == szGameCanonical && selected.iFilter == 0 && !selected.fExtensionDifferent &&
              CchNativeCwd(std::span{szCwdAfter}) && strcmp(szCwdBefore, szCwdAfter) == 0);
        fTypedChooserCancel = 1;
        result = win32::files::SelectFile(app.lpui->hwndTitle, request);
        fTypedChooserCancel = 0;
        CHECK(std::holds_alternative<win32::files::FILESELECTIONCANCELLED>(result));
        puts("Typed file selection returns an owned path and distinct cancellation without changing CWD");
    }
    memcpy(szBaseSav, app.state.szBase, sizeof(szBaseSav));
    memcpy(szWorkSav, app.state.szWork, sizeof(szWorkSav));
    fStartupSav = app.state.ini.fStartupFile;
    fSilentSav = app.state.fFileErrSilent;
    app.state.ini.fStartupFile = 1;
    app.state.fFileErrSilent = 0;
    memset(app.state.szBase, 'a', sizeof(app.state.szBase) - 1);
    app.state.szBase[sizeof(app.state.szBase) - 1] = 0;
    fStartupLong = FOpenGame(app, app.lpui->hwndTitle, 0);
    fGeneratedOversize = strlen(app.state.szWork) >= 256;
    fSilentLong = app.state.fFileErrSilent;
    memcpy(app.state.szBase, szBaseSav, sizeof(szBaseSav));
    memcpy(app.state.szWork, szWorkSav, sizeof(szWorkSav));
    app.state.ini.fStartupFile = fStartupSav;
    app.state.fFileErrSilent = fSilentSav;
    CHECK(fStartupLong == 0 && fGeneratedOversize && fSilentLong == 0 && app.state.ini.fStartupFile == fStartupSav);
    puts("Overlong generated startup paths are rejected before the file-dialog copy");
    CHECK(FOpenGame(app, app.lpui->hwndTitle, 0) == 0 && win32::IsWindowVisible(app.lpui->hwndTitle) && win32::IsWindowEnabled(app.lpui->hwndTitle));
    CHECK(!(SDL_GetWindowFlags(app.lpui->hwndTitle->lpWindow.get()) & (SDL_WINDOW_HIDDEN | SDL_WINDOW_MINIMIZED | SDL_WINDOW_NOT_FOCUSABLE)));
    CHECK(FOpenGame(app, app.lpui->hwndTitle, 0) > 0 && app.state.game.lid != 0 && app.state.lpPlanets && app.state.idPlayer != iplrNone);
    lid = app.state.game.lid; plrSav = app.state.rgplr[app.state.idPlayer]; memcpy(szRaceSav, app.state.szRaceFile, sizeof(szRaceSav));
    hwndParentSav = app.lpui->hwndRaceParent; app.lpui->hwndRaceParent = app.lpui->hwndTitle;
    CHECK(!FSaveRace(app, {}, &plrSav) && memcmp(szRaceSav, app.state.szRaceFile, sizeof(szRaceSav)) == 0);
    CHECK(FSaveRace(app, {}, &plrSav));
    CHECK(app.state.szRaceFile[sizeof(app.state.szRaceFile) - 1] == 0 &&
          strncmp(app.state.szRaceFile, PszWorkflowFilename(pszRace), strlen(app.state.szRaceFile)) == 0);
    CHECK(FWasRaceFile(app, (char *)pszRace, 0) > 0);
    CHECK(CchSnprintf(std::span{szRaceOriginal, sizeof(szRaceOriginal)}, "%s.before-import", pszRace) > 0 &&
          FCopyFile(pszRace, szRaceOriginal));
    CHECK(FOpenGame(app, app.lpui->hwndTitle, 1) > 0 && app.state.szRaceFile[sizeof(app.state.szRaceFile) - 1] == 0);
    CHECK(CchSnprintf(std::span{szImportedRace, sizeof(szImportedRace)}, "%s%sRace Designs%srace-long-ΩΩΩΩ-native-filename.r1",
                      PszCompatEnvironment("STARS_SETTINGS_DIR"), szDirSep, szDirSep) > 0);
    CHECK(FWasRaceFile(app, szImportedRace, 0) > 0 && FEqualFiles(pszRace, szImportedRace) &&
          FEqualFiles(pszRace, szRaceOriginal));
    CHECK(FSaveRace(app, app.state.szRaceFile, &plrSav) && FWasRaceFile(app, (char *)pszRaceRepeat, 0) > 0);
    CHECK(IRaceChecksum(&app.state.vplr) == IRaceChecksum(&plrSav));
    CHECK(FSaveLibraryRace(app, app.lpui->hwndTitle, "Managed.r1", &plrSav));
    CHECK(CchSnprintf(std::span{szRaceLibrary, sizeof(szRaceLibrary)}, "%s%sRace Designs", PszCompatEnvironment("STARS_SETTINGS_DIR"), szDirSep) > 0);
    CHECK(CchSnprintf(std::span{szManagedRace, sizeof(szManagedRace)}, "%s%sManaged.r1", szRaceLibrary, szDirSep) > 0);
    CHECK(FWasRaceFile(app, szManagedRace, 0) > 0);
    CHECK((cbRaceLibrary = FNativeFileSize(szManagedRace)) && (*cbRaceLibrary) > 0);
    CHECK(FExportLibraryRace(app, app.lpui->hwndTitle, "Managed.r1", std::nullopt));
    CHECK(PszCompatEnvironment("STARS_TEST_RACE_EXPORT_PATH") &&
          FWasRaceFile(app, (char *)PszCompatEnvironment("STARS_TEST_RACE_EXPORT_PATH"), 0) > 0 &&
          FEqualFiles(szManagedRace, PszCompatEnvironment("STARS_TEST_RACE_EXPORT_PATH")));
    strcpy(app.state.szPassLast, "managed-pass");
    app.state.lSaltLast = LSaltFromSz(app.state.szPassLast);
    app.state.lSaltCur = app.state.lSaltLast;
    plrManaged = plrSav;
    plrManaged.lSalt = app.state.lSaltLast;
    CHECK(FSaveLibraryRace(app, app.lpui->hwndTitle, "Managed.r1", &plrManaged));
    CHECK(FLoadLibraryRace(app, app.lpui->hwndTitle, "Managed.r1"));
    CHECK(app.state.vplr.lSalt == app.state.lSaltLast && IRaceChecksum(&app.state.vplr) == IRaceChecksum(&plrManaged));
    CHECK(!FSaveLibraryRace(app, app.lpui->hwndTitle, "bad/name.r1", &plrManaged));
    CHECK(FWasRaceFile(app, szManagedRace, 0) > 0 && app.state.vplr.lSalt == app.state.lSaltLast);
    cchRace = strlen(pszRace);
    CHECK(cchRace < sizeof(szRaceBounded) &&
          CchSnprintf(std::span{szRaceBounded, sizeof(szRaceBounded)}, "%s-view-suffix", pszRace) > 0);
    CHECK(FImportLibraryRaceAs(app, app.lpui->hwndTitle, std::string_view{szRaceBounded, cchRace}, "Imported.r2"));
    CHECK(FImportLibraryRace(app, app.lpui->hwndTitle, std::nullopt));
    CHECK(fUsePortal || (cTypedGameOpens == 3 && cTypedUserRaceSaves == 3 && cTypedRaceOpens == 1 && cTypedLibraryRaceSaves == 1));
    CHECK(CchSnprintf(std::span{szManagedRace, sizeof(szManagedRace)}, "%s%sImported.r2", szRaceLibrary, szDirSep) > 0);
    CHECK((cbRaceLibrary = FNativeFileSize(szManagedRace)) && (*cbRaceLibrary) > 0 && FEqualFiles(pszRace, szManagedRace));
    CHECK(!FImportLibraryRaceAs(app, app.lpui->hwndTitle, pszRace, "imported.R2"));
    CHECK((cbRaceLibrary = FNativeFileSize(szManagedRace)) && (*cbRaceLibrary) > 0);
    CHECK(FLoadLibraryRace(app, app.lpui->hwndTitle, "Managed.r1"));
    CHECK(IRaceChecksum(&app.state.vplr) == IRaceChecksum(&plrManaged));
    fSubmitSav = app.state.gd.fSubmit;
    CHECK(pszExport && pszManagedOrders && pszManagedTurn && pszExportFailure && !FExportLibraryOrders(app, app.lpui->hwndTitle, std::nullopt));
    CHECK((fUsePortal || cTypedOrderSaves == 1) && cUnexpectedMessages == 0);
    CHECK(app.state.gd.fSubmit == fSubmitSav && app.state.game.lid == lid);
    CHECK(!(cbExport = FNativeFileSize((char *)pszManagedOrders)) && (cbExport = FNativeFileSize((char *)pszManagedTurn)));
    DirtyGame(app, 1);
    CHECK(pszPreviousExport && !FExportLibraryOrders(app, app.lpui->hwndTitle, std::nullopt));
    CHECK(cReplaceChoices == 1 && app.state.game.fDirty && app.state.gd.fSubmit == fSubmitSav && app.state.game.lid == lid);
    CHECK(FEqualFiles(pszExport, pszPreviousExport));
    CHECK(!(cbExport = FNativeFileSize((char *)pszManagedOrders)));
    CHECK(FExportLibraryOrders(app, app.lpui->hwndTitle, std::nullopt));
    CHECK(cReplaceChoices == 2 && !app.state.game.fDirty);
    CHECK(app.state.gd.fSubmit == fSubmitSav && app.state.game.lid == lid);
    CHECK((cbExport = FNativeFileSize((char *)pszExport)) && (*cbExport) > 0);
    CHECK(FEqualFiles(pszExport, pszManagedOrders));
    CHECK(!FExportLibraryOrders(app, app.lpui->hwndTitle, pszExportFailure));
    CHECK(app.state.gd.fSubmit == fSubmitSav && app.state.game.lid == lid &&
          (cbExport = FNativeFileSize((char *)pszExport)) && (*cbExport) > 0 &&
          (cbExport = FNativeFileSize((char *)pszManagedOrders)) && (*cbExport) > 0);
    CHECK(app.state.game.lid == lid && memcmp(&plrSav, &app.state.rgplr[app.state.idPlayer], sizeof(plrSav)) == 0);
    app.lpui->hwndRaceParent = hwndParentSav;
    fPassed = !fUnexpectedMessageBox && cAlerts == 1 && (fUsePortal || cTypedOrderSaves == 3);
done:
    win32::KillTimer(NULL, id);
    win32::PostQuitMessage(fPassed ? 0 : 92);
}
int16_t StarsTest_InitInstance(APPSESSION &app, int16_t nCmdShow) {
    int16_t fResult = InitInstance(app, nCmdShow);
    if (fResult) idTimer = win32::SetTimer(NULL, 0, 50, FileWorkflow);
    return fResult && idTimer ? fResult : 0;
}
int main(void) {
    char szCommand[] = "";
    int nResult;
    const char *pszBackend = PszCompatEnvironment("STARS_FILE_DIALOG_BACKEND");
    fUsePortal = pszBackend && std::string_view{pszBackend} == "portal";
    ALERTIO io_alertio;
    io_alertio.pfnAlertSz = StarsTest_AlertSz;
    ALERTIOSCOPE scope_alertio(io_alertio);
    PLAYERCHOICEIO io_playerchoiceio;
    io_playerchoiceio.pfnPromptPassword = StarsTest_PromptPassword;
    PLAYERCHOICEIOSCOPE scope_playerchoiceio(io_playerchoiceio);
    DESKTOPCHOICEIO io_desktopchoiceio;
    io_desktopchoiceio.pfnInitInstance = StarsTest_InitInstance;
    DESKTOPCHOICEIOSCOPE scope_desktopchoiceio(io_desktopchoiceio);
    COMPATCHOICEIO io_compatchoiceio;
    io_compatchoiceio.pfnMessageBoxA = StarsTest_MessageBoxA;
    COMPATCHOICEIOSCOPE scope_compatchoiceio(io_compatchoiceio);
    // The private portal serves the full sequence over D-Bus in portal mode.
    std::optional<COMPATCHOOSERIOSCOPE> scope_typedChooser;
    if (!fUsePortal) {
        COMPATCHOOSERIO io_typedChooser;
        io_typedChooser.pfnICompatChooseFile = IChooseTypedWorkflowFile;
        scope_typedChooser.emplace(io_typedChooser);
    }

    nResult = ui::WinMain(win32::GetModuleHandleA(NULL), NULL, szCommand, win32::SW_SHOWNORMAL);
    if (idTimer) win32::KillTimer(NULL, idTimer);
    StarsCompatProcessExit(); SDL_Quit();
    return nResult == 0 && fPassed ? 0 : 1;
}
