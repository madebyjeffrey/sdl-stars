#if !defined(_WIN32) || defined(STARS_UI_SDL)
#include "../../compat/win32/src/input_io.h"
#endif
/* Keyboard queue and ANSI input contracts; SDK checks use real SendInput. */
#ifdef STARS_UI_SDL
import stars.win32;
#else
#include <windows.h>
#endif
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <math.h>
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
static BOOL fMock;
static bool rgfKeys[SDL_SCANCODE_COUNT];
static SDL_Keymod modMock;
static SDL_MouseButtonFlags buttonsMock;
static float xMock, yMock;
static const char *pszDriverMock;
const char *SDL_GetCurrentVideoDriver(void);
extern "C" const char *SDLCALL StarsTest_SDL_GetCurrentVideoDriver(void) { return pszDriverMock ? pszDriverMock : SDL_GetCurrentVideoDriver(); }
const bool *SDL_GetKeyboardState(int *c);
SDL_Keymod SDL_GetModState(void);
SDL_MouseButtonFlags SDL_GetGlobalMouseState(float *x, float *y);
extern "C" const bool *SDLCALL StarsTest_SDL_GetKeyboardState(int *c) {
    if (!fMock) return SDL_GetKeyboardState(c);
    if (c) *c = SDL_SCANCODE_COUNT;
    return rgfKeys;
}
extern "C" SDL_Keymod SDLCALL StarsTest_SDL_GetModState(void) { return fMock ? modMock : SDL_GetModState(); }
extern "C" SDL_MouseButtonFlags SDLCALL StarsTest_SDL_GetGlobalMouseState(float *x, float *y) {
    if (!fMock) return SDL_GetGlobalMouseState(x, y);
    if (x) *x = xMock;
    if (y) *y = yMock;
    return buttonsMock;
}
#endif
#define CHECK(f) do { if (!(f)) { fprintf(stderr, "line %d: %s\n", __LINE__, #f); return 1; } } while (0)
static int cWheel;
static HWND hwndWheelLast;
static LRESULT CALLBACK InputProc(HWND hwnd, UINT msg, WPARAM w, LPARAM l) {
    if (msg == WM_MOUSEWHEEL && !GetParent(hwnd)) { cWheel++; hwndWheelLast = hwnd; return 0; }
    return DefWindowProcA(hwnd, msg, w, l);
}
static int TestPoints(HWND hwnd, HINSTANCE hInstance) {
    HWND hwndChild, hwndSibling;
    POINT pt = {5, 6};
    hwndChild = CreateWindowExA(0, "StarsInputContracts", "child", WS_CHILD | WS_VISIBLE,
                            20, 30, 100, 80, hwnd, (HMENU)(INT_PTR)101, hInstance, NULL);
    hwndSibling = CreateWindowExA(0, "StarsInputContracts", "sibling", WS_CHILD | WS_VISIBLE,
                              20, 30, 100, 80, hwnd, (HMENU)(INT_PTR)102, hInstance, NULL);
    CHECK(hwndChild && hwndSibling && ClientToScreen(hwndChild, &pt));
    CHECK(SetWindowPos(hwndChild, HWND_TOP, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE));
    CHECK(WindowFromPoint(pt) == hwndChild);
    SetFocus(hwndChild);
    CHECK(GetFocus() == hwndChild && GetActiveWindow() == hwnd);
    CHECK(SetFocus(NULL) == hwndChild);
    CHECK(GetFocus() == NULL && GetActiveWindow() == hwnd);
    SetFocus(hwndSibling);
    CHECK(GetFocus() == hwndSibling && GetActiveWindow() == hwnd);
    ShowWindow(hwndChild, SW_HIDE);
    CHECK(WindowFromPoint(pt) == hwndSibling);
    ShowWindow(hwndChild, SW_SHOW);
    EnableWindow(hwndChild, 0);
    CHECK(WindowFromPoint(pt) == hwndSibling);
    EnableWindow(hwndChild, 1);
    CHECK(WindowFromPoint(pt) == hwndChild);
    cWheel = 0;
    SendMessageA(hwndChild, WM_MOUSEWHEEL, MAKEWPARAM(0, WHEEL_DELTA), MAKELPARAM(pt.x, pt.y));
    CHECK(cWheel == 1 && hwndWheelLast == hwnd);
    CHECK(DestroyWindow(hwndSibling) && DestroyWindow(hwndChild));
    CHECK(GetActiveWindow() == hwnd);
    return 0;
}
static void Drain(void) {
    APPMSG msg;
    while (PeekMessageA(&msg, NULL, 0, 0, PM_REMOVE)) DispatchMessageA(&msg);
}
static int QueueShift(HWND hwnd) {
#if defined(_WIN32) && !defined(STARS_UI_SDL)
    INPUT rg[2] = {{0}};
    rg[0].type = INPUT_KEYBOARD; rg[0].ki.wVk = VK_LSHIFT;
    rg[1] = rg[0]; rg[1].ki.dwFlags = KEYEVENTF_KEYUP;
    CHECK(SendInput(2, rg, sizeof(INPUT)) == 2);
#else
    SDL_Event event = {0};
    event.type = SDL_EVENT_KEY_DOWN; event.key.windowID = hwnd->id;
    event.key.scancode = SDL_SCANCODE_LSHIFT; event.key.mod = SDL_KMOD_LSHIFT;
    CHECK(SDL_PushEvent(&event));
    event.type = SDL_EVENT_KEY_UP; event.key.mod = SDL_KMOD_NONE;
    CHECK(SDL_PushEvent(&event));
#endif
    return 0;
}
static int WaitKey(HWND hwnd, APPMSG *lpmsg, UINT flags) {
    DWORD ms = GetTickCount();
    do {
        if (PeekMessageA(lpmsg, hwnd, WM_KEYDOWN, WM_KEYUP, flags)) return 0;
#if defined(_WIN32) && !defined(STARS_UI_SDL)
        Sleep(5);
#else
        SDL_Delay(5);
#endif
    } while (GetTickCount() - ms < 2000);
    CHECK(0);
    return 1;
}
#if !defined(_WIN32) || defined(STARS_UI_SDL)
static int SendListWheel(HWND hwndRoot, HWND hwndList, float dy, SDL_MouseWheelDirection direction = SDL_MOUSEWHEEL_NORMAL) {
    SDL_Event event = {0};
    APPMSG msg;
    event.type = SDL_EVENT_MOUSE_WHEEL; event.wheel.windowID = hwndRoot->id;
    event.wheel.mouse_x = 28; event.wheel.mouse_y = 40; event.wheel.y = dy;
    event.wheel.direction = direction;
    CHECK(SDL_PushEvent(&event));
    CHECK(PeekMessageA(&msg, NULL, WM_MOUSEWHEEL, WM_MOUSEWHEEL, PM_REMOVE));
    CHECK(msg.hwnd == hwndList);
    DispatchMessageA(&msg);
    return 0;
}
static int TestWheelList(HWND hwnd, HINSTANCE hInstance) {
    HWND hwndList;
    RECT rc;
    int i;
    hwndList = CreateWindowExA(0, "ListBox", "", WS_CHILD | WS_VISIBLE | WS_VSCROLL | LBS_NOINTEGRALHEIGHT,
                             20, 30, 150, 256, hwnd, (HMENU)(INT_PTR)104, hInstance, NULL);
    CHECK(hwndList);
    // Match the designer's large component rows and pass fractional SDL input
    // through the real translator, queue and list control.
    CHECK(SendMessageA(hwndList, LB_SETITEMHEIGHT, 0, 64) == 0);
    for (i = 0; i < 40; i++) CHECK(SendMessageA(hwndList, LB_ADDSTRING, 0, (LPARAM)"component") == i);
    SendMessageA(hwndList, LB_SETCURSEL, 10, 0);
    SendMessageA(hwndList, LB_SETTOPINDEX, 10, 0);
    SetFocus(hwndList); Drain();
    for (i = 0; i < 8; i++) {
        CHECK(SendListWheel(hwnd, hwndList, -0.125f) == 0);
        CHECK(SendMessageA(hwndList, LB_GETITEMRECT, 10, (LPARAM)&rc) == 1);
        CHECK(rc.top == -(i + 1) * 6 && rc.bottom == 64 - (i + 1) * 6);
        CHECK(SendMessageA(hwndList, LB_GETTOPINDEX, 0, 0) == 10);
    }
    CHECK(SendMessageA(hwndList, LB_GETCURSEL, 0, 0) == 10);
    // The second visible row starts at y=16 after the 48-pixel scroll.
    SendMessageA(hwndList, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(80, 20));
    SendMessageA(hwndList, WM_LBUTTONUP, 0, MAKELPARAM(80, 20));
    CHECK(SendMessageA(hwndList, LB_GETCURSEL, 0, 0) == 11);
    CHECK(SendListWheel(hwnd, hwndList, -1.0f) == 0);
    CHECK(SendMessageA(hwndList, LB_GETITEMRECT, 10, (LPARAM)&rc) == 1 && rc.top == -96);
    CHECK(SendListWheel(hwnd, hwndList, 0.125f) == 0);
    CHECK(SendMessageA(hwndList, LB_GETITEMRECT, 10, (LPARAM)&rc) == 1 && rc.top == -90);
    // Explicit row navigation and content changes discard fractional offsets.
    SendMessageA(hwndList, LB_SETTOPINDEX, 10, 0);
    CHECK(SendMessageA(hwndList, LB_GETITEMRECT, 10, (LPARAM)&rc) == 1 && rc.top == 0);
    // SDL has already applied the user's natural-scrolling setting to dy.
    CHECK(SendListWheel(hwnd, hwndList, 0.125f, SDL_MOUSEWHEEL_FLIPPED) == 0);
    CHECK(SendMessageA(hwndList, LB_GETITEMRECT, 10, (LPARAM)&rc) == 1 && rc.top == 6);
    CHECK(SendListWheel(hwnd, hwndList, -0.125f, SDL_MOUSEWHEEL_FLIPPED) == 0);
    CHECK(SendMessageA(hwndList, LB_GETITEMRECT, 10, (LPARAM)&rc) == 1 && rc.top == 0);
    for (i = 0; i < 16; i++) CHECK(SendListWheel(hwnd, hwndList, -0.015625f) == 0);
    CHECK(SendMessageA(hwndList, LB_GETITEMRECT, 10, (LPARAM)&rc) == 1 && rc.top == -12);
    CHECK(SendListWheel(hwnd, hwndList, 0.25f) == 0);
    CHECK(SendMessageA(hwndList, LB_GETITEMRECT, 10, (LPARAM)&rc) == 1 && rc.top == 0);
    CHECK(SendListWheel(hwnd, hwndList, -0.125f) == 0);
    SendMessageA(hwndList, WM_VSCROLL, SB_LINEDOWN, 0);
    CHECK(SendMessageA(hwndList, LB_GETITEMRECT, 11, (LPARAM)&rc) == 1 && rc.top == 0);
    SendMessageA(hwndList, LB_SETTOPINDEX, 0, 0);
    CHECK(SendListWheel(hwnd, hwndList, 1.0f) == 0);
    CHECK(SendMessageA(hwndList, LB_GETITEMRECT, 0, (LPARAM)&rc) == 1 && rc.top == 0);
    CHECK(SendListWheel(hwnd, hwndList, -0.125f) == 0);
    CHECK(SendMessageA(hwndList, LB_GETITEMRECT, 0, (LPARAM)&rc) == 1 && rc.top == -6);
    CHECK(SendListWheel(hwnd, hwndList, -100.0f) == 0);
    CHECK(SendMessageA(hwndList, LB_GETITEMRECT, 39, (LPARAM)&rc) == 1 && rc.bottom == 256);
    CHECK(SendListWheel(hwnd, hwndList, 0.125f) == 0);
    CHECK(SendMessageA(hwndList, LB_GETITEMRECT, 39, (LPARAM)&rc) == 1 && rc.bottom == 262);
    SendMessageA(hwndList, LB_RESETCONTENT, 0, 0);
    CHECK(SendMessageA(hwndList, LB_ADDSTRING, 0, (LPARAM)"reset") == 0);
    CHECK(SendMessageA(hwndList, LB_GETITEMRECT, 0, (LPARAM)&rc) == 1 && rc.top == 0);
    CHECK(DestroyWindow(hwndList));
    SetFocus(hwnd); Drain();
    return 0;
}
static int TestWheelClicks(HWND hwnd, HINSTANCE hInstance) {
    SDL_Event event = {0};
    HWND hwndChild;
    APPMSG msg;
    POINT pt = {28, 40};
    int i, total = 0;
    hwndChild = CreateWindowExA(0, "StarsInputContracts", "wheel child", WS_CHILD | WS_VISIBLE,
                            20, 30, 100, 80, hwnd, (HMENU)(INT_PTR)103, hInstance, NULL);
    CHECK(hwndChild);
    SetFocus(hwndChild); Drain();
    CHECK(ClientToScreen(hwnd, &pt));
    event.type = SDL_EVENT_MOUSE_WHEEL; event.wheel.windowID = hwnd->id;
    event.wheel.mouse_x = 28; event.wheel.mouse_y = 40;
    event.wheel.y = 0.5f; event.wheel.x = 1;
    CHECK(SDL_PushEvent(&event));
    CHECK(PeekMessageA(&msg, NULL, WM_MOUSEWHEEL, WM_MOUSEWHEEL, PM_REMOVE));
    CHECK(msg.hwnd == hwndChild && GET_WHEEL_DELTA_WPARAM(msg.wParam) == 60);
    CHECK(msg.pt.x == pt.x && msg.pt.y == pt.y && (int16_t)LOWORD(msg.lParam) == pt.x &&
          (int16_t)HIWORD(msg.lParam) == pt.y);
    CHECK(WindowFromPoint(msg.pt) == hwndChild);
    cWheel = 0; DispatchMessageA(&msg);
    CHECK(cWheel == 1 && hwndWheelLast == hwnd);
    CHECK(PeekMessageA(&msg, NULL, WM_MOUSEHWHEEL, WM_MOUSEHWHEEL, PM_REMOVE));
    CHECK(GET_WHEEL_DELTA_WPARAM(msg.wParam) == 120);
    event.wheel.x = 0.5f; event.wheel.y = 1; event.wheel.direction = SDL_MOUSEWHEEL_FLIPPED;
    CHECK(SDL_PushEvent(&event));
    CHECK(PeekMessageA(&msg, NULL, WM_MOUSEWHEEL, WM_MOUSEWHEEL, PM_REMOVE));
    CHECK(GET_WHEEL_DELTA_WPARAM(msg.wParam) == 120);
    CHECK(PeekMessageA(&msg, NULL, WM_MOUSEHWHEEL, WM_MOUSEHWHEEL, PM_REMOVE));
    CHECK(GET_WHEEL_DELTA_WPARAM(msg.wParam) == 60);
    event.wheel.direction = SDL_MOUSEWHEEL_NORMAL; event.wheel.x = 0; event.wheel.y = 0.001f;
    for (i = 0; i < 10; i++) CHECK(SDL_PushEvent(&event));
    while (PeekMessageA(&msg, NULL, WM_MOUSEWHEEL, WM_MOUSEWHEEL, PM_REMOVE))
        total += GET_WHEEL_DELTA_WPARAM(msg.wParam);
    CHECK(total == 1);
    event.wheel.y = 400;
    CHECK(SDL_PushEvent(&event));
    total = 0;
    while (PeekMessageA(&msg, NULL, WM_MOUSEWHEEL, WM_MOUSEWHEEL, PM_REMOVE))
        total += GET_WHEEL_DELTA_WPARAM(msg.wParam);
    CHECK(total == 48000);
    event = (SDL_Event){0}; event.type = SDL_EVENT_MOUSE_BUTTON_DOWN;
    event.button.windowID = hwnd->id; event.button.button = SDL_BUTTON_LEFT;
    event.button.x = 28; event.button.y = 40; event.button.clicks = 2;
    CHECK(SDL_PushEvent(&event));
    CHECK(PeekMessageA(&msg, NULL, WM_LBUTTONDOWN, WM_LBUTTONDBLCLK, PM_REMOVE) && msg.message == WM_LBUTTONDOWN);
    event.button.clicks = 3;
    CHECK(SDL_PushEvent(&event));
    CHECK(PeekMessageA(&msg, NULL, WM_LBUTTONDOWN, WM_LBUTTONDBLCLK, PM_REMOVE));
    CHECK(msg.message == WM_LBUTTONDBLCLK && msg.hwnd == hwndChild && (msg.wParam & MK_LBUTTON));
    CHECK(msg.pt.x == pt.x && msg.pt.y == pt.y);
    CHECK(DestroyWindow(hwndChild));
    SetFocus(hwnd); Drain();
    return 0;
}
static int TestPhysical(void) {
    SHORT w;
    POINT pt;
    const char *pszDriver = SDL_GetCurrentVideoDriver();
    fMock = 1;
    rgfKeys[SDL_SCANCODE_A] = true;
    rgfKeys[SDL_SCANCODE_LSHIFT] = true;
    modMock = SDL_KMOD_RCTRL | SDL_KMOD_LSHIFT;
    buttonsMock = SDL_BUTTON_RMASK;
    w = GetAsyncKeyState('A');
    CHECK(w < 0 && (w & 1));
    CHECK(GetAsyncKeyState('A') < 0 && !(GetAsyncKeyState('A') & 1));
    CHECK(GetAsyncKeyState(VK_CONTROL) < 0 && GetAsyncKeyState(VK_RCONTROL) < 0);
    CHECK(!(GetAsyncKeyState(VK_LCONTROL) & 0x8000));
    CHECK(GetAsyncKeyState(VK_SHIFT) < 0 && GetAsyncKeyState(VK_LSHIFT) < 0);
    CHECK(!(GetAsyncKeyState(VK_RSHIFT) & 0x8000));
    CHECK(GetAsyncKeyState(VK_RBUTTON) < 0 && !(GetAsyncKeyState(VK_LBUTTON) & 0x8000));
    rgfKeys[SDL_SCANCODE_A] = false; modMock = 0; buttonsMock = 0;
    CHECK(GetAsyncKeyState(VK_LSHIFT) < 0 && GetAsyncKeyState(VK_SHIFT) < 0);
    rgfKeys[SDL_SCANCODE_LSHIFT] = false;
    CHECK(!(GetAsyncKeyState('A') & 0x8000) && !(GetAsyncKeyState(VK_CONTROL) & 0x8000));
    CHECK(!(GetAsyncKeyState(VK_RBUTTON) & 0x8000));
    CHECK(GetAsyncKeyState(-1) == 0 && GetAsyncKeyState(256) == 0);
    if (pszDriver && strcmp(pszDriver, "x11") == 0) {
        xMock = -123.75f; yMock = 456.75f;
        CHECK(GetCursorPos(&pt) && pt.x == -123 && pt.y == 456);
    }
    pszDriverMock = "windows"; xMock = -123.75f; yMock = 456.75f;
    CHECK(GetCursorPos(&pt) && pt.x == -123 && pt.y == 456);
    xMock = NAN;
    CHECK(!GetCursorPos(&pt));
    pszDriverMock = "unsupported";
    CHECK(!GetCursorPos(&pt) && GetLastError() == ERROR_NOT_SUPPORTED);
    pszDriverMock = NULL;
    CHECK(!GetCursorPos(NULL));
    fMock = 0;
    return 0;
}
static int TestSnapshots(HWND hwnd) {
    SDL_Event event = {0};
    APPMSG msg;
    POINT pt, expected = {-7, 13};
    int i;
    static const SDL_Scancode rgsc[] = {SDL_SCANCODE_COMMA, SDL_SCANCODE_PERIOD,
        SDL_SCANCODE_LEFTBRACKET, SDL_SCANCODE_RIGHTBRACKET};
    static const UINT rgvk[] = {VK_OEM_COMMA, VK_OEM_PERIOD, VK_OEM_4, VK_OEM_6};
    CompatResetInput();
    event.type = SDL_EVENT_KEY_DOWN; event.key.windowID = hwnd->id;
    event.key.scancode = SDL_SCANCODE_A; event.key.mod = SDL_KMOD_LSHIFT;
    CHECK(SDL_PushEvent(&event));
    event.type = SDL_EVENT_MOUSE_MOTION; event.motion.windowID = hwnd->id;
    event.motion.x = -7; event.motion.y = 13;
    CHECK(SDL_PushEvent(&event));
    event = (SDL_Event){0}; event.type = SDL_EVENT_KEY_UP;
    event.key.windowID = hwnd->id; event.key.scancode = SDL_SCANCODE_A;
    CHECK(SDL_PushEvent(&event));
    SDL_SetModState(SDL_KMOD_NONE);
    CHECK(PeekMessageA(&msg, hwnd, WM_KEYDOWN, WM_KEYDOWN, PM_REMOVE));
    CHECK(GetKeyState('A') < 0 && GetKeyState(VK_SHIFT) < 0 && GetKeyState(VK_LSHIFT) < 0);
    CHECK(PeekMessageA(&msg, hwnd, WM_MOUSEMOVE, WM_MOUSEMOVE, PM_REMOVE));
    CHECK((msg.wParam & MK_SHIFT) && GetKeyState('A') < 0 && GetKeyState(VK_SHIFT) < 0);
    CHECK(PeekMessageA(&msg, hwnd, WM_KEYUP, WM_KEYUP, PM_REMOVE));
    CHECK(!(GetKeyState('A') & 0x8000) && !(GetKeyState(VK_SHIFT) & 0x8000));
    CHECK(ClientToScreen(hwnd, &expected) && GetCursorPos(&pt));
    if (strcmp(SDL_GetCurrentVideoDriver(), "dummy") == 0)
        CHECK(pt.x == expected.x && pt.y == expected.y);
    for (i = 0; i < 4; i++) {
        event.type = SDL_EVENT_KEY_DOWN; event.key.scancode = rgsc[i];
        CHECK(SDL_PushEvent(&event));
        CHECK(PeekMessageA(&msg, hwnd, WM_KEYDOWN, WM_KEYDOWN, PM_REMOVE));
        CHECK(msg.wParam == rgvk[i] && (msg.lParam & 0x00ff0000));
    }
    event.type = SDL_EVENT_KEY_DOWN; event.key.scancode = SDL_SCANCODE_LSHIFT;
    event.key.mod = SDL_KMOD_LSHIFT;
    CHECK(SDL_PushEvent(&event));
    event.key.scancode = SDL_SCANCODE_RSHIFT; event.key.mod = SDL_KMOD_SHIFT;
    CHECK(SDL_PushEvent(&event));
    event.type = SDL_EVENT_KEY_UP; event.key.scancode = SDL_SCANCODE_LSHIFT;
    event.key.mod = SDL_KMOD_RSHIFT;
    CHECK(SDL_PushEvent(&event));
    CHECK(PeekMessageA(&msg, hwnd, WM_KEYDOWN, WM_KEYDOWN, PM_REMOVE));
    CHECK(PeekMessageA(&msg, hwnd, WM_KEYDOWN, WM_KEYDOWN, PM_REMOVE));
    CHECK(PeekMessageA(&msg, hwnd, WM_KEYUP, WM_KEYUP, PM_REMOVE));
    CHECK(GetKeyState(VK_SHIFT) < 0 && GetKeyState(VK_RSHIFT) < 0 && !(GetKeyState(VK_LSHIFT) & 0x8000));
    event.key.scancode = SDL_SCANCODE_RSHIFT; event.key.mod = 0;
    CHECK(SDL_PushEvent(&event));
    CHECK(PeekMessageA(&msg, hwnd, WM_KEYUP, WM_KEYUP, PM_REMOVE));
    CHECK(!(GetKeyState(VK_SHIFT) & 0x8000));
    event.type = SDL_EVENT_KEY_DOWN; event.key.scancode = SDL_SCANCODE_LALT;
    event.key.mod = SDL_KMOD_LALT;
    CHECK(SDL_PushEvent(&event));
    CHECK(PeekMessageA(&msg, hwnd, WM_SYSKEYDOWN, WM_SYSKEYDOWN, PM_REMOVE));
    CHECK(msg.wParam == VK_MENU && !(msg.lParam & (1u << 29)) && GetKeyState(VK_MENU) < 0);
    event.type = SDL_EVENT_KEY_UP; event.key.mod = 0;
    CHECK(SDL_PushEvent(&event));
    CHECK(PeekMessageA(&msg, hwnd, WM_SYSKEYUP, WM_SYSKEYUP, PM_REMOVE));
    CHECK(msg.wParam == VK_MENU && (msg.lParam & (1u << 29)) && !(GetKeyState(VK_MENU) & 0x8000));
    event.type = SDL_EVENT_KEY_DOWN; event.key.scancode = SDL_SCANCODE_CAPSLOCK;
    event.key.mod = SDL_KMOD_CAPS;
    CHECK(SDL_PushEvent(&event));
    CHECK(PeekMessageA(&msg, hwnd, WM_KEYDOWN, WM_KEYDOWN, PM_REMOVE));
    CHECK(GetKeyState(VK_CAPITAL) < 0 && (GetKeyState(VK_CAPITAL) & 1));
    event.type = SDL_EVENT_KEY_UP;
    CHECK(SDL_PushEvent(&event));
    CHECK(PeekMessageA(&msg, hwnd, WM_KEYUP, WM_KEYUP, PM_REMOVE));
    CHECK(!(GetKeyState(VK_CAPITAL) & 0x8000) && (GetKeyState(VK_CAPITAL) & 1));
    event = (SDL_Event){0}; event.type = SDL_EVENT_TEXT_INPUT;
    event.text.windowID = hwnd->id;
    event.text.text = "A\xc3\xa9\xe2\x82\xac\xe2\x80\x94\xf0\x9f\x98\x80";
    CHECK(SDL_PushEvent(&event));
    { const DWORD rgch[] = {'A', 0xe9, 0x20ac, 0x2014, 0x1f600};
      for (i = 0; i < 5; i++) {
          CHECK(PeekMessageA(&msg, hwnd, WM_CHAR, WM_CHAR, PM_REMOVE));
          CHECK(msg.wParam == rgch[i]);
      }
    }
    event.text.text = "prefix\xe2\x82";
    CHECK(SDL_PushEvent(&event));
    CHECK(!PeekMessageA(&msg, hwnd, WM_CHAR, WM_CHAR, PM_REMOVE));
    event.text.text = "\xed\xa0\x80";
    CHECK(SDL_PushEvent(&event));
    CHECK(!PeekMessageA(&msg, hwnd, WM_CHAR, WM_CHAR, PM_REMOVE));
    event = (SDL_Event){0}; event.type = SDL_EVENT_WINDOW_FOCUS_LOST; event.window.windowID = hwnd->id;
    CompatRouteEvent(&event); Drain();
    CHECK(!(GetKeyState(VK_OEM_COMMA) & 0x8000));
    return 0;
}
#endif
int main(void) {
    WNDCLASS wc = {0};
    HWND hwnd;
    HINSTANCE hInstance;
    APPMSG msg;
    POINT pt;
    SHORT w;
    int i;
    static const UINT rgControl[] = {VK_BACK, VK_TAB, VK_RETURN, VK_ESCAPE};
    static const UINT rgScan[] = {0x0e, 0x0f, 0x1c, 0x01};
#if !defined(_WIN32) || defined(STARS_UI_SDL)
    COMPATINPUTIO io_compatinputio;
    io_compatinputio.pfnGetKeyboardState = StarsTest_SDL_GetKeyboardState;
    io_compatinputio.pfnGetModState = StarsTest_SDL_GetModState;
    io_compatinputio.pfnGetGlobalMouseState = StarsTest_SDL_GetGlobalMouseState;
    io_compatinputio.pfnGetCurrentVideoDriver = StarsTest_SDL_GetCurrentVideoDriver;
    COMPATINPUTIOSCOPE scope_compatinputio(io_compatinputio);
#endif

#if defined(_WIN32) && !defined(STARS_UI_SDL)
    hInstance = GetModuleHandleA(NULL);
#else
    hInstance = (HINSTANCE)(UINT_PTR)1;
#endif
    wc.hInstance = hInstance; wc.lpszClassName = "StarsInputContracts"; wc.lpfnWndProc = InputProc; wc.style = CS_DBLCLKS;
    CHECK(RegisterClassA(&wc));
    hwnd = CreateWindowExA(0, wc.lpszClassName, "input", WS_POPUP | WS_VISIBLE, 40, 50, 320, 240,
                        NULL, NULL, hInstance, NULL);
    CHECK(hwnd);
#if defined(_WIN32) && !defined(STARS_UI_SDL)
    CHECK(SetForegroundWindow(hwnd));
#endif
    CHECK(TestPoints(hwnd, hInstance) == 0);
    SetFocus(hwnd); Drain();
    CHECK(!(GetKeyState(VK_SHIFT) & 0x8000));
    CHECK(QueueShift(hwnd) == 0);
    CHECK(WaitKey(hwnd, &msg, PM_NOREMOVE) == 0 && msg.message == WM_KEYDOWN);
    CHECK(!(GetKeyState(VK_SHIFT) & 0x8000));
    CHECK(!(GetAsyncKeyState(VK_SHIFT) & 0x8000));
    CHECK(WaitKey(hwnd, &msg, PM_REMOVE) == 0 && msg.wParam == VK_SHIFT);
    CHECK(GetKeyState(VK_SHIFT) < 0 && GetKeyState(VK_LSHIFT) < 0);
    CHECK(WaitKey(hwnd, &msg, PM_REMOVE) == 0 && msg.message == WM_KEYUP);
    CHECK(!(GetKeyState(VK_SHIFT) & 0x8000));
    w = GetKeyState('Z');
    CHECK(PostMessageA(hwnd, WM_KEYDOWN, 'Z', 1));
    CHECK(PeekMessageA(&msg, hwnd, WM_KEYDOWN, WM_KEYDOWN, PM_REMOVE));
    CHECK(GetKeyState('Z') == w);
    for (i = 0; i < 4; i++) {
        CHECK(PostMessageA(hwnd, WM_KEYDOWN, rgControl[i], (rgScan[i] << 16) | 1));
        CHECK(PeekMessageA(&msg, hwnd, WM_KEYDOWN, WM_KEYDOWN, PM_REMOVE));
        CHECK(TranslateMessage(&msg));
        CHECK(PeekMessageA(&msg, hwnd, WM_CHAR, WM_CHAR, PM_REMOVE) && msg.wParam == rgControl[i]);
    }
#if defined(_WIN32) && !defined(STARS_UI_SDL)
    CHECK(SetCursorPos(120, 130) && GetCursorPos(&pt) && pt.x == 120 && pt.y == 130);
#else
    (void)pt;
    if (strcmp(SDL_GetCurrentVideoDriver(), "x11") == 0) {
        CHECK(SDL_WarpMouseGlobal(120, 130));
        CHECK(GetCursorPos(&pt) && pt.x == 120 && pt.y == 130);
        Drain();
    }
    CHECK(TestSnapshots(hwnd) == 0 && TestPhysical() == 0 && TestWheelList(hwnd, hInstance) == 0 && TestWheelClicks(hwnd, hInstance) == 0);
#endif
    CHECK(DestroyWindow(hwnd));
#if !defined(_WIN32) || defined(STARS_UI_SDL)
    StarsCompatShutdown();
    CHECK(GetKeyState('A') == 0 && GetAsyncKeyState('A') == 0);
#endif
    puts("Win32 input state contracts passed");
    return 0;
}
