/* Exercise the real SDK bridge without opening an interactive system dialog. */
#include <windows.h>
#include <cderr.h>
#include <commdlg.h>
#include <stdio.h>
#include <string.h>
#include "filedialog_windows_bridge.h"

using namespace win32::files;

#define CHECK(f) do { if (!(f)) { fprintf(stderr, "line %d: %s\n", __LINE__, #f); return 1; } } while (0)
static int fSaveExpected, iAction, cCalls, fBad;
static DWORD dwError;

static BOOL FakeChooser(OPENFILENAMEW *lpof, int fSave) {
    const wchar_t *pwsz;

    cCalls++;
    if (fSave != fSaveExpected || lpof->hwndOwner != reinterpret_cast<HWND>(static_cast<UINT_PTR>(123)) ||
        wcscmp(lpof->lpstrTitle, L"Open \x00e9") != 0 ||
        wcscmp(lpof->lpstrInitialDir, L"C:/\x03a9") != 0 ||
        wcscmp(lpof->lpstrFile, L"\x03a9.m1") != 0 || lpof->nFilterIndex != 2 ||
        !(lpof->Flags & OFN_NOCHANGEDIR) || (lpof->Flags & OFN_OVERWRITEPROMPT)) fBad = 1;
    pwsz = lpof->lpstrFilter;
    if (wcscmp(pwsz, L"Game \x00e9") != 0) fBad = 1;
    pwsz += wcslen(pwsz) + 1;
    if (wcscmp(pwsz, L"*.m?;*.hst") != 0) fBad = 1;
    pwsz += wcslen(pwsz) + 1;
    if (wcscmp(pwsz, L"All") != 0) fBad = 1;
    pwsz += wcslen(pwsz) + 1;
    if (wcscmp(pwsz, L"*.*") != 0 || pwsz[wcslen(pwsz) + 1] != 0) fBad = 1;
    /* Even a cancelled native dialog must not change the process directory. */
    SetCurrentDirectoryW(L"C:/");
    dwError = iAction == 2 ? CDERR_INITIALIZATION : 0;
    if (iAction != 0) return FALSE;
    wcscpy(lpof->lpstrFile, L"C:\\games\\\x03a9.m1");
    lpof->nFilterIndex = 1;
    return TRUE;
}
static BOOL WINAPI FakeOpen(OPENFILENAMEW *lpof) { return FakeChooser(lpof, 0); }
static BOOL WINAPI FakeSave(OPENFILENAMEW *lpof) { return FakeChooser(lpof, 1); }
static DWORD WINAPI FakeError(void) { return dwError; }
BOOL (WINAPI *__imp_GetOpenFileNameW)(OPENFILENAMEW *) = FakeOpen;
BOOL (WINAPI *__imp_GetSaveFileNameW)(OPENFILENAMEW *) = FakeSave;
DWORD (WINAPI *__imp_CommDlgExtendedError)(void) = FakeError;

int main(void) {
    wchar_t wszCwd[32768], wszAfter[32768];
    FILESELECTIONREQUEST request;
    request.szTitle = "Open \xc3\xa9";
    request.szInitialDirectory = "C:/\xce\xa9";
    request.szInitialPath = "\xce\xa9.m1";
    request.rgFilters = {{"Game \xc3\xa9", "*.m?;*.hst"}, {"All", "*.*"}};
    request.iFilter = 1;

    CHECK(GetCurrentDirectoryW(32768, wszCwd));
    for (const auto mode : {FILESELECTIONMODE::open, FILESELECTIONMODE::save}) {
        request.mode = mode;
        fSaveExpected = mode == FILESELECTIONMODE::save;
        for (iAction = 0; iAction < 3; ++iAction) {
            const auto result = IChooseWindowsFile(reinterpret_cast<void *>(static_cast<UINT_PTR>(123)), request, {});
            CHECK(!fBad);
            CHECK(GetCurrentDirectoryW(32768, wszAfter) && wcscmp(wszCwd, wszAfter) == 0);
            if (iAction == 0) {
                const auto *lpSelected = std::get_if<FILESELECTIONSELECTED>(&result);
                CHECK(lpSelected && lpSelected->szPath == "C:/games/\xce\xa9.m1" && lpSelected->iFilter == 0);
            } else if (iAction == 1) {
                CHECK(std::holds_alternative<FILESELECTIONCANCELLED>(result));
            } else {
                const auto *lpFailure = std::get_if<FILESELECTIONFAILURE>(&result);
                CHECK(lpFailure && lpFailure->error == FILESELECTIONERROR::backendFailure);
            }
        }
    }
    CHECK(cCalls == 6 && !fBad);
    puts("Windows native chooser contracts passed");
    return 0;
}
