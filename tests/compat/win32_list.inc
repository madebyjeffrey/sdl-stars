/* String, multi-selection and owner-draw list contracts shared with the SDK. */
#ifdef STARS_UI_SDL
import stars.win32;
#else
#include <windows.h>
#endif
#include <stdio.h>
#include <string.h>
#if !defined(_WIN32) || defined(STARS_UI_SDL)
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
#endif
#define CHECK(f) do { if (!(f)) { fprintf(stderr, "line %d: %s\n", __LINE__, #f); return 1; } } while (0)
static int cMeasure, cDraw, cDelete, cChange;
static BOOL fDestroyDraw, fDestroyChange, fResetDraw;
static BOOL fWheelPaint;
static ULONG_PTR dataDraw, dataDelete;
static UINT stateDraw;
static int cFocusDraw, cEmptyDraw;
static UINT stateFocus, actionEmpty;
static int cFocusNotify, cDrawAtFocusNotify;
static int cSelectDraw;
static UINT grSelectedDraw, grDeselectedDraw;
static LRESULT CALLBACK ParentProc(HWND hwnd, UINT msg, WPARAM w, LPARAM l) {
    MEASUREITEMSTRUCT *lpms;
    DRAWITEMSTRUCT *lpds;
    DELETEITEMSTRUCT *lpdel;
    if (msg == WM_MEASUREITEM) {
        lpms = (MEASUREITEMSTRUCT *)l; cMeasure++;
        if (lpms->CtlType == ODT_LISTBOX) lpms->itemHeight = 20;
        return 1;
    }
    if (msg == WM_DRAWITEM) {
        lpds = (DRAWITEMSTRUCT *)l; cDraw++;
        if ((lpds->itemAction & ODA_SELECT) && lpds->itemID < 8) {
            cSelectDraw++;
            if (lpds->itemState & ODS_SELECTED) grSelectedDraw |= 1u << lpds->itemID;
            else grDeselectedDraw |= 1u << lpds->itemID;
        }
        if (lpds->itemAction & ODA_FOCUS) { cFocusDraw++; stateFocus = lpds->itemState; }
        if (lpds->itemID == (UINT)-1) { cEmptyDraw++; actionEmpty = lpds->itemAction; }
        if (lpds->itemID == 0) { dataDraw = lpds->itemData; stateDraw = lpds->itemState; }
        if (fDestroyDraw) { fDestroyDraw = 0; DestroyWindow(lpds->hwndItem); return 1; }
        if (fResetDraw) { fResetDraw = 0; SendMessageA(lpds->hwndItem, LB_RESETCONTENT, 0, 0); return 1; }
        FillRect(lpds->hDC, &lpds->rcItem, (HBRUSH)GetStockObject(fWheelPaint && (lpds->itemID & 1) ? WHITE_BRUSH : BLACK_BRUSH));
        return 1;
    }
    if (msg == WM_DELETEITEM) {
        lpdel = (DELETEITEMSTRUCT *)l; cDelete++; dataDelete = lpdel->itemData; return 1;
    }
    if (msg == WM_COMMAND && HIWORD(w) == LBN_SELCHANGE) {
        cChange++;
        if (fDestroyChange) { fDestroyChange = 0; DestroyWindow((HWND)l); }
    }
    if (msg == WM_COMMAND && (HIWORD(w) == LBN_SETFOCUS || HIWORD(w) == LBN_KILLFOCUS)) {
        cFocusNotify++; cDrawAtFocusNotify = cFocusDraw;
    }
    return DefWindowProcA(hwnd, msg, w, l);
}
static HWND NewList(HWND hwnd, int id, DWORD style) {
    return CreateWindowExA(0, "ListBox", "", WS_CHILD | WS_VISIBLE | WS_BORDER | LBS_NOINTEGRALHEIGHT | style,
                        10 + (id % 3) * 130, 10, 120, 80, hwnd, (HMENU)(UINT_PTR)id, NULL, NULL);
}
#if !defined(_WIN32) || defined(STARS_UI_SDL)
static int CheckOwnerBevel(HWND hwnd) {
    RECT rc;
    HDC hdc = GetDC(hwnd);
    CHECK(hdc && GetClientRect(hwnd, &rc));
    CHECK(GetPixel(hdc, 0, 10) == GetSysColor(COLOR_BTNSHADOW));
    CHECK(GetPixel(hdc, 1, 10) == GetSysColor(COLOR_3DDKSHADOW));
    CHECK(GetPixel(hdc, 30, 0) == GetSysColor(COLOR_BTNSHADOW));
    CHECK(GetPixel(hdc, 30, 1) == GetSysColor(COLOR_3DDKSHADOW));
    CHECK(GetPixel(hdc, rc.right - 1, 10) == GetSysColor(COLOR_BTNHIGHLIGHT));
    CHECK(GetPixel(hdc, rc.right - 2, 10) == GetSysColor(COLOR_3DLIGHT));
    CHECK(GetPixel(hdc, 30, rc.bottom - 1) == GetSysColor(COLOR_BTNHIGHLIGHT));
    CHECK(GetPixel(hdc, 30, rc.bottom - 2) == GetSysColor(COLOR_3DLIGHT));
    CHECK(ReleaseDC(hwnd, hdc));
    return 0;
}
static int TestOwnerBevel(HWND hwndParent) {
    int edge, i;
    HWND hwnd;
    for (edge = 0; edge < 2; edge++) {
        hwnd = CreateWindowExA(edge ? WS_EX_CLIENTEDGE : 0, "ListBox", "",
            WS_CHILD | WS_VISIBLE | LBS_OWNERDRAWFIXED | LBS_HASSTRINGS | LBS_NOINTEGRALHEIGHT | (edge ? 0 : WS_BORDER),
            10, 10, 120, 80, hwndParent, (HMENU)(UINT_PTR)113, NULL, NULL);
        CHECK(hwnd);
        for (i = 0; i < 4; i++) CHECK(SendMessageA(hwnd, LB_ADDSTRING, 0, (LPARAM)"bevel") == i);
        CHECK(UpdateWindow(hwnd) && CheckOwnerBevel(hwnd) == 0);
        // Inspect immediate owner-draw updates before a queued full repaint can
        // conceal selection/focus drawing over the control's recessed frame.
        SetFocus(hwnd); CHECK(CheckOwnerBevel(hwnd) == 0);
        SendMessageA(hwnd, LB_SETCURSEL, 3, 0); CHECK(CheckOwnerBevel(hwnd) == 0);
        SetFocus(hwndParent); CHECK(CheckOwnerBevel(hwnd) == 0);
        CHECK(DestroyWindow(hwnd));
    }
    return 0;
}
static int TestSmoothWheel(HWND hwndParent) {
    HWND hwnd = NewList(hwndParent, 112, LBS_OWNERDRAWFIXED | LBS_HASSTRINGS);
    HDC hdc;
    RECT rc;
    int i;
    CHECK(hwnd && SendMessageA(hwnd, LB_SETITEMHEIGHT, 0, 64) == 0);
    for (i = 0; i < 12; i++) CHECK(SendMessageA(hwnd, LB_ADDSTRING, 0, (LPARAM)"tile") == i);
    SendMessageA(hwnd, LB_SETTOPINDEX, 4, 0);
    fWheelPaint = 1;
    SendMessageA(hwnd, WM_MOUSEWHEEL, MAKEWPARAM(0, (WORD)-15), 0);
    CHECK(SendMessageA(hwnd, LB_GETITEMRECT, 4, (LPARAM)&rc) == 1 && rc.top == -6 && rc.bottom == 58);
    CHECK(UpdateWindow(hwnd));
    hdc = GetDC(hwnd); CHECK(hdc);
    CHECK(GetPixel(hdc, 30, 56) == RGB(0, 0, 0));
    CHECK(GetPixel(hdc, 30, 60) == RGB(255, 255, 255));
    CHECK(ReleaseDC(hwnd, hdc));
    // Hit testing must follow the drawn partial row, including drag selection.
    SendMessageA(hwnd, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(30, 60));
    CHECK(SendMessageA(hwnd, LB_GETCURSEL, 0, 0) == 5);
    SendMessageA(hwnd, WM_LBUTTONUP, 0, MAKELPARAM(30, 60));
    fWheelPaint = 0;
    CHECK(DestroyWindow(hwnd));
    return 0;
}
#endif
static int TestOwnerSelection(HWND hwndParent) {
    HWND hwnd = NewList(hwndParent, 111, LBS_NOTIFY | LBS_OWNERDRAWFIXED | LBS_HASSTRINGS);
    int i, c;
    CHECK(hwnd);
    for (i = 0; i < 3; i++) CHECK(SendMessageA(hwnd, LB_ADDSTRING, 0, (LPARAM)"selection") == i);
    UpdateWindow(hwnd); c = cChange;
    cSelectDraw = 0; grSelectedDraw = grDeselectedDraw = 0;
    CHECK(SendMessageA(hwnd, LB_SETCURSEL, 1, 0) == 1);
    CHECK(cSelectDraw != 0 && grSelectedDraw == 2 && grDeselectedDraw == 0 && cChange == c);
    grSelectedDraw = grDeselectedDraw = 0;
    CHECK(SendMessageA(hwnd, LB_SETCURSEL, 2, 0) == 2);
    CHECK(grSelectedDraw == 4 && grDeselectedDraw == 2 && cChange == c);
    c = cSelectDraw; SendMessageA(hwnd, LB_SETCURSEL, 2, 0);
    CHECK(cSelectDraw == c);
    grSelectedDraw = grDeselectedDraw = 0;
    CHECK(SendMessageA(hwnd, LB_SETCURSEL, -1, 0) == LB_ERR && grDeselectedDraw == 4);
    SetFocus(hwnd); CHECK(SendMessageA(hwnd, LB_SETCURSEL, 0, 0) == 0);
    grSelectedDraw = grDeselectedDraw = 0; c = cChange;
    SendMessageA(hwnd, WM_KEYDOWN, VK_DOWN, 1);
    CHECK(grSelectedDraw == 2 && grDeselectedDraw == 1 && cChange == c + 1);
#if !defined(_WIN32) || defined(STARS_UI_SDL)
    fResetDraw = 1; SendMessageA(hwnd, LB_SETCURSEL, 0, 0);
    CHECK(IsWindow(hwnd) && SendMessageA(hwnd, LB_GETCOUNT, 0, 0) == 0);
    CHECK(SendMessageA(hwnd, LB_ADDSTRING, 0, (LPARAM)"destroy") == 0);
    fDestroyDraw = 1; SendMessageA(hwnd, LB_SETCURSEL, 0, 0);
    CHECK(!IsWindow(hwnd)); return 0;
#endif
    CHECK(DestroyWindow(hwnd)); return 0;
}
static int TestOwnerFocus(HWND hwndParent) {
    HWND hwnd = NewList(hwndParent, 110, LBS_NOTIFY | LBS_OWNERDRAWFIXED | LBS_HASSTRINGS);
    int c;
    CHECK(hwnd && SendMessageA(hwnd, LB_ADDSTRING, 0, (LPARAM)"focus") == 0);
    SetFocus(hwndParent); UpdateWindow(hwnd);
    cFocusDraw = cFocusNotify = 0; SetFocus(hwnd);
    CHECK(cFocusDraw != 0 && (stateFocus & ODS_FOCUS));
    CHECK(cFocusNotify == 1 && cDrawAtFocusNotify == cFocusDraw);
    c = cFocusDraw; SetFocus(hwndParent);
    CHECK(cFocusDraw > c && !(stateFocus & ODS_FOCUS));
    CHECK(cFocusNotify == 2 && cDrawAtFocusNotify == cFocusDraw);
#if !defined(_WIN32) || defined(STARS_UI_SDL)
    fResetDraw = 1; SetFocus(hwnd);
    CHECK(IsWindow(hwnd) && SendMessageA(hwnd, LB_GETCOUNT, 0, 0) == 0);
    SetFocus(hwndParent);
#endif
    SendMessageA(hwnd, LB_RESETCONTENT, 0, 0); UpdateWindow(hwnd);
    cEmptyDraw = 0; SetFocus(hwnd); UpdateWindow(hwnd);
#if !defined(_WIN32) || defined(STARS_UI_SDL)
    // The SDK documents itemID == -1 for empty owner-drawn focus. Wine draws
    // the empty focus rectangle itself instead of notifying the owner.
    CHECK(cEmptyDraw != 0 && (actionEmpty & ODA_FOCUS));
    {
        HDC hdc = GetDC(hwnd);
        CHECK(hdc && GetPixel(hdc, 5, 5) == RGB(0, 0, 0) && GetPixel(hdc, 5, 30) == GetSysColor(COLOR_WINDOW));
        CHECK(ReleaseDC(hwnd, hdc));
    }
    fDestroyDraw = 1; SetFocus(hwndParent);
    CHECK(!IsWindow(hwnd));
#else
    printf("Wine empty owner-draw callbacks: %d (documented native case checked separately)\n", cEmptyDraw);
    CHECK(DestroyWindow(hwnd));
#endif
    return 0;
}
static int TestExtendedList(HWND hwndParent) {
    HWND hwnd = NewList(hwndParent, 106, LBS_NOTIFY | LBS_EXTENDEDSEL);
    BYTE rgbKeys[256] = {0};
    CHECK(hwnd);
    CHECK(SendMessageA(hwnd, LB_ADDSTRING, 0, (LPARAM)"alpha") == 0);
    CHECK(SendMessageA(hwnd, LB_ADDSTRING, 0, (LPARAM)"beta") == 1);
    CHECK(SendMessageA(hwnd, LB_ADDSTRING, 0, (LPARAM)"bravo") == 2);
    CHECK(SendMessageA(hwnd, LB_ADDSTRING, 0, (LPARAM)"gamma") == 3);
    SetFocus(hwnd);
    CHECK(SetKeyboardState(rgbKeys));
    SendMessageA(hwnd, WM_KEYDOWN, VK_HOME, 1);
    CHECK(SendMessageA(hwnd, LB_GETSELCOUNT, 0, 0) == 1 && SendMessageA(hwnd, LB_GETSEL, 0, 0));
    rgbKeys[VK_SHIFT] = 0x80; CHECK(SetKeyboardState(rgbKeys));
    SendMessageA(hwnd, WM_KEYDOWN, VK_DOWN, 1);
    SendMessageA(hwnd, WM_KEYDOWN, VK_DOWN, 1);
    CHECK(SendMessageA(hwnd, LB_GETSELCOUNT, 0, 0) == 3);
#if !defined(_WIN32) || defined(STARS_UI_SDL)
    // Wine's list implementation does not handle Ctrl keyboard selection or
    // multi-character type-ahead; qualify these native behaviors separately.
    rgbKeys[VK_SHIFT] = 0; rgbKeys[VK_CONTROL] = 0x80; CHECK(SetKeyboardState(rgbKeys));
    SendMessageA(hwnd, WM_KEYDOWN, VK_END, 1);
    CHECK(SendMessageA(hwnd, LB_GETSELCOUNT, 0, 0) == 3 && SendMessageA(hwnd, LB_GETCARETINDEX, 0, 0) == 3);
    SendMessageA(hwnd, WM_KEYDOWN, VK_SPACE, 1);
    CHECK(SendMessageA(hwnd, LB_GETSELCOUNT, 0, 0) == 4);
    rgbKeys[VK_CONTROL] = 0; CHECK(SetKeyboardState(rgbKeys));
    SendMessageA(hwnd, WM_CHAR, 'b', 1);
    CHECK(SendMessageA(hwnd, LB_GETSELCOUNT, 0, 0) == 1 && SendMessageA(hwnd, LB_GETSEL, 1, 0));
    SendMessageA(hwnd, WM_CHAR, 'r', 1);
    CHECK(SendMessageA(hwnd, LB_GETSEL, 2, 0));
#endif
    memset(rgbKeys, 0, sizeof(rgbKeys)); CHECK(SetKeyboardState(rgbKeys));
    DestroyWindow(hwnd);
    return 0;
}
#if !defined(_WIN32) || defined(STARS_UI_SDL)
static int TestCtrlDrag(HWND hwndParent) {
    HWND hwnd = NewList(hwndParent, 107, LBS_NOTIFY | LBS_EXTENDEDSEL);
    int i, cy, c;
    CHECK(hwnd);
    for (i = 0; i < 4; i++) CHECK(SendMessageA(hwnd, LB_ADDSTRING, 0, (LPARAM)"item") == i);
    SendMessageA(hwnd, LB_SETSEL, 1, 0); SendMessageA(hwnd, LB_SETSEL, 1, 3);
    cy = (int)SendMessageA(hwnd, LB_GETITEMHEIGHT, 0, 0); c = cChange;
    SendMessageA(hwnd, WM_LBUTTONDOWN, MK_CONTROL, MAKELPARAM(3, cy + 1));
    SendMessageA(hwnd, WM_MOUSEMOVE, MK_CONTROL | MK_LBUTTON, MAKELPARAM(3, 3 * cy + 1));
    CHECK(SendMessageA(hwnd, LB_GETSELCOUNT, 0, 0) == 3 && !SendMessageA(hwnd, LB_GETSEL, 3, 0));
    SendMessageA(hwnd, WM_MOUSEMOVE, MK_CONTROL | MK_LBUTTON, MAKELPARAM(3, 2 * cy + 1));
    CHECK(SendMessageA(hwnd, LB_GETSELCOUNT, 0, 0) == 4);
    CHECK(cChange == c);
    SendMessageA(hwnd, WM_LBUTTONUP, 0, MAKELPARAM(3, 2 * cy + 1));
    CHECK(cChange == c + 1 && !GetCapture());
    SendMessageA(hwnd, WM_LBUTTONDOWN, 0, MAKELPARAM(3, 1));
    SendMessageA(hwnd, WM_CANCELMODE, 0, 0);
    CHECK(!GetCapture() && !hwnd->fTracking);
    CHECK(DestroyWindow(hwnd)); return 0;
}
#endif

static int TestListScroll(HWND hwndParent) {
    HWND hwnd = CreateWindowExA(0, "ListBox", "", WS_CHILD | WS_VISIBLE | WS_VSCROLL | WS_HSCROLL | LBS_NOINTEGRALHEIGHT,
                             0, 110, 100, 64, hwndParent, NULL, NULL, NULL);
    SCROLLINFO si = {sizeof(si), SIF_ALL, 0, 0, 0, 0, 0};
    int i;
    CHECK(hwnd);
    for (i = 0; i < 30; i++) CHECK(SendMessageA(hwnd, LB_ADDSTRING, 0, (LPARAM)"long list entry") == i);
    SendMessageA(hwnd, LB_SETHORIZONTALEXTENT, 400, 0);
    CHECK(SendMessageA(hwnd, LB_GETHORIZONTALEXTENT, 0, 0) == 400);
    CHECK(GetScrollInfo(hwnd, SB_VERT, &si) && si.nMax == 29 && si.nPage > 0 && si.nPage < 30);
    SendMessageA(hwnd, WM_VSCROLL, SB_PAGEDOWN, 0);
    CHECK(SendMessageA(hwnd, LB_GETTOPINDEX, 0, 0) > 0);
    SendMessageA(hwnd, WM_HSCROLL, SB_PAGERIGHT, 0);
    CHECK(GetScrollPos(hwnd, SB_HORZ) > 0);
    SendMessageA(hwnd, LB_RESETCONTENT, 0, 0);
#if !defined(_WIN32) || defined(STARS_UI_SDL)
    CHECK(!(GetWindowLongPtrA(hwnd, GWL_STYLE) & WS_VSCROLL));
#endif
    CHECK(DestroyWindow(hwnd)); return 0;
}
int main(void) {
    WNDCLASS wc = {0};
    HWND hwnd, hwndList, hwndMulti, hwndOwner, hwndKill, hwndSorted;
    char sz[64];
    int rgi[3], c, i;
    RECT rc;
    wc.lpfnWndProc = ParentProc; wc.lpszClassName = "CompatListParent";
    CHECK(RegisterClassA(&wc));
    hwnd = CreateWindowExA(0, wc.lpszClassName, "List test", WS_POPUP | WS_VISIBLE, 30, 30, 420, 200, NULL, NULL, NULL, NULL);
    CHECK(hwnd);
    CHECK(TestOwnerSelection(hwnd) == 0);
    CHECK(TestOwnerFocus(hwnd) == 0);
    CHECK(TestExtendedList(hwnd) == 0);
    CHECK(TestListScroll(hwnd) == 0);
#if !defined(_WIN32) || defined(STARS_UI_SDL)
    CHECK(TestOwnerBevel(hwnd) == 0);
    CHECK(TestSmoothWheel(hwnd) == 0);
#endif
#if !defined(_WIN32) || defined(STARS_UI_SDL)
    CHECK(TestCtrlDrag(hwnd) == 0);
#endif
    hwndList = NewList(hwnd, 100, LBS_NOTIFY);
    hwndMulti = NewList(hwnd, 101, LBS_NOTIFY | LBS_MULTIPLESEL);
    c = cMeasure; hwndOwner = NewList(hwnd, 102, LBS_NOTIFY | LBS_OWNERDRAWFIXED | LBS_HASSTRINGS);
    CHECK(hwndList && hwndMulti && hwndOwner && cMeasure == c + 1);
    CHECK(SendMessageA(hwndOwner, LB_GETITEMHEIGHT, 0, 0) == 20);
    CHECK(SendMessageA(hwndList, LB_GETCURSEL, 0, 0) == LB_ERR);
    CHECK(SendMessageA(hwndList, LB_ADDSTRING, 0, (LPARAM)"Alpha") == 0);
    CHECK(SendMessageA(hwndList, LB_ADDSTRING, 0, (LPARAM)"Bravo") == 1);
    CHECK(SendMessageA(hwndList, LB_INSERTSTRING, 1, (LPARAM)"Beta") == 1);
    CHECK(SendMessageA(hwndList, LB_GETCOUNT, 0, 0) == 3);
    CHECK(SendMessageA(hwndList, LB_GETTEXT, 1, (LPARAM)sz) == 4 && strcmp(sz, "Beta") == 0);
    CHECK(SendMessageA(hwndList, LB_GETTEXTLEN, 2, 0) == 5);
    CHECK(SendMessageA(hwndList, LB_GETTEXTLEN, 3, 0) == LB_ERR);
    CHECK(SendMessageA(hwndList, LB_FINDSTRING, -1, (LPARAM)"br") == 2);
    CHECK(SendMessageA(hwndList, LB_FINDSTRINGEXACT, 1, (LPARAM)"ALPHA") == 0);
    c = cChange; CHECK(SendMessageA(hwndList, LB_SETCURSEL, 1, 0) == 1 && cChange == c);
    CHECK(SendMessageA(hwndList, LB_GETSEL, 1, 0) == 1);
    CHECK(SendMessageA(hwndList, LB_DELETESTRING, 0, 0) == 2);
    CHECK(SendMessageA(hwndList, LB_GETCURSEL, 0, 0) == 0);
    CHECK(SendMessageA(hwndList, LB_SETITEMDATA, 0, (LPARAM)(UINT_PTR)0x12345678) == 1);
    CHECK(SendMessageA(hwndList, LB_GETITEMDATA, 0, 0) == (LPARAM)(UINT_PTR)0x12345678);
    CHECK(SendMessageA(hwndList, LB_GETSELCOUNT, 0, 0) == LB_ERR);
    for (i = 0; i < 3; i++) CHECK(SendMessageA(hwndMulti, LB_ADDSTRING, 0, (LPARAM)"Item") == i);
    CHECK(SendMessageA(hwndMulti, LB_SETCURSEL, 1, 0) == LB_ERR);
    CHECK(SendMessageA(hwndMulti, LB_SETSEL, 1, -1) == 0);
    CHECK(SendMessageA(hwndMulti, LB_SETSEL, 0, 1) == 0);
    CHECK(SendMessageA(hwndMulti, LB_GETSELCOUNT, 0, 0) == 2);
    CHECK(SendMessageA(hwndMulti, LB_GETSELITEMS, 3, (LPARAM)rgi) == 2 && rgi[0] == 0 && rgi[1] == 2);
    CHECK(SendMessageA(hwndMulti, LB_GETSEL, 1, 0) == 0);
    CHECK(SendMessageA(hwndList, LB_SETITEMHEIGHT, 0, 20) == 0);
    CHECK(SendMessageA(hwndList, LB_GETITEMRECT, 1, (LPARAM)&rc) == 1 && rc.top == 20 && rc.bottom == 40);
    hwndSorted = NewList(hwnd, 106, LBS_SORT);
    CHECK(hwndSorted);
    CHECK(SendMessageA(hwndSorted, LB_ADDSTRING, 0, (LPARAM)"Zulu") == 0);
    CHECK(SendMessageA(hwndSorted, LB_ADDSTRING, 0, (LPARAM)"alpha") == 0);
    CHECK(SendMessageA(hwndSorted, LB_GETTEXT, 0, (LPARAM)sz) == 5 && strcmp(sz, "alpha") == 0);
    CHECK(DestroyWindow(hwndSorted));
    SetFocus(hwndList); c = cChange;
    SendMessageA(hwndList, WM_KEYDOWN, VK_DOWN, 1);
    CHECK(SendMessageA(hwndList, LB_GETCURSEL, 0, 0) == 1 && cChange == c + 1);
    CHECK(SendMessageA(hwndOwner, LB_ADDSTRING, 0, (LPARAM)"Drawn") == 0);
    CHECK(SendMessageA(hwndOwner, LB_SETITEMDATA, 0, 0x42) == 1);
    CHECK(SendMessageA(hwndOwner, LB_SETCURSEL, 0, 0) == 0);
    InvalidateRect(hwndOwner, NULL, 1); CHECK(UpdateWindow(hwndOwner));
    CHECK(cDraw != 0 && dataDraw == 0x42 && (stateDraw & ODS_SELECTED));
#if !defined(_WIN32) || defined(STARS_UI_SDL)
    {
        HDC hdc = GetDC(hwndOwner);
        CHECK(hdc && GetPixel(hdc, 5, 5) == RGB(0, 0, 0));
        CHECK(ReleaseDC(hwndOwner, hdc));
    }
#endif
    c = cDelete; SendMessageA(hwndOwner, LB_RESETCONTENT, 0, 0);
    CHECK(cDelete == c + 1 && dataDelete == 0x42 && SendMessageA(hwndOwner, LB_GETCOUNT, 0, 0) == 0);
    for (i = 0; i < 10; i++) CHECK(SendMessageA(hwndOwner, LB_ADDSTRING, 0, (LPARAM)"Scroll") == i);
    CHECK(SendMessageA(hwndOwner, LB_SETTOPINDEX, 4, 0) == 0);
    CHECK(SendMessageA(hwndOwner, LB_GETTOPINDEX, 0, 0) == 4);
    CHECK(SendMessageA(hwndOwner, LB_GETITEMRECT, 4, (LPARAM)&rc) == 1 && rc.top == 0);
    SendMessageA(hwndOwner, LB_RESETCONTENT, 0, 0);
    hwndKill = NewList(hwnd, 103, LBS_NOTIFY);
    CHECK(hwndKill && SendMessageA(hwndKill, LB_ADDSTRING, 0, (LPARAM)"Destroy") == 0);
    fDestroyChange = 1; SendMessageA(hwndKill, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(5, 5));
    CHECK(IsWindow(hwndKill));
    SendMessageA(hwndKill, WM_LBUTTONUP, 0, MAKELPARAM(5, 5));
    CHECK(!IsWindow(hwndKill));
#if !defined(_WIN32) || defined(STARS_UI_SDL)
    {
        SDL_Event event = {0};
        APPMSG msg;
        int cBefore = cChange;
        event.type = SDL_EVENT_MOUSE_BUTTON_DOWN; event.button.windowID = HwndCompatRoot(hwndList)->id;
        event.button.button = SDL_BUTTON_LEFT; event.button.clicks = 1;
        event.button.x = hwndList->rcChild.left + 5; event.button.y = hwndList->rcChild.top + 5;
        CompatRouteEvent(&event);
        while (PeekMessageA(&msg, NULL, 0, 0, PM_REMOVE)) DispatchMessageA(&msg);
        CHECK(GetCapture() == hwndList && cChange == cBefore);
        event.type = SDL_EVENT_MOUSE_BUTTON_UP; CompatRouteEvent(&event);
        while (PeekMessageA(&msg, NULL, 0, 0, PM_REMOVE)) DispatchMessageA(&msg);
        CHECK(!GetCapture() && cChange == cBefore + 1 && SendMessageA(hwndList, LB_GETCURSEL, 0, 0) == 0);
    }
    CHECK(SendMessageA(hwndOwner, LB_ADDSTRING, 0, (LPARAM)"Reset in draw") == 0);
    fResetDraw = 1; InvalidateRect(hwndOwner, NULL, 1); CHECK(UpdateWindow(hwndOwner));
    CHECK(SendMessageA(hwndOwner, LB_GETCOUNT, 0, 0) == 0);
    CHECK(SendMessageA(hwndOwner, LB_ADDSTRING, 0, (LPARAM)"Destroy in draw") == 0);
    fDestroyDraw = 1; InvalidateRect(hwndOwner, NULL, 1); CHECK(UpdateWindow(hwndOwner));
    CHECK(!IsWindow(hwndOwner));
#endif
    CHECK(DestroyWindow(hwnd));
#if !defined(_WIN32) || defined(STARS_UI_SDL)
    StarsCompatShutdown();
#endif
    puts("Win32 list boxes passed");
    return 0;
}
