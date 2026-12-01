/* Real modal file-picker actions and returned OPENFILENAME fields. */
#ifdef STARS_UI_SDL
import stars.win32;
#else
#include <windows.h>
#endif
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#ifdef _WIN32
#include <commdlg.h>
#include <direct.h>
#include <io.h>
#include <process.h>
static char *PszTestCwd(char *sz, int cch) { return _getcwd(sz, cch); }
static int TestChdir(const char *psz) { return _chdir(psz); }
static int TestPid(void) { return _getpid(); }
static int TestRmdir(const char *psz) { return _rmdir(psz); }
static int TestChmod(const char *psz, int mode) { return _chmod(psz, mode); }
static int TestMkdir(const char *psz) { return _mkdir(psz); }
#else
#include <unistd.h>
#ifdef STARS_UI_SDL
import stars.win32;
#else
#include <stars_compat.h>
#endif
#ifdef STARS_UI_SDL
import stars.win32;
#else
#include "internal.h"
#endif
static char *PszTestCwd(char *sz, int cch) { return getcwd(sz, (size_t)cch); }
static int TestChdir(const char *psz) { return chdir(psz); }
static int TestPid(void) { return getpid(); }
static int TestRmdir(const char *psz) { return rmdir(psz); }
static int TestChmod(const char *psz, int mode) { return chmod(psz, (mode_t)mode); }
static int TestMkdir(const char *psz) { return mkdir(psz, 0700); }
#endif
#define CHECK(f) do { if (!(f)) { fprintf(stderr, "line %d: %s\n", __LINE__, #f); return 1; } } while (0)
#define EXPECT(f) do { if (!(f)) { fprintf(stderr, "callback line %d mode %d: %s\n", __LINE__, mode, #f); cErrors++; } } while (0)
static int cErrors, mode, phase, cTicks, cPrompts;
static HWND hwndOwner, hwndOther;
static char szDir[2048], szCwd[4096];
static const char szFilter[] = "Stars files\0*.M*;*.HST;*.R*\0Host files\0*.HST\0All files\0*.*\0";
static HWND FindCaption(LPCSTR psz) {
    HWND hwnd;
    char sz[128];
    for (hwnd = GetWindow(hwndOwner, GW_HWNDFIRST); hwnd; hwnd = GetWindow(hwnd, GW_HWNDNEXT)) {
        GetWindowTextA(hwnd, sz, sizeof(sz));
        if (strcmp(sz, psz) == 0 && IsWindowVisible(hwnd)) return hwnd;
    }
    return NULL;
}
#ifdef _WIN32
static void DumpWindow(HWND hwnd, int depth) {
    HWND child;
    char szClass[64], szText[128];
    GetClassNameA(hwnd, szClass, sizeof(szClass)); GetWindowTextA(hwnd, szText, sizeof(szText));
    fprintf(stderr, "%*s%s id=%x text=%s\n", depth * 2, "", szClass, GetDlgCtrlID(hwnd), szText);
    if (depth < 4) for (child = GetWindow(hwnd, GW_CHILD); child; child = GetWindow(child, GW_HWNDNEXT)) DumpWindow(child, depth + 1);
}
#endif
static HWND HwndNameEdit(HWND hwnd) {
    HWND edit = GetDlgItem(hwnd, 0x480);
#ifdef _WIN32
    HWND combo;
    char szClass[64];
    if (!edit) {
        combo = GetDlgItem(hwnd, 0x47c);
        while (combo) {
            GetClassNameA(combo, szClass, sizeof(szClass));
            if (strcmp(szClass, "Edit") == 0) { edit = combo; break; }
            combo = GetWindow(combo, GW_CHILD);
        }
    }
#endif
    return edit;
}
static void Choose(HWND hwnd, LPCSTR psz) {
    EXPECT(SetWindowTextA(HwndNameEdit(hwnd), psz));
    EXPECT(PostMessageA(HwndNameEdit(hwnd), WM_KEYDOWN, VK_RETURN, 0));
}
#ifndef _WIN32
static int FindEntry(HWND hwnd, LPCSTR psz) {
    HWND list = GetDlgItem(hwnd, 0x460);
    int i, c = (int)SendMessageA(list, LB_GETCOUNT, 0, 0);
    char sz[4096];
    for (i = 0; i < c; i++) {
        SendMessageA(list, LB_GETTEXT, i, (LPARAM)sz);
        if (strcmp(sz, psz) == 0) return i;
    }
    return -1;
}
#endif
static LRESULT CALLBACK OwnerProc(HWND hwnd, UINT msg, WPARAM w, LPARAM l) {
    HWND dlg, prompt;
#ifndef _WIN32
    int i;
#endif
    if (msg != WM_TIMER) return DefWindowProcA(hwnd, msg, w, l);
    if (++cTicks > 1000) { fprintf(stderr, "file-picker timer deadline mode %d phase %d\n", mode, phase); exit(2); }
    dlg = FindCaption("Stars File Contract");
#ifdef _WIN32
    if (cTicks == 100) {
        HWND top;
        for (top = GetWindow(hwndOwner, GW_HWNDFIRST); top; top = GetWindow(top, GW_HWNDNEXT)) if (IsWindowVisible(top)) DumpWindow(top, 0);
    }
#endif
#ifndef _WIN32
    prompt = FindCaption("New folder");
    if (mode == 12 && prompt) {
        EXPECT(!IsWindowEnabled(dlg));
        if (phase == 1) { phase = 2; PostMessageA(prompt, WM_COMMAND, IDCANCEL, 0); }
        else if (phase == 3) {
            EXPECT(SetWindowTextA(GetDlgItem(prompt, 0x480), "created"));
            phase = 4; PostMessageA(prompt, WM_COMMAND, IDOK, 0);
        }
        return 0;
    }
    prompt = FindCaption("Confirm save");
    if (prompt) {
        cPrompts++;
        EXPECT(!IsWindowEnabled(dlg));
        EXPECT(PostMessageA(prompt, WM_COMMAND, phase == 1 ? IDNO : IDYES, 0));
        phase++; return 0;
    }
    prompt = FindCaption("File selection");
    if (prompt) { cPrompts++; EXPECT(PostMessageA(prompt, WM_COMMAND, IDOK, 0)); phase = 2; return 0; }
#else
    prompt = NULL; (void)prompt;
#endif
    if (!dlg || !HwndNameEdit(dlg)) return 0;
    EXPECT(!IsWindowEnabled(hwndOwner)); EXPECT(IsWindowEnabled(hwndOther));
    if (phase == 0) {
        phase = 1;
        if (mode == 1) { EXPECT(PostMessageA(dlg, WM_KEYDOWN, VK_ESCAPE, 0)); return 0; }
#ifndef _WIN32
        if (mode == 12) { PostMessageA(dlg, WM_COMMAND, 0x404, 0); return 0; }
        if (mode == 11) {
            RECT rc, rcList;
            POINT pt;
            EXPECT(!IsWindowEnabled(GetDlgItem(dlg, 0x401)));
            EXPECT(FindEntry(dlg, ".hidden.M1") < 0);
            SendDlgItemMessageA(dlg, 0x403, BM_SETCHECK, BST_CHECKED, 0);
            SendMessageA(dlg, WM_COMMAND, MAKEWPARAM(0x403, BN_CLICKED), (LPARAM)GetDlgItem(dlg, 0x403));
            EXPECT(FindEntry(dlg, ".hidden.M1") >= 0);
            SendMessageA(dlg, WM_COMMAND, 0x402, 0);
            EXPECT(IsWindowEnabled(GetDlgItem(dlg, 0x401)));
            SendMessageA(dlg, WM_COMMAND, 0x401, 0);
            EXPECT(FindEntry(dlg, "sample.M1") >= 0 && !IsWindowEnabled(GetDlgItem(dlg, 0x401)));
            EXPECT(SetWindowPos(dlg, NULL, 0, 0, 800, 560, SWP_NOMOVE | SWP_NOZORDER));
            EXPECT(GetClientRect(dlg, &rc));
            EXPECT(GetWindowRect(GetDlgItem(dlg, 0x460), &rcList));
            pt = (POINT){rcList.right, rcList.bottom}; EXPECT(ScreenToClient(dlg, &pt));
            EXPECT(pt.x == rc.right - 12 && pt.y == rc.bottom - 144);
            if (getenv("STARS_FILE_DIALOG_CAPTURE")) {
                HWND child;
                for (child = GetWindow(dlg, GW_CHILD); child; child = GetWindow(child, GW_HWNDNEXT)) UpdateWindow(child);
                EXPECT(UpdateWindow(dlg) && FCompatPresent(dlg));
                EXPECT(SDL_SaveBMP(dlg->lpComposite.get(), getenv("STARS_FILE_DIALOG_CAPTURE")));
            }
            EXPECT(SetWindowTextA(GetDlgItem(dlg, 0x440), "sub"));
            SetFocus(GetDlgItem(dlg, 0x440));
            EXPECT(PostMessageA(GetDlgItem(dlg, 0x440), WM_KEYDOWN, VK_RETURN, 0));
            return 0;
        }
        if (mode == 4) {
            EXPECT(FindEntry(dlg, "sample.M1") >= 0 && FindEntry(dlg, "race.r16") >= 0 && FindEntry(dlg, "host.HST") >= 0);
            EXPECT(FindEntry(dlg, "other.txt") < 0 && FindEntry(dlg, "[sub]") >= 0);
            i = FindEntry(dlg, "[sub]");
            SendDlgItemMessageA(dlg, 0x460, LB_SETCURSEL, i, 0);
            PostMessageA(dlg, WM_COMMAND, MAKEWPARAM(0x460, LBN_DBLCLK), (LPARAM)GetDlgItem(dlg, 0x460)); return 0;
        }
        if (mode == 5) {
            SendDlgItemMessageA(dlg, 0x470, CB_SETCURSEL, 2, 0);
            SendMessageA(dlg, WM_COMMAND, MAKEWPARAM(0x470, CBN_SELCHANGE), (LPARAM)GetDlgItem(dlg, 0x470));
            EXPECT(FindEntry(dlg, "other.txt") >= 0 && FindEntry(dlg, "README") >= 0); Choose(dlg, "other.txt"); return 0;
        }
        if (mode == 6) { Choose(dlg, "missing.M2"); return 0; }
        if (mode == 8) { Choose(dlg, "readonly.r1"); return 0; }
        if (mode == 9) { DestroyWindow(hwndOwner); return 0; }
        if (mode == 10) { PostQuitMessage(73); return 0; }
        if (mode == 3) { Choose(dlg, "race.r16"); return 0; }
#endif
        Choose(dlg, mode == 2 ? "newrace" : "sample.M1");
    }
#ifndef _WIN32
    else if (mode == 12 && phase == 2 && IsWindowEnabled(dlg)) {
        EXPECT(FindEntry(dlg, "[created]") < 0);
        phase = 3; PostMessageA(dlg, WM_COMMAND, 0x404, 0);
    } else if (mode == 12 && phase == 4 && IsWindowEnabled(dlg)) {
        char szPath[4096];
        GetWindowTextA(GetDlgItem(dlg, 0x440), szPath, sizeof(szPath));
        EXPECT(strstr(szPath, "/created") != NULL && FindEntry(dlg, "sample.M1") < 0);
        phase = 5; SetFocus(HwndNameEdit(dlg)); Choose(dlg, "../sample.M1");
    }
    else if (mode == 11 && phase == 1 && FindEntry(dlg, "child.R2") >= 0) {
        EXPECT(IsWindowEnabled(GetDlgItem(dlg, 0x401)));
        SendMessageA(dlg, WM_COMMAND, 0x400, 0);
        EXPECT(FindEntry(dlg, "sample.M1") >= 0);
        SendMessageA(dlg, WM_COMMAND, 0x401, 0);
        EXPECT(FindEntry(dlg, "child.R2") >= 0);
        phase++; SetFocus(HwndNameEdit(dlg)); Choose(dlg, "child.R2");
    }
    else if (mode == 4 && phase == 1 && FindEntry(dlg, "child.R2") >= 0) { phase++; Choose(dlg, "child.R2"); }
    else if (mode == 3 && phase == 2 && IsWindowEnabled(dlg)) { phase++; Choose(dlg, "race.r16"); }
    else if ((mode == 6 || mode == 8) && phase == 2 && IsWindowEnabled(dlg)) { phase++; Choose(dlg, mode == 6 ? "sample.M1" : "writable"); }
#endif
    return 0;
}
static int FWriteFileFixture(LPCSTR psz) {
    char sz[4096];
    FILE *file;
    snprintf(sz, sizeof(sz), "%s/%s", szDir, psz);
    file = fopen(sz, "wb"); if (!file) return 0;
    fputs("fixture\n", file); return fclose(file) == 0;
}
static void InitOFN(OPENFILENAME *lp, char *psz, char *pszTitle) {
    memset(lp, 0, sizeof(*lp)); lp->lStructSize = sizeof(*lp); lp->hwndOwner = hwndOwner;
    lp->lpstrFilter = szFilter; lp->nFilterIndex = 1; lp->lpstrInitialDir = szDir;
    lp->lpstrFile = psz; lp->nMaxFile = 4096; lp->lpstrFileTitle = pszTitle; lp->nMaxFileTitle = 128;
    lp->lpstrTitle = "Stars File Contract"; lp->Flags = OFN_HIDEREADONLY | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;
    mode = phase = cTicks = cPrompts = 0;
}
int main(void) {
    WNDCLASS wc = {0};
    OPENFILENAME ofn;
    char szFile[4096] = "", szTitle[128] = "", sz[4096], szAfter[4096];
    HWND hwndFocus;
    APPMSG msg;
    WORD needed;
    int i;
    const char *rgFiles[] = {"sample.M1", "race.r16", "host.HST", "other.txt", "README", "sub/child.R2", "readonly.r1", ".hidden.M1"};
    CHECK(PszTestCwd(szCwd, sizeof(szCwd)));
    snprintf(szDir, sizeof(szDir), "stars-filedialog-test-%d-%lu", TestPid(), (unsigned long)GetTickCount()); CHECK(TestMkdir(szDir) == 0);
    CHECK(TestChdir(szDir) == 0); CHECK(PszTestCwd(szDir, sizeof(szDir))); CHECK(TestChdir(szCwd) == 0);
    snprintf(sz, sizeof(sz), "%s/sub", szDir); CHECK(TestMkdir(sz) == 0);
    for (i = 0; i < 8; i++) CHECK(FWriteFileFixture(rgFiles[i]));
    wc.lpszClassName = "FileDialogOwner"; wc.lpfnWndProc = OwnerProc; wc.hInstance = GetModuleHandleA(NULL);
    CHECK(RegisterClassA(&wc));
    hwndOwner = CreateWindowExA(0, wc.lpszClassName, "File owner", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 0, 0, 260, 180, NULL, NULL, wc.hInstance, NULL);
    hwndOther = CreateWindowExA(0, wc.lpszClassName, "Other file owner", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 300, 0, 200, 150, NULL, NULL, wc.hInstance, NULL);
    CHECK(hwndOwner && hwndOther);
    hwndFocus = CreateWindowExA(0, "Edit", "prior", WS_CHILD | WS_VISIBLE | WS_TABSTOP, 0, 0, 150, 30, hwndOwner, NULL, wc.hInstance, NULL); CHECK(hwndFocus);
    while (PeekMessageA(&msg, NULL, 0, 0, PM_REMOVE)) { TranslateMessage(&msg); DispatchMessageA(&msg); }
    SetFocus(hwndFocus); CHECK(SetTimer(hwndOwner, 1, 20, NULL));
    InitOFN(&ofn, szFile, szTitle); ofn.Flags |= OFN_FILEMUSTEXIST;
    CHECK(GetOpenFileNameA(&ofn)); CHECK(CommDlgExtendedError() == 0);
    CHECK(strcmp(szFile + ofn.nFileOffset, "sample.M1") == 0 && strcmp(szTitle, "sample.M1") == 0);
    CHECK(strcmp(szFile + ofn.nFileExtension, "M1") == 0 && ofn.nFilterIndex == 1);
    CHECK(IsWindowEnabled(hwndOwner)); CHECK(PszTestCwd(szAfter, sizeof(szAfter)) && strcmp(szCwd, szAfter) == 0);
#ifndef _WIN32
    CHECK(GetFocus() == hwndFocus);
#endif
    InitOFN(&ofn, szFile, szTitle); strcpy(szFile, "unchanged"); mode = 1;
    CHECK(!GetOpenFileNameA(&ofn) && CommDlgExtendedError() == 0); CHECK(strcmp(szFile, "unchanged") == 0);
    InitOFN(&ofn, szFile, szTitle); szFile[0] = 0; mode = 2; ofn.lpstrDefExt = "r1";
    CHECK(GetSaveFileNameA(&ofn)); CHECK(strcmp(szFile + ofn.nFileOffset, "newrace.r1") == 0);
    CHECK(strcmp(szFile + ofn.nFileExtension, "r1") == 0); CHECK(fopen(szFile, "rb") == NULL);
    InitOFN(&ofn, szFile, szTitle); szFile[0] = 0; ofn.nMaxFile = 8; mode = 7;
    CHECK(!GetOpenFileNameA(&ofn)); CHECK(CommDlgExtendedError() == FNERR_BUFFERTOOSMALL);
    memcpy(&needed, szFile, sizeof(needed)); CHECK(needed > ofn.nMaxFile);
#ifndef _WIN32
    InitOFN(&ofn, szFile, szTitle); szFile[0] = 0; mode = 3; ofn.Flags |= OFN_OVERWRITEPROMPT;
    CHECK(GetSaveFileNameA(&ofn)); CHECK(cPrompts == 2 && phase == 4); CHECK(strcmp(szFile + ofn.nFileOffset, "race.r16") == 0);
    InitOFN(&ofn, szFile, szTitle); szFile[0] = 0; mode = 4;
    CHECK(GetOpenFileNameA(&ofn)); CHECK(strcmp(szFile + ofn.nFileOffset, "child.R2") == 0);
    InitOFN(&ofn, szFile, szTitle); szFile[0] = 0; mode = 5;
    CHECK(GetOpenFileNameA(&ofn)); CHECK(ofn.nFilterIndex == 3 && strcmp(szTitle, "other.txt") == 0);
    InitOFN(&ofn, szFile, szTitle); szFile[0] = 0; mode = 6; ofn.Flags |= OFN_FILEMUSTEXIST;
    CHECK(GetOpenFileNameA(&ofn)); CHECK(cPrompts > 0 && strcmp(szTitle, "sample.M1") == 0);
    snprintf(sz, sizeof(sz), "%s/readonly.r1", szDir); CHECK(TestChmod(sz, 0400) == 0);
    InitOFN(&ofn, szFile, szTitle); szFile[0] = 0; mode = 8; ofn.Flags |= OFN_NOREADONLYRETURN;
    CHECK(GetSaveFileNameA(&ofn)); CHECK(cPrompts > 0 && strcmp(szTitle, "writable") == 0);
    CHECK(TestChmod(sz, 0600) == 0);
    InitOFN(&ofn, szFile, szTitle); szFile[0] = 0; ofn.Flags &= ~OFN_NOCHANGEDIR;
    CHECK(GetOpenFileNameA(&ofn)); CHECK(PszTestCwd(szAfter, sizeof(szAfter)) && strcmp(szDir, szAfter) == 0); CHECK(TestChdir(szCwd) == 0);
    InitOFN(&ofn, szFile, szTitle); ofn.lStructSize--; CHECK(!GetOpenFileNameA(&ofn) && CommDlgExtendedError() == CDERR_STRUCTSIZE);
    InitOFN(&ofn, szFile, szTitle); ofn.Flags |= 0x20; CHECK(!GetSaveFileNameA(&ofn) && CommDlgExtendedError() == CDERR_INITIALIZATION);
    InitOFN(&ofn, szFile, szTitle); szFile[0] = 0; mode = 11;
    CHECK(GetOpenFileNameA(&ofn)); CHECK(strcmp(szTitle, "child.R2") == 0);
    InitOFN(&ofn, szFile, szTitle); szFile[0] = 0; mode = 12;
    CHECK(GetOpenFileNameA(&ofn)); CHECK(phase == 5 && strcmp(szTitle, "sample.M1") == 0);
    snprintf(sz, sizeof(sz), "%s/created", szDir); CHECK(TestRmdir(sz) == 0);
    InitOFN(&ofn, szFile, szTitle); szFile[0] = 0; mode = 10;
    CHECK(!GetOpenFileNameA(&ofn) && CommDlgExtendedError() == 0);
    CHECK(PeekMessageA(&msg, NULL, 0, 0, PM_REMOVE) && msg.message == WM_QUIT && msg.wParam == 73);
    InitOFN(&ofn, szFile, szTitle); szFile[0] = 0; mode = 9;
    CHECK(!GetOpenFileNameA(&ofn)); CHECK(!IsWindow(hwndOwner));
#else
    KillTimer(hwndOwner, 1); DestroyWindow(hwndOwner);
#endif
    DestroyWindow(hwndOther);
    for (i = 0; i < 8; i++) { snprintf(sz, sizeof(sz), "%s/%s", szDir, rgFiles[i]); CHECK(remove(sz) == 0); }
    snprintf(sz, sizeof(sz), "%s/sub", szDir); CHECK(TestRmdir(sz) == 0); CHECK(TestRmdir(szDir) == 0);
#ifndef _WIN32
    StarsCompatShutdown();
#endif
    CHECK(cErrors == 0); puts("File-picker selection, cancellation, defaults, offsets and buffers passed"); return 0;
}
