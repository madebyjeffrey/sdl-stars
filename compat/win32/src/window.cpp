#include <SDL3/SDL.h>
#include <algorithm>
#include <array>
#include <cerrno>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <memory>
#include <optional>
#include <span>
#include <string_view>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>
/* C++20 adaptation of Free API src/winuser_window.cpp and WindowRegistry.
 * Copyright (c) 2026 Robert Vokac. MIT license: ../LICENSE.free-api.
 * Stars adaptation: retained class data, independent handles and reentrant teardown.
 */
import stars.win32;
#include <limits>
#include <cstdlib>
#include <new>
#include <cstring>
#include <string>

static COMPATCLASS *lpClasses;
static HWND lpWindows, hwndFocus, hwndActive, hwndFirstTop, hwndModalDialog;
static unsigned int atomNext = 1;
static std::uint64_t idInspectNext;
static bool fVideoOwned, fShutdown, fResizeWatch, fLiveResize;
static bool fDialogSequence;
static HWND hwndSequenceOwner;
static NATIVEOWNER<SDL_Window, FreeCompatWindow> lpSequenceWindow;
static NATIVEOWNER<SDL_Renderer, FreeCompatRenderer> lpSequenceRenderer;
static NATIVEOWNER<SDL_Texture, FreeCompatTexture> lpSequenceTexture;
static NATIVEOWNER<SDL_Surface, FreeCompatSurface> lpSequenceCanvas, lpSequenceComposite;
static int iSequenceScale;
static bool fSequenceOwnerEnabled;
static HWND hwndSequenceFocus;

void FreeCompatWindow(SDL_Window *lpWindow) noexcept {
    // Cocoa can expose hidden application windows when an attached dialog is
    // destroyed. HWND teardown already handles owned windows and focus.
    if (lpWindow && SDL_GetWindowParent(lpWindow) &&
        !(SDL_GetWindowFlags(lpWindow) & (SDL_WINDOW_POPUP_MENU | SDL_WINDOW_TOOLTIP)))
        SDL_SetWindowParent(lpWindow, nullptr);
    SDL_DestroyWindow(lpWindow);
}

void FreeCompatRenderer(SDL_Renderer *lp) noexcept { SDL_DestroyRenderer(lp); }
void FreeCompatTexture(SDL_Texture *lp) noexcept { SDL_DestroyTexture(lp); }

static void DestroySequenceWindow(void) {
    lpSequenceTexture.reset();
    lpSequenceCanvas.reset();
    lpSequenceComposite.reset();
    lpSequenceRenderer.reset();
    lpSequenceWindow.reset();
    iSequenceScale = 0;
}

bool FCompatNativeTitle(SDL_Window *lpWindow, LPCSTR pszTitle) {
    if (!FUtf8Valid(pszTitle)) return 0;
    if (SDL_GetWindowFlags(lpWindow) & (SDL_WINDOW_POPUP_MENU | SDL_WINDOW_TOOLTIP)) return 1;
    return CompatWindowIO().pfnSetWindowTitle(lpWindow, pszTitle);
}

bool StarsCompatSetWindowTitleUtf8(HWND hwnd, std::string_view psz) {
    return win32::SetWindowTextA(hwnd, std::string{psz}.c_str());
}

static bool FNativePositionable(SDL_Window *lpWindow) {
    const char *pszDriver = CompatInputIO().pfnGetCurrentVideoDriver();
    return !pszDriver || std::strcmp(pszDriver, "wayland") ||
           (SDL_GetWindowFlags(lpWindow) & (SDL_WINDOW_POPUP_MENU | SDL_WINDOW_TOOLTIP));
}

static std::optional<POINT> FNativePosition(SDL_Window *lpWindow) {
    int x, y;
    std::int64_t xWide = 0, yWide = 0;

    do {
        // Wayland has no desktop origin for toplevels. Use an owner-local
        // origin; popup positions still come from the compositor.
        x = y = 0;
        if (FNativePositionable(lpWindow) && !SDL_GetWindowPosition(lpWindow, &x, &y)) return std::nullopt;
        xWide += x; yWide += y;
        if (!(SDL_GetWindowFlags(lpWindow) & (SDL_WINDOW_POPUP_MENU | SDL_WINDOW_TOOLTIP))) break;
        lpWindow = SDL_GetWindowParent(lpWindow);
    } while (lpWindow);
    if (xWide < std::numeric_limits<std::int32_t>::min() || xWide > std::numeric_limits<std::int32_t>::max() || yWide < std::numeric_limits<std::int32_t>::min() || yWide > std::numeric_limits<std::int32_t>::max()) return std::nullopt;
    return POINT{static_cast<LONG>(xWide), static_cast<LONG>(yWide)};
}

void CompatRestoreOwnerFocus(HWND hwndOwner, HWND hwndSaved) {
    HWND hwnd, hwndRoot, hwndCurrent;
    win32::MSG msg;

    if (fShutdown || win32::PeekMessageA(&msg, nullptr, win32::WM_QUIT, win32::WM_QUIT, win32::PM_NOREMOVE)) return;
    hwnd = win32::IsWindowVisible(hwndSaved) && win32::IsWindowEnabled(hwndSaved) ? hwndSaved : hwndOwner;
    hwndRoot = HwndCompatRoot(hwnd);
    if (!hwndRoot || hwndRoot->fDestroying || !win32::IsWindowVisible(hwndRoot) ||
        !win32::IsWindowEnabled(hwndRoot) || win32::IsIconic(hwndRoot) || (hwndRoot->dwExStyle & win32::WS_EX_NOACTIVATE)) return;
    // Teardown/enable callbacks may have opened another window. Keep its focus.
    hwndCurrent = win32::GetActiveWindow();
    if (hwndCurrent && hwndCurrent != hwndRoot) return;
    hwndCurrent = win32::GetFocus();
    if (hwndCurrent != hwndRoot && HwndCompatRoot(hwndCurrent) == hwndRoot) hwnd = hwndCurrent;
    // SetFocus updates wrapper state; Cocoa also needs native activation after
    // the modal owner becomes focusable again.
    SDL_RaiseWindow(hwndRoot->lpWindow.get());
    if (win32::IsWindow(hwnd) && win32::IsWindowEnabled(hwnd)) win32::SetFocus(hwnd);
}

bool StarsCompatBeginDialogSequence(HWND hwndOwner) {
    if (!SDL_IsMainThread() || fDialogSequence || (hwndOwner && !win32::IsWindow(hwndOwner))) return 0;
    fDialogSequence = 1;
    hwndSequenceOwner = hwndOwner ? HwndCompatRoot(hwndOwner) : nullptr;
    fSequenceOwnerEnabled = hwndSequenceOwner && win32::IsWindowEnabled(hwndSequenceOwner);
    hwndSequenceFocus = win32::GetFocus();
    return 1;
}

bool FCompatPendingDialogSequence(HWND hwndOwner) {
    return fDialogSequence && lpSequenceWindow.get() && hwndOwner == hwndSequenceOwner;
}

void StarsCompatEndDialogSequence(void) {
    HWND hwndOwner = hwndSequenceOwner, hwndFocus = hwndSequenceFocus;
    bool fEnable = fSequenceOwnerEnabled;

    if (!SDL_IsMainThread()) return;
    DestroySequenceWindow();
    hwndSequenceOwner = nullptr;
    fDialogSequence = 0;
    fSequenceOwnerEnabled = 0;
    hwndSequenceFocus = nullptr;
    // Owner notifications can start another modal sequence. Retire this one's
    // state before callbacks so they cannot borrow already-destroyed resources.
    if (!fShutdown) {
        if (fEnable && win32::IsWindow(hwndOwner)) win32::EnableWindow(hwndOwner, 1);
        if (!fDialogSequence) CompatRestoreOwnerFocus(hwndOwner, hwndFocus);
    }
}

static void UpdateCompatLiveResize(SDL_Event *lpevent) {
    HWND lpwin;
    RECT rc;

    if (!SDL_IsMainThread() || fShutdown || fLiveResize ||
        lpevent->type != SDL_EVENT_WINDOW_EXPOSED) return;
    lpwin = LpCompatWindowFromId(lpevent->window.windowID);
    if (!lpwin || !lpwin->fCreated || !win32::GetClientRect(lpwin, &rc)) return;
    if (!lpwin->fVisible) {
        // A reused wizard window stays native-visible while its next logical
        // page initializes. Exposure must restore the retained completed frame.
        if (lpwin->fDeferPresent && !(SDL_GetWindowFlags(lpwin->lpWindow.get()) & SDL_WINDOW_HIDDEN))
            FCompatRefreshPresent(lpwin);
        return;
    }
    if (lpevent->window.data1 != 1 || CCompatDispatch() != 0) {
        FCompatRefreshPresent(lpwin);
        return;
    }
    // SDL permits application drawing from a watcher during native live resize.
    StarsRestore<bool> restoreResize(fLiveResize);
    COMPATPRESENTSCOPE deferPresent(lpwin);
    fLiveResize = 1;
    win32::SendMessageA(lpwin, win32::WM_SIZE, win32::IsZoomed(lpwin) ? win32::SIZE_MAXIMIZED : win32::SIZE_RESTORED,
                 win32::MAKELPARAM(rc.right, rc.bottom));
    if (win32::IsWindow(lpwin) && !FStarsErrorPending()) {
        win32::InvalidateRect(lpwin, nullptr, 1);
        FCompatPaintTree(lpwin);
        if (win32::IsWindow(lpwin) && !FStarsErrorPending()) {
            deferPresent.Close();
            FCompatPresent(lpwin);
        }
    }
}

static bool SDLCALL FWatchLiveResize(void *lpv, SDL_Event *lpevent) noexcept {
    static_cast<void>(lpv);
    CompatInvokeCleanup([lpevent] { UpdateCompatLiveResize(lpevent); }, nullptr);
    return true;
}

bool FCompatVideo(void) {
    if (!SDL_IsMainThread() || fShutdown) return 0;
    if (!(SDL_WasInit(SDL_INIT_VIDEO) & SDL_INIT_VIDEO)) {
        if (!SDL_InitSubSystem(SDL_INIT_VIDEO)) return 0;
        fVideoOwned = 1;
    }
    if (!fResizeWatch) {
        if (!SDL_AddEventWatch(FWatchLiveResize, nullptr)) return 0;
        fResizeWatch = 1;
    }
    CompatStartAsyncMessages();
    return 1;
}

HWND LpCompatWindow(HWND hwnd) {
    HWND lpwin;

    if (!SDL_IsMainThread())
        return nullptr;
    for (lpwin = lpWindows; lpwin; lpwin = lpwin->lpNext)
        if (lpwin == hwnd && lpwin->fAlive)
            return lpwin;
    return nullptr;
}

HWND HwndCompatRegistry(void) { return lpWindows; }

HWND LpCompatWindowFromId(SDL_WindowID id) {
    HWND lpwin;

    for (lpwin = lpWindows; lpwin; lpwin = lpwin->lpNext)
        if (lpwin->fAlive && lpwin->lpWindow.get() && lpwin->id == id)
            return lpwin;
    return nullptr;
}

bool CompatPeekPaint(LPMSG lpmsg, HWND hwnd, UINT msgMin, UINT msgMax) {
    HWND lpwin;

    if (reinterpret_cast<INT_PTR>(hwnd) == -1 || ((msgMin != 0 || msgMax != 0) &&
        (win32::WM_PAINT < msgMin || win32::WM_PAINT > msgMax)))
        return 0;
    for (lpwin = lpWindows; lpwin; lpwin = lpwin->lpNext) {
        if (!lpwin->fAlive || !win32::IsWindowVisible(lpwin) || !lpwin->fUpdate || lpwin->hdcPaint ||
            (hwnd && hwnd != lpwin && !win32::IsChild(hwnd, lpwin)))
            continue;
        *lpmsg = {};
        lpmsg->hwnd = lpwin;
        lpmsg->message = win32::WM_PAINT;
        lpmsg->time = win32::GetTickCount();
        return 1;
    }
    return 0;
}

static COMPATCLASS *LpFindClass(LPCSTR pszClass, HINSTANCE hInstance) {
    COMPATCLASS *lpclass;
    UINT_PTR idClass = reinterpret_cast<UINT_PTR>(pszClass);

    if (!pszClass)
        return nullptr;
    for (lpclass = lpClasses; lpclass; lpclass = lpclass->lpNext)
        if (lpclass->wc.hInstance == hInstance &&
            ((idClass <= std::numeric_limits<std::uint16_t>::max() && lpclass->atom == idClass) ||
             (idClass > std::numeric_limits<std::uint16_t>::max() && SDL_strcasecmp(lpclass->pszClass.get(), pszClass) == 0)))
            return lpclass;
    return nullptr;
}

ATOM win32::RegisterClassA(const WNDCLASSA *lpwc) {
    COMPATCLASS *lpclass;

    if (!SDL_IsMainThread() || fShutdown || !lpwc || !lpwc->lpfnWndProc ||
        reinterpret_cast<UINT_PTR>(lpwc->lpszClassName) <= std::numeric_limits<std::uint16_t>::max() ||
        !FUtf8Valid(lpwc->lpszClassName) ||
        lpwc->cbWndExtra < 0 || lpwc->cbClsExtra < 0 || atomNext > std::numeric_limits<std::uint16_t>::max())
        return 0;
    if (LpFindClass(lpwc->lpszClassName, lpwc->hInstance)) {
        SDL_SetError("Win32 class already registered");
        return 0;
    }
    lpclass = new (std::nothrow) COMPATCLASS{};
    if (!lpclass)
        return 0;
    lpclass->wc = *lpwc;
    lpclass->pszClass.reset(SDL_strdup(lpwc->lpszClassName));
    if (reinterpret_cast<UINT_PTR>(lpwc->lpszMenuName) > std::numeric_limits<std::uint16_t>::max())
        lpclass->pszMenu.reset(SDL_strdup(lpwc->lpszMenuName));
    if (lpwc->cbClsExtra != 0)
        lpclass->rgbExtra.reset(static_cast<BYTE *>(std::calloc(1, static_cast<std::size_t>(lpwc->cbClsExtra))));
    if (!lpclass->pszClass || (reinterpret_cast<UINT_PTR>(lpwc->lpszMenuName) > std::numeric_limits<std::uint16_t>::max() && !lpclass->pszMenu) ||
        (lpwc->cbClsExtra != 0 && !lpclass->rgbExtra)) {
        delete lpclass;
        return 0;
    }
    lpclass->wc.lpszClassName = lpclass->pszClass.get();
    if (lpclass->pszMenu)
        lpclass->wc.lpszMenuName = lpclass->pszMenu.get();
    lpclass->atom = static_cast<ATOM>(atomNext++);
    lpclass->lpNext = lpClasses;
    lpClasses = lpclass;
    return lpclass->atom;
}

static void UnlinkCompatZ(HWND hwnd) {
    HWND *lphwndFirst = hwnd->hwndParent ? &hwnd->hwndParent->hwndFirstChild : &hwndFirstTop;
    if (hwnd->hwndZPrev) hwnd->hwndZPrev->hwndZNext = hwnd->hwndZNext;
    else if (*lphwndFirst == hwnd) *lphwndFirst = hwnd->hwndZNext;
    if (hwnd->hwndZNext) hwnd->hwndZNext->hwndZPrev = hwnd->hwndZPrev;
    hwnd->hwndZPrev = hwnd->hwndZNext = nullptr;
}

static void InsertCompatZ(HWND hwnd, HWND hwndAfter) {
    HWND *lphwndFirst = hwnd->hwndParent ? &hwnd->hwndParent->hwndFirstChild : &hwndFirstTop;
    hwnd->hwndZPrev = hwndAfter;
    hwnd->hwndZNext = hwndAfter ? hwndAfter->hwndZNext : *lphwndFirst;
    if (hwnd->hwndZNext) hwnd->hwndZNext->hwndZPrev = hwnd;
    if (hwndAfter) hwndAfter->hwndZNext = hwnd;
    else *lphwndFirst = hwnd;
}

static HWND HwndCompatLast(HWND hwndFirst) {
    if (hwndFirst) while (hwndFirst->hwndZNext) hwndFirst = hwndFirst->hwndZNext;
    return hwndFirst;
}

static void DestroyCompatWindow(HWND lpwin, bool fDestroyMessage, bool fNotify) {
    HWND lpchild;
    HWND hwndParent = lpwin->hwndParent;
    HWND hwndOwner = lpwin->hwndOwner, hwndSaved = lpwin->hwndRestoreFocus;
    bool fRestore = fNotify && !hwndParent && lpwin->fVisible && !(lpwin->dwExStyle & win32::WS_EX_NOACTIVATE) &&
        (win32::GetActiveWindow() == lpwin || (lpwin->lpWindow.get() && SDL_GetKeyboardFocus() == lpwin->lpWindow.get()));

    lpwin->fDestroying = 1;
    if (fNotify && (win32::GetCapture() == lpwin || win32::IsChild(lpwin, win32::GetCapture()))) win32::ReleaseCapture();
    if (fNotify && (win32::GetFocus() == lpwin || win32::IsChild(lpwin, win32::GetFocus()))) win32::SetFocus(nullptr);
    lpwin->fVisible = 0;
    if (fDestroyMessage && !(lpwin->dwExStyle & win32::WS_EX_NOPARENTNOTIFY) && hwndParent && !hwndParent->fDestroying)
        win32::SendMessageA(hwndParent, win32::WM_PARENTNOTIFY, win32::MAKEWPARAM(win32::WM_DESTROY, lpwin->idChild), reinterpret_cast<LPARAM>(lpwin));
    if (fDestroyMessage)
        win32::SendMessageA(lpwin, win32::WM_DESTROY, 0, 0);
    // WM_DESTROY sees live children; WM_NCDESTROY follows their teardown.
    for (lpchild = lpWindows; lpchild; lpchild = lpchild->lpNext)
        if (lpchild->fAlive && !lpchild->fDestroying &&
            (lpchild->hwndParent == lpwin || lpchild->hwndOwner == lpwin)) {
            if (fNotify) win32::DestroyWindow(lpchild);
            else DestroyCompatWindow(lpchild, false, false);
        }
    if (fNotify) win32::SendMessageA(lpwin, win32::WM_NCDESTROY, 0, 0);
    CompatPurgeMessages(lpwin);
    CompatPurgeTimers(lpwin);
    if (hwndFocus == lpwin)
        hwndFocus = nullptr;
    if (hwndActive == lpwin)
        hwndActive = nullptr;
    CompatDestroyWindowMenu(lpwin);
    if (lpwin->fKeepNative && fDialogSequence && lpwin->hwndOwner == hwndSequenceOwner &&
        lpwin->lpWindow.get() && !lpSequenceWindow.get()) {
        SDL_StopTextInput(lpwin->lpWindow.get());
        lpSequenceWindow.reset(lpwin->lpWindow.release());
        lpSequenceRenderer.reset(lpwin->lpRenderer.release());
        // Keep the completed frame available while the next page is built.
        lpSequenceTexture.reset(lpwin->lpTexture.release());
        lpSequenceCanvas.reset(lpwin->lpCanvas.release());
        lpSequenceComposite.reset(lpwin->lpComposite.release());
        iSequenceScale = lpwin->iCanvasScale;
    }
    CompatDestroyPaint(lpwin);
    CompatDestroyDialog(lpwin);
    // Silent shutdown skips application callbacks; control storage still closes.
    // Control-owned storage must still be released on that silent path.
    CompatDestroyList(lpwin);
    CompatDestroyToolbar(lpwin);
    lpwin->lpcombo.reset();
    lpwin->lpControlBinding.reset();
    SDL_free(lpwin->pszEditComposition); lpwin->pszEditComposition = nullptr;
    lpwin->cchEditComposition = 0;
    SDL_free(lpwin->pszEditUndo);
    lpwin->pszEditUndo = nullptr; lpwin->cchEditUndo = 0;
    if (lpwin->lpWindow) SDL_StopTextInput(lpwin->lpWindow.get());
    lpwin->lpWindow.reset();
    lpwin->rgbExtra.reset();
    SDL_free(lpwin->pszTitle);
    lpwin->pszTitle = nullptr; lpwin->cchTitle = 0;
    UnlinkCompatZ(lpwin);
    lpwin->fAlive = 0;
    if (fRestore) CompatRestoreOwnerFocus(hwndOwner, hwndSaved);
    if (fNotify && win32::IsWindowVisible(hwndParent) && !hwndParent->fDestroying)
        FCompatPresent(hwndParent);
    // Keep a small handle token until shutdown so stale HWNDs cannot alias a new window.
}

static bool FFullscreenPopup(DWORD dwStyle, DWORD dwExStyle, HMENU hMenu, int x, int y, int dx, int dy) {
    SDL_Rect rc = {x, y, dx, dy}, rcDisplay;
    SDL_DisplayID id;

    if (!(dwStyle & win32::WS_POPUP) || (dwStyle & (win32::WS_CHILD | win32::WS_CAPTION | win32::WS_THICKFRAME)) ||
        (dwExStyle & win32::WS_EX_NOACTIVATE) || hMenu || dx <= 0 || dy <= 0) return 0;
    id = SDL_GetDisplayForRect(&rc);
    return id && SDL_GetDisplayBounds(id, &rcDisplay) &&
           x == rcDisplay.x && y == rcDisplay.y && dx == rcDisplay.w && dy == rcDisplay.h;
}

HWND win32::CreateWindowExA(DWORD dwExStyle, LPCSTR pszClass, LPCSTR pszTitle, DWORD dwStyle,
                            int x, int y, int dx, int dy, HWND hwndParent, HMENU hMenu,
                            HINSTANCE hInstance, LPVOID lpParam) {
    COMPATCLASS *lpclass;
    HWND lpwin, lpparent, lpancestor;
    int cDepth = 0;
    bool fChild = (dwStyle & win32::WS_CHILD) != 0;
    bool fReuse = false;
    bool fNativePopup = false;
    bool fModalDialog = false;
    const char *pszNative;
    const std::string_view szTitle{pszTitle ? pszTitle : ""};
    int cxReuse, cyReuse;
    RECT rcOwner;
    SDL_WindowFlags flags = SDL_WINDOW_HIDDEN | SDL_WINDOW_HIGH_PIXEL_DENSITY;
    CREATESTRUCTA cs;
    RECT rcClient, rcWindow;
    LRESULT lr;

    if (pszTitle && !FUtf8Valid(szTitle)) {
        SDL_SetError("Window text is invalid UTF-8");
        return nullptr;
    }
    if (!SDL_IsMainThread() || fShutdown || idInspectNext == std::numeric_limits<std::uint64_t>::max())
        return nullptr;
    lpparent = LpCompatWindow(hwndParent);
    if ((hwndParent && (!lpparent || lpparent->fDestroying)) ||
        (fChild && !lpparent) || (!fChild && hMenu && !win32::IsMenu(hMenu)) || (dwExStyle & ~(win32::WS_EX_TOPMOST | win32::WS_EX_NOACTIVATE | win32::WS_EX_NOPARENTNOTIFY | win32::WS_EX_CLIENTEDGE | win32::WS_EX_CONTROLPARENT))) {
        SDL_SetError("Invalid parent, top-level menu or unsupported extended style");
        return nullptr;
    }
    for (lpancestor = lpparent; lpancestor; lpancestor =
         lpancestor->hwndParent ? lpancestor->hwndParent : lpancestor->hwndOwner)
        if (++cDepth >= 64) {
            SDL_SetError("Window nesting limit exceeded");
            return nullptr;
        }
    lpclass = LpFindClass(pszClass, hInstance);
    if (!lpclass && FCompatControlClass(pszClass, hInstance)) lpclass = LpFindClass(pszClass, hInstance);
    if (!lpclass) {
        SDL_SetError("Win32 class not registered");
        return nullptr;
    }
    if (!FCompatVideo()) return nullptr;
    fModalDialog = reinterpret_cast<UINT_PTR>(pszClass) > std::numeric_limits<std::uint16_t>::max() &&
                   !std::strcmp(pszClass, "#32770") && FCompatDialogCreateModal(lpParam) &&
                   !std::strcmp(CompatInputIO().pfnGetCurrentVideoDriver(), "cocoa");
    if (dx == win32::CW_USEDEFAULT) {
        // Default width selects both dimensions; Stars passes zero height
        // with its initial frame's CW_USEDEFAULT width.
        dx = (dwStyle & (win32::WS_CHILD | win32::WS_POPUP)) ? 0 : 640;
        dy = (dwStyle & (win32::WS_CHILD | win32::WS_POPUP)) ? 0 : 480;
    }
    if (dy == win32::CW_USEDEFAULT)
        dy = fChild ? 0 : 480;
    if (fChild) {
        if (x == win32::CW_USEDEFAULT) x = 0;
        if (y == win32::CW_USEDEFAULT) y = 0;
    }
    if (dx < 0) dx = 0;
    if (dy < 0) dy = 0;
    if (dwStyle & win32::WS_THICKFRAME)
        flags |= SDL_WINDOW_RESIZABLE;
    // WS_CAPTION combines WS_BORDER and WS_DLGFRAME; a border alone has no title bar.
    if ((dwStyle & win32::WS_POPUP) && (dwStyle & win32::WS_CAPTION) != win32::WS_CAPTION)
        flags |= SDL_WINDOW_BORDERLESS;
    lpwin = new (std::nothrow) win32::HWND__{};
    if (!lpwin)
        return nullptr;
    if (lpclass->wc.cbWndExtra != 0)
        lpwin->rgbExtra.reset(static_cast<BYTE *>(std::calloc(1, static_cast<std::size_t>(lpclass->wc.cbWndExtra))));
    if (lpclass->wc.cbWndExtra != 0 && !lpwin->rgbExtra) {
        delete lpwin;
        return nullptr;
    }
    lpwin->pszTitle = SDL_strdup(pszTitle ? pszTitle : "");
    if (!lpwin->pszTitle) {
        lpwin->rgbExtra.reset();
        delete lpwin;
        return nullptr;
    }
    lpwin->cchTitle = szTitle.size();
    if (fChild) {
        if (static_cast<std::int64_t>(x) + dx > std::numeric_limits<std::int32_t>::max() || static_cast<std::int64_t>(y) + dy > std::numeric_limits<std::int32_t>::max()) {
            SDL_free(lpwin->pszTitle);
            lpwin->rgbExtra.reset();
            delete lpwin;
            return nullptr;
        }
        lpwin->hwndParent = lpparent;
        lpwin->idChild = reinterpret_cast<LONG_PTR>(hMenu);
        win32::SetRect(&lpwin->rcChild, x, y, x + dx, y + dy);
    } else {
        lpwin->hwndOwner = lpparent ? HwndCompatRoot(lpparent) : nullptr;
        if (lpwin->hwndOwner && HwndCompatRoot(win32::GetFocus()) == lpwin->hwndOwner)
            lpwin->hwndRestoreFocus = win32::GetFocus();
        if (lpwin->hwndOwner && (lpwin->hwndOwner->dwExStyle & win32::WS_EX_TOPMOST)) dwExStyle |= win32::WS_EX_TOPMOST;
        if (dwExStyle & win32::WS_EX_TOPMOST) flags |= SDL_WINDOW_ALWAYS_ON_TOP;
        if ((dwExStyle & win32::WS_EX_NOACTIVATE) || (dwStyle & win32::WS_DISABLED)) flags |= SDL_WINDOW_NOT_FOCUSABLE;
        if (fDialogSequence && lpSequenceWindow.get() && lpwin->hwndOwner == hwndSequenceOwner &&
            reinterpret_cast<UINT_PTR>(pszClass) > std::numeric_limits<std::uint16_t>::max() && !std::strcmp(pszClass, "#32770") &&
            SDL_GetWindowSize(lpSequenceWindow.get(), &cxReuse, &cyReuse) && cxReuse == dx && cyReuse == dy &&
            (SDL_GetWindowFlags(lpSequenceWindow.get()) & (SDL_WINDOW_BORDERLESS | SDL_WINDOW_RESIZABLE |
             SDL_WINDOW_ALWAYS_ON_TOP | SDL_WINDOW_NOT_FOCUSABLE)) ==
            (flags & (SDL_WINDOW_BORDERLESS | SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALWAYS_ON_TOP | SDL_WINDOW_NOT_FOCUSABLE))) {
            lpwin->lpWindow.reset(lpSequenceWindow.release());
            lpwin->lpRenderer.reset(lpSequenceRenderer.release());
            lpwin->lpTexture.reset(lpSequenceTexture.release());
            lpwin->lpCanvas.reset(lpSequenceCanvas.release());
            lpwin->lpComposite.reset(lpSequenceComposite.release());
            lpwin->iCanvasScale = iSequenceScale;
            iSequenceScale = 0;
            lpwin->fDeferPresent = fReuse = 1;
        } else {
            if (lpSequenceWindow.get() && lpwin->hwndOwner == hwndSequenceOwner &&
                reinterpret_cast<UINT_PTR>(pszClass) > std::numeric_limits<std::uint16_t>::max() && !std::strcmp(pszClass, "#32770")) {
                DestroySequenceWindow();
            }
            // Menus, combo lists and tooltips need compositor popup roles so
            // their placement remains relative to the owner without focus loss.
            fNativePopup = lpwin->hwndOwner && reinterpret_cast<UINT_PTR>(pszClass) > std::numeric_limits<std::uint16_t>::max() &&
                (!std::strcmp(pszClass, "StarsCompatPopup") || !std::strcmp(pszClass, "StarsComboPopup") ||
                 !std::strcmp(pszClass, "starstt") || !std::strcmp(pszClass, "starspopup") ||
                 !std::strcmp(pszClass, "StarsCompatToolbarTip")) &&
                std::strcmp(CompatInputIO().pfnGetCurrentVideoDriver(), "dummy") != 0;
            if (fNativePopup) flags |= !std::strcmp(pszClass, "starstt") || !std::strcmp(pszClass, "starspopup") ||
                !std::strcmp(pszClass, "StarsCompatToolbarTip") ?
                SDL_WINDOW_TOOLTIP : SDL_WINDOW_POPUP_MENU;
            // Cocoa otherwise gives the unpainted popup view an opaque black
            // backing before the renderer's first drawable reaches the screen.
            if (fNativePopup && !std::strcmp(CompatInputIO().pfnGetCurrentVideoDriver(), "cocoa")) flags |= SDL_WINDOW_TRANSPARENT;
            // Native captions and control text share the same UTF-8 representation.
            pszNative = fNativePopup ? nullptr : lpwin->pszTitle;
            if (fNativePopup && win32::GetWindowRect(lpwin->hwndOwner, &rcOwner))
                lpwin->lpWindow.reset(SDL_CreatePopupWindow(lpwin->hwndOwner->lpWindow.get(),
                    x - rcOwner.left, y - rcOwner.top, StarsMax(1, dx), StarsMax(1, dy), flags));
            else if (pszNative && !fNativePopup)
                lpwin->lpWindow.reset(SDL_CreateWindow(pszNative, StarsMax(1, dx), StarsMax(1, dy), flags));
        }
        if (!lpwin->lpWindow.get() ||
            (!fReuse && !fNativePopup && FNativePositionable(lpwin->lpWindow.get()) && !SDL_SetWindowPosition(lpwin->lpWindow.get(),
                                  x == win32::CW_USEDEFAULT ? static_cast<int>(SDL_WINDOWPOS_CENTERED) : x,
                                  y == win32::CW_USEDEFAULT ? static_cast<int>(SDL_WINDOWPOS_CENTERED) : y)) ||
            (!fReuse && !SDL_SyncWindow(lpwin->lpWindow.get())) ||
            // Cocoa can expose an owned popup during creation despite SDL_WINDOW_HIDDEN.
            (!fReuse && !SDL_HideWindow(lpwin->lpWindow.get())) ||
            // A screen-covering borderless popup must be native fullscreen so
            // desktop panels cannot cover its controls. Dialogs stay windowed.
            (FFullscreenPopup(dwStyle, dwExStyle, hMenu, x, y, dx, dy) &&
             !SDL_SetWindowFullscreen(lpwin->lpWindow.get(), true)) ||
            (!fReuse && !fNativePopup && lpwin->hwndOwner && lpwin->hwndOwner->lpWindow.get() &&
             // AppKit child-window drags stutter for modal dialogs; keep HWND ownership without native attachment.
             !fModalDialog &&
             ((SDL_GetWindowFlags(lpwin->hwndOwner->lpWindow.get()) & SDL_WINDOW_FULLSCREEN) ||
              (reinterpret_cast<UINT_PTR>(pszClass) > std::numeric_limits<std::uint16_t>::max() && !std::strcmp(pszClass, "#32770"))) &&
             // Native dialogs need a transient parent even when the owner is windowed.
             // The dummy driver has no native window hierarchy; HWND ownership
             // still applies there, but SDL_SetWindowParent is unsupported.
             std::strcmp(CompatInputIO().pfnGetCurrentVideoDriver(), "dummy") != 0 &&
             !SDL_SetWindowParent(lpwin->lpWindow.get(), lpwin->hwndOwner->lpWindow.get()))) {
            CompatDestroyPaint(lpwin);
            lpwin->lpWindow.reset();
            SDL_free(lpwin->pszTitle);
            lpwin->rgbExtra.reset();
            delete lpwin;
            return nullptr;
        }
        if (!fReuse) CompatSetWindowIcon(lpwin->lpWindow.get(), lpclass->wc.hIcon);
        lpwin->id = SDL_GetWindowID(lpwin->lpWindow.get());
        lpwin->fZeroX = dx == 0; lpwin->fZeroY = dy == 0;
    }
    lpwin->lpclass = lpclass;
    lpwin->lpfnWndProc = lpclass->wc.lpfnWndProc;
    lpwin->lpvCallbackContext = lpparent ? lpparent->lpvCallbackContext : PvCompatCallbackContext();
    lpwin->dwStyle = dwStyle;
    lpwin->dwExStyle = dwExStyle;
    lpwin->idInspect = ++idInspectNext;
    lpwin->fAlive = 1;
    lpwin->rgscr[0].iMax = lpwin->rgscr[1].iMax = 100;
    lpwin->lpNext = lpWindows;
    lpWindows = lpwin;
    lpwin->swState = win32::SW_SHOWNORMAL;
    CompatRememberNormal(lpwin);
    if (lpwin->hwndParent) InsertCompatZ(lpwin, HwndCompatLast(lpwin->hwndParent->hwndFirstChild));
    else {
        HWND hwndAfter = nullptr, lp;
        for (lp = hwndFirstTop; !(dwExStyle & win32::WS_EX_TOPMOST) && lp && (lp->dwExStyle & win32::WS_EX_TOPMOST);
             lp = lp->hwndZNext) hwndAfter = lp;
        InsertCompatZ(lpwin, hwndAfter);
    }
    cs = {};
    cs.lpCreateParams = lpParam;
    cs.hInstance = hInstance;
    cs.hwndParent = hwndParent;
    if (!fChild && !hMenu && lpclass->wc.lpszMenuName) {
        hMenu = win32::LoadMenuA(lpclass->wc.hInstance, lpclass->wc.lpszMenuName);
        if (!hMenu) {
            DestroyCompatWindow(lpwin, false, true);
            return nullptr;
        }
    }
    if (!fChild && hMenu && !win32::SetMenu(lpwin, hMenu)) {
        DestroyCompatWindow(lpwin, false, true);
        return nullptr;
    }
    cs.hMenu = hMenu;
    cs.cx = dx; cs.cy = dy; cs.x = x; cs.y = y;
    cs.style = static_cast<LONG>(dwStyle);
    cs.dwExStyle = dwExStyle;
    cs.lpszName = pszTitle;
    cs.lpszClass = pszClass;
    lr = win32::SendMessageA(lpwin, win32::WM_NCCREATE, 0, reinterpret_cast<LPARAM>(&cs));
    if (!lpwin->fAlive)
        return nullptr;
    if (!lr) {
        DestroyCompatWindow(lpwin, false, true);
        return nullptr;
    }
    lr = win32::SendMessageA(lpwin, win32::WM_CREATE, 0, reinterpret_cast<LPARAM>(&cs));
    if (!lpwin->fAlive)
        return nullptr;
    if (lr == -1) {
        // A rejected creation receives WM_NCDESTROY, not ordinary WM_DESTROY.
        DestroyCompatWindow(lpwin, false, true);
        return nullptr;
    }
    lpwin->fCreated = 1;
    // Register the new page before a native caption update can expose it.
    if (fReuse && !FCompatNativeTitle(lpwin->lpWindow.get(), lpwin->pszTitle)) {
        win32::DestroyWindow(lpwin);
        return nullptr;
    }
    CompatLayoutScrollbars(lpwin);
    if (!lpwin->fAlive) return nullptr;
    if (lpwin->hwndParent) {
        win32::SendMessageA(lpwin, win32::WM_MOVE, 0, win32::MAKELPARAM(x, y));
        if (!lpwin->fAlive) return nullptr;
        win32::GetClientRect(lpwin, &rcClient);
        win32::SendMessageA(lpwin, win32::WM_SIZE, win32::SIZE_RESTORED, win32::MAKELPARAM(rcClient.right, rcClient.bottom));
        if (!lpwin->fAlive) return nullptr;
        if (!(lpwin->dwExStyle & win32::WS_EX_NOPARENTNOTIFY))
            win32::SendMessageA(lpwin->hwndParent, win32::WM_PARENTNOTIFY, win32::MAKEWPARAM(win32::WM_CREATE, lpwin->idChild), reinterpret_cast<LPARAM>(lpwin));
        if (!lpwin->fAlive) return nullptr;
    } else {
        // Win32 initializes top-level client layout even when the native
        // window is hidden and SDL has not emitted a resize event.
        if (win32::GetWindowRect(lpwin, &rcWindow))
            win32::SendMessageA(lpwin, win32::WM_MOVE, 0, win32::MAKELPARAM(rcWindow.left, rcWindow.top));
        if (!lpwin->fAlive) return nullptr;
        if (win32::GetClientRect(lpwin, &rcClient))
            win32::SendMessageA(lpwin, win32::WM_SIZE, win32::SIZE_RESTORED, win32::MAKELPARAM(rcClient.right, rcClient.bottom));
        if (!lpwin->fAlive) return nullptr;
    }
    if (lpwin->lpWindow.get())
        SDL_StartTextInput(lpwin->lpWindow.get());
    if (dwStyle & win32::WS_VISIBLE)
        win32::ShowWindow(lpwin, dwStyle & win32::WS_MINIMIZE ? win32::SW_SHOWMINIMIZED :
                   dwStyle & win32::WS_MAXIMIZE ? win32::SW_SHOWMAXIMIZED : win32::SW_SHOW);
    return lpwin->fAlive ? lpwin : nullptr;
}

BOOL win32::DestroyWindow(HWND hwnd) {
    HWND lpwin = LpCompatWindow(hwnd);

    if (!lpwin || lpwin->fDestroying)
        return 0;
    DestroyCompatWindow(lpwin, true, true);
    return 1;
}

std::shared_ptr<void> StarsCompatControlBinding(HWND hwnd, std::shared_ptr<void> lpBinding) {
    HWND lpwin = LpCompatWindow(hwnd);
    if (!lpwin) return {};
    if (!lpwin->lpControlBinding && !lpwin->fDestroying) lpwin->lpControlBinding = std::move(lpBinding);
    return lpwin->lpControlBinding;
}

LONG_PTR win32::GetWindowLongPtrA(HWND hwnd, int ib) {
    HWND lpwin = LpCompatWindow(hwnd);
    LONG_PTR l = 0;

    if (!lpwin)
        return 0;
    if (lpwin->fDialog && ib == win32::DWLP_MSGRESULT) return lpwin->lDlgMsgResult;
    if (lpwin->fDialog && ib == win32::DWLP_DLGPROC) { std::memcpy(&l, &lpwin->lpfnDlg, sizeof(l)); return l; }
    if (ib == win32::GWLP_USERDATA)
        return lpwin->lUserData;
    if (ib == win32::GWLP_WNDPROC) {
        static_assert(sizeof(l) == sizeof(lpwin->lpfnWndProc), "native callback width");
        std::memcpy(&l, &lpwin->lpfnWndProc, sizeof(l));
        return l;
    }
    if (ib == win32::GWLP_ID)
        return lpwin->idChild;
    if (ib == win32::GWLP_HINSTANCE)
        return reinterpret_cast<LONG_PTR>(lpwin->lpclass->wc.hInstance);
    if (ib == win32::GWL_STYLE)
        return static_cast<LONG>(lpwin->dwStyle);
    if (ib == win32::GWL_EXSTYLE)
        return static_cast<LONG>(lpwin->dwExStyle);
    if (ib >= 0 && ib <= lpwin->lpclass->wc.cbWndExtra - static_cast<int>(sizeof(l))) {
        std::memcpy(&l, lpwin->rgbExtra.get() + ib, sizeof(l));
        return l;
    }
    SDL_SetError("Unsupported or out-of-bounds window data index");
    return 0;
}

LONG_PTR win32::SetWindowLongPtrA(HWND hwnd, int ib, LONG_PTR lNew) {
    HWND lpwin = LpCompatWindow(hwnd);
    LONG_PTR lOld;
    WNDPROC lpfn;

    if (!lpwin)
        return 0;
    // Only non-geometric styles used by the control layer can change here.
    // Visibility, enabled state and native frame styles have dedicated APIs.
    if (ib == win32::GWL_EXSTYLE && !((static_cast<DWORD>(lNew) ^ lpwin->dwExStyle) & ~win32::WS_EX_CONTROLPARENT)) {
        lOld = lpwin->dwExStyle; lpwin->dwExStyle = static_cast<DWORD>(lNew); return lOld;
    }
    if (ib == win32::GWL_STYLE) {
        const DWORD mask = win32::WS_CLIPCHILDREN | win32::WS_CLIPSIBLINGS |
            (lpwin->iControl == 2 ? 0x1f | win32::SS_CENTERIMAGE : 0);
        const DWORD type = static_cast<DWORD>(lNew) & 0x1f;
        if (!((static_cast<DWORD>(lNew) ^ lpwin->dwStyle) & ~mask) &&
            (lpwin->iControl != 2 || type <= win32::SS_RIGHT || type == win32::SS_SIMPLE || type == win32::SS_LEFTNOWORDWRAP)) {
            lOld = lpwin->dwStyle; lpwin->dwStyle = static_cast<DWORD>(lNew);
            win32::InvalidateRect(hwnd, nullptr, 1); return lOld;
        }
    }
    if (lpwin->fDialog && ib == win32::DWLP_MSGRESULT) { lOld = lpwin->lDlgMsgResult; lpwin->lDlgMsgResult = lNew; return lOld; }
    if (lpwin->fDialog && ib == win32::DWLP_DLGPROC) {
        std::memcpy(&lOld, &lpwin->lpfnDlg, sizeof(lOld)); std::memcpy(&lpwin->lpfnDlg, &lNew, sizeof(lNew)); return lOld;
    }
    if (ib == win32::GWLP_USERDATA) {
        lOld = lpwin->lUserData;
        lpwin->lUserData = lNew;
        return lOld;
    }
    if (ib == win32::GWLP_ID && lpwin->hwndParent) {
        lOld = lpwin->idChild;
        lpwin->idChild = lNew;
        return lOld;
    }
    if (ib == win32::GWLP_WNDPROC) {
        std::memcpy(&lpfn, &lNew, sizeof(lpfn));
        if (!lpfn)
            return 0;
        lOld = win32::GetWindowLongPtrA(hwnd, ib);
        lpwin->lpfnWndProc = lpfn;
        return lOld;
    }
    if (ib >= 0 && ib <= lpwin->lpclass->wc.cbWndExtra - static_cast<int>(sizeof(lNew))) {
        std::memcpy(&lOld, lpwin->rgbExtra.get() + ib, sizeof(lOld));
        std::memcpy(lpwin->rgbExtra.get() + ib, &lNew, sizeof(lNew));
        return lOld;
    }
    SDL_SetError("Unsupported or out-of-bounds window data index");
    return 0;
}

void CompatRememberNormal(HWND hwnd) {
    HWND lpwin = LpCompatWindow(hwnd);
    if (!lpwin || lpwin->swState != win32::SW_SHOWNORMAL) return;
    if (lpwin->hwndParent) lpwin->rcNormal = lpwin->rcChild;
    else if (!(SDL_GetWindowFlags(lpwin->lpWindow.get()) & (SDL_WINDOW_MINIMIZED | SDL_WINDOW_MAXIMIZED)))
        win32::GetWindowRect(hwnd, &lpwin->rcNormal);
}

void CompatWindowState(HWND hwnd, UINT sw, bool fNotify) {
    HWND lpwin = LpCompatWindow(hwnd);
    RECT rc;
    UINT swOld;
    if (!lpwin) return;
    swOld = lpwin->swState;
    if (swOld == sw && !fNotify) return;
    if (swOld != sw) CompatRememberNormal(hwnd);
    if (sw != swOld && sw == win32::SW_SHOWMINIMIZED) lpwin->fRestoreMax = swOld == win32::SW_SHOWMAXIMIZED;
    else if (sw == win32::SW_SHOWNORMAL) lpwin->fRestoreMax = 0;
    lpwin->swState = sw;
    lpwin->dwStyle &= ~(win32::WS_MINIMIZE | win32::WS_MAXIMIZE);
    if (sw == win32::SW_SHOWMINIMIZED) lpwin->dwStyle |= win32::WS_MINIMIZE;
    else if (sw == win32::SW_SHOWMAXIMIZED) lpwin->dwStyle |= win32::WS_MAXIMIZE;
    if (fNotify && win32::GetClientRect(hwnd, &rc))
        win32::PostMessageA(hwnd, win32::WM_SIZE, sw == win32::SW_SHOWMINIMIZED ? win32::SIZE_MINIMIZED :
                     sw == win32::SW_SHOWMAXIMIZED ? win32::SIZE_MAXIMIZED : win32::SIZE_RESTORED,
                     win32::MAKELPARAM(rc.right, rc.bottom));
}

BOOL win32::IsIconic(HWND hwnd) {
    HWND lpwin = LpCompatWindow(hwnd);
    return lpwin && lpwin->swState == win32::SW_SHOWMINIMIZED;
}

BOOL win32::IsZoomed(HWND hwnd) {
    HWND lpwin = LpCompatWindow(hwnd);
    return lpwin && lpwin->swState == win32::SW_SHOWMAXIMIZED;
}

BOOL win32::GetWindowPlacement(HWND hwnd, WINDOWPLACEMENT *lpwndpl) {
    HWND lpwin = LpCompatWindow(hwnd);
    WINDOWPLACEMENT wndpl = {};
    SDL_Rect rcDisplay, rcWork;
    SDL_DisplayID idDisplay;
    std::int64_t dx, dy, xLeft, xRight, yTop, yBottom;
    if (!lpwin) { win32::SetLastError(win32::ERROR_INVALID_WINDOW_HANDLE); return 0; }
    // Stars retains the Win16 length value 22 while using our native ABI.
    if (!lpwndpl || (lpwndpl->length != sizeof(wndpl) && lpwndpl->length != 22)) {
        win32::SetLastError(win32::ERROR_INVALID_PARAMETER); return 0;
    }
    CompatRememberNormal(hwnd);
    wndpl.length = sizeof(wndpl);
    wndpl.showCmd = lpwin->swState;
    wndpl.ptMinPosition.x = wndpl.ptMinPosition.y = -1;
    wndpl.ptMaxPosition.x = wndpl.ptMaxPosition.y = -1;
    wndpl.rcNormalPosition = lpwin->rcNormal;
    if (!lpwin->hwndParent) {
        idDisplay = SDL_GetDisplayForWindow(lpwin->lpWindow.get());
        if (!idDisplay || !CompatDisplayIO().pfnGetDisplayBounds(idDisplay, &rcDisplay) ||
            !CompatDisplayIO().pfnGetDisplayUsableBounds(idDisplay, &rcWork)) return 0;
        dx = static_cast<std::int64_t>(rcWork.x) - rcDisplay.x;
        dy = static_cast<std::int64_t>(rcWork.y) - rcDisplay.y;
        xLeft = static_cast<std::int64_t>(wndpl.rcNormalPosition.left) - dx;
        xRight = static_cast<std::int64_t>(wndpl.rcNormalPosition.right) - dx;
        yTop = static_cast<std::int64_t>(wndpl.rcNormalPosition.top) - dy;
        yBottom = static_cast<std::int64_t>(wndpl.rcNormalPosition.bottom) - dy;
        if (xLeft < std::numeric_limits<std::int32_t>::min() || xLeft > std::numeric_limits<std::int32_t>::max() || xRight < std::numeric_limits<std::int32_t>::min() || xRight > std::numeric_limits<std::int32_t>::max() ||
            yTop < std::numeric_limits<std::int32_t>::min() || yTop > std::numeric_limits<std::int32_t>::max() || yBottom < std::numeric_limits<std::int32_t>::min() || yBottom > std::numeric_limits<std::int32_t>::max()) {
            win32::SetLastError(win32::ERROR_ARITHMETIC_OVERFLOW); return 0;
        }
        win32::SetRect(&wndpl.rcNormalPosition, static_cast<LONG>(xLeft), static_cast<LONG>(yTop), static_cast<LONG>(xRight), static_cast<LONG>(yBottom));
    }
    *lpwndpl = wndpl;
    return 1;
}

bool StarsCompatSetInitialShowCommand(HWND hwnd, int sw) {
    HWND lpwin = LpCompatWindow(hwnd);

    if (!lpwin || lpwin->hwndParent || lpwin->fVisible ||
        (sw != win32::SW_HIDE && sw != win32::SW_SHOW && sw != win32::SW_SHOWNORMAL && sw != win32::SW_RESTORE &&
         sw != win32::SW_SHOWMINIMIZED && sw != win32::SW_SHOWMAXIMIZED)) return 0;
    lpwin->swInitial = static_cast<UINT>(sw);
    return 1;
}

static bool ShowCompatWindow(HWND hwnd, int sw, bool fRedraw, bool fNotify) {
    HWND lpwin = LpCompatWindow(hwnd);
    bool fWasVisible, fVisible, fOk, fPrepare;
    UINT swNew, swOld;
    RECT rc, rcOld, rcSaved;

    if (!lpwin)
        return 0;
    fWasVisible = lpwin->fVisible;
    fVisible = sw != win32::SW_HIDE;
    fPrepare = !lpwin->hwndParent && fVisible && !fWasVisible;
    if (sw != win32::SW_HIDE && sw != win32::SW_SHOW && sw != win32::SW_SHOWNORMAL && sw != win32::SW_RESTORE &&
        sw != win32::SW_SHOWMINIMIZED && sw != win32::SW_SHOWMAXIMIZED) return 0;
    if (sw == win32::SW_SHOW && lpwin->swInitial != 0) {
        sw = static_cast<int>(lpwin->swInitial);
        // The headless driver cannot maximize/minimize a native window. Keep
        // the deferred startup show visible so client workflows can run there.
        if (!std::strcmp(CompatInputIO().pfnGetCurrentVideoDriver(), "dummy") &&
            (sw == win32::SW_SHOWMAXIMIZED || sw == win32::SW_SHOWMINIMIZED)) sw = win32::SW_SHOWNORMAL;
    }
    swOld = lpwin->swState;
    swNew = sw == win32::SW_RESTORE && swOld == win32::SW_SHOWMINIMIZED && lpwin->fRestoreMax ? win32::SW_SHOWMAXIMIZED :
            sw == win32::SW_RESTORE || sw == win32::SW_SHOWNORMAL ? win32::SW_SHOWNORMAL :
            sw == win32::SW_SHOWMINIMIZED || sw == win32::SW_SHOWMAXIMIZED ? static_cast<UINT>(sw) : swOld;
    CompatRememberNormal(hwnd);
    rcSaved = lpwin->rcNormal;
    // Renderer setup can recreate SDL's native window. Do it while hidden so
    // an owner's first paint during a modal loop cannot steal native focus.
    if (!lpwin->hwndParent && fVisible && !lpwin->lpRenderer.get() && !FCompatCanvas(hwnd)) return 0;
    if (fPrepare) {
        // Show-time layout must see logical visibility, while the native window
        // stays hidden until its background and visible descendants are painted.
        COMPATPRESENTSCOPE deferPresent(lpwin);
        lpwin->fVisible = 1;
        lpwin->dwStyle |= win32::WS_VISIBLE;
        if (fNotify) win32::SendMessageA(hwnd, win32::WM_SHOWWINDOW, 1, 0);
        if (!win32::IsWindow(hwnd) || FStarsErrorPending()) return 0;
        fOk = FCompatPaintTree(hwnd, true);
        if (!win32::IsWindow(hwnd) || FStarsErrorPending()) return 0;
        deferPresent.Close();
        if (!fOk || !FCompatPresent(hwnd)) {
            lpwin->fVisible = 0;
            lpwin->dwStyle &= ~win32::WS_VISIBLE;
            return 0;
        }
    }
    if (lpwin->hwndParent)
        fOk = 1;
    else if (sw == win32::SW_HIDE)
        fOk = SDL_HideWindow(lpwin->lpWindow.get());
    else if (sw == win32::SW_SHOW || (sw == win32::SW_SHOWNORMAL && swOld == win32::SW_SHOWNORMAL))
        fOk = CompatWindowIO().pfnShowWindow(lpwin->lpWindow.get());
    else if (sw == win32::SW_RESTORE || sw == win32::SW_SHOWNORMAL)
        fOk = SDL_RestoreWindow(lpwin->lpWindow.get()) &&
              (swNew != win32::SW_SHOWMAXIMIZED || SDL_MaximizeWindow(lpwin->lpWindow.get())) && CompatWindowIO().pfnShowWindow(lpwin->lpWindow.get());
    else if (sw == win32::SW_SHOWMINIMIZED)
        fOk = SDL_MinimizeWindow(lpwin->lpWindow.get()) && CompatWindowIO().pfnShowWindow(lpwin->lpWindow.get());
    else if (sw == win32::SW_SHOWMAXIMIZED)
        fOk = SDL_MaximizeWindow(lpwin->lpWindow.get()) && CompatWindowIO().pfnShowWindow(lpwin->lpWindow.get());
    else {
        SDL_SetError("Unsupported ShowWindow command");
        return 0;
    }
    if (!fOk) {
        if (fPrepare) {
            lpwin->fVisible = 0;
            lpwin->dwStyle &= ~win32::WS_VISIBLE;
        }
        return 0;
    }
    if (fVisible) lpwin->swInitial = 0;
    CompatWindowState(hwnd, swNew, false);
    if (swOld == win32::SW_SHOWNORMAL) lpwin->rcNormal = rcSaved;
    if (lpwin->hwndParent && swNew != swOld) {
        rcOld = lpwin->rcChild;
        rc = lpwin->rcNormal;
        if (swNew == win32::SW_SHOWMAXIMIZED && !win32::GetClientRect(lpwin->hwndParent, &rc)) return 0;
        if (swNew != win32::SW_SHOWMINIMIZED &&
            !win32::SetWindowPos(hwnd, nullptr, rc.left, rc.top, rc.right - rc.left, rc.bottom - rc.top,
                          win32::SWP_NOZORDER | win32::SWP_NOACTIVATE)) {
            CompatWindowState(hwnd, swOld, false);
            if (lpwin->fAlive) lpwin->rcNormal = rcSaved;
            return 0;
        }
        if (!lpwin->fAlive) return fWasVisible;
        if (swNew == win32::SW_SHOWMINIMIZED ||
            (rcOld.right - rcOld.left == rc.right - rc.left && rcOld.bottom - rcOld.top == rc.bottom - rc.top)) {
            win32::GetClientRect(hwnd, &rc);
            win32::SendMessageA(hwnd, win32::WM_SIZE, swNew == win32::SW_SHOWMINIMIZED ? win32::SIZE_MINIMIZED :
                         swNew == win32::SW_SHOWMAXIMIZED ? win32::SIZE_MAXIMIZED : win32::SIZE_RESTORED,
                         win32::MAKELPARAM(rc.right, rc.bottom));
            if (!lpwin->fAlive) return fWasVisible;
        }
    }
    lpwin->fVisible = fVisible;
    if (fVisible)
        lpwin->dwStyle |= win32::WS_VISIBLE;
    else
        lpwin->dwStyle &= ~win32::WS_VISIBLE;
    if (fRedraw && fVisible && !fWasVisible && lpwin->hwndParent)
        win32::InvalidateRect(hwnd, nullptr, 1);
    if (fNotify && !fPrepare && fVisible != fWasVisible)
        win32::SendMessageA(hwnd, win32::WM_SHOWWINDOW, static_cast<WPARAM>(fVisible), 0);
    // A native renderer can acquire a new drawable when the hidden window is
    // shown. Submit the completed frame there without waiting for queued exposure.
    if (fPrepare && lpwin->fAlive) {
        COMPATPRESENTSCOPE deferPresent(lpwin);
        FCompatPaintTree(hwnd);
        if (!win32::IsWindow(hwnd) || FStarsErrorPending()) return fWasVisible;
        deferPresent.Close();
        FCompatPresent(hwnd);
    }
    if (lpwin->fAlive && fVisible && !lpwin->hwndParent && fNotify &&
        swNew != win32::SW_SHOWMINIMIZED && !(lpwin->dwStyle & win32::WS_DISABLED) && !(lpwin->dwExStyle & win32::WS_EX_NOACTIVATE)) {
        if (lpwin->hwndOwner && HwndCompatRoot(win32::GetFocus()) == lpwin->hwndOwner)
            lpwin->hwndRestoreFocus = win32::GetFocus();
        // Showing a Cocoa window alone does not grant native keyboard focus.
        // ShowWindow activates ordinary windows, including modeless dialogs.
        if (SDL_RaiseWindow(lpwin->lpWindow.get())) {
            if (HwndCompatRoot(win32::GetFocus()) != hwnd) win32::SetFocus(hwnd);
        }
    }
    if (fRedraw && lpwin->fAlive && lpwin->hwndParent)
        FCompatPresent(lpwin->hwndParent);
    return fWasVisible;
}

BOOL win32::ShowWindow(HWND hwnd, int sw) { return ShowCompatWindow(hwnd, sw, true, true); }

BOOL win32::IsWindowVisible(HWND hwnd) {
    HWND lpwin = LpCompatWindow(hwnd);
    if (!lpwin) return 0;
    for (; lpwin; lpwin = lpwin->hwndParent)
        if (!lpwin->fAlive || !lpwin->fVisible) return 0;
    return 1;
}

bool CompatGetSurfaceRect(HWND hwnd, RECT *lprc) {
    HWND lpwin = LpCompatWindow(hwnd);
    int dx, dy;

    if (!lpwin || !lprc) return 0;
    if (win32::IsIconic(hwnd)) return win32::SetRect(lprc, 0, 0, 0, 0);
    if (lpwin->hwndParent) {
        dx = lpwin->rcChild.right - lpwin->rcChild.left;
        dy = lpwin->rcChild.bottom - lpwin->rcChild.top;
    } else if (!SDL_GetWindowSize(lpwin->lpWindow.get(), &dx, &dy))
        return 0;
    if (!lpwin->hwndParent) {
        if (lpwin->fZeroX && dx == 1) dx = 0;
        else lpwin->fZeroX = 0;
        if (lpwin->fZeroY && dy == 1) dy = 0;
        else lpwin->fZeroY = 0;
    }
    if (!lpwin->hwndParent) dy = (((0) > (dy - CyCompatMenuBar(lpwin))) ? (0) : (dy - CyCompatMenuBar(lpwin)));
    return win32::SetRect(lprc, 0, 0, dx, dy);
}

static bool FCompatPosition(HWND hwnd, WINDOWPOS *lpwp) {
    RECT rc;
    // WINDOWPOS sizes include nonclient scrollbars, unlike GetClientRect.
    if (!CompatGetSurfaceRect(hwnd, &rc)) return 0;
    lpwp->cx = rc.right; lpwp->cy = rc.bottom + CyCompatMenuBar(hwnd);
    if (hwnd->hwndParent) {
        lpwp->x = hwnd->rcChild.left; lpwp->y = hwnd->rcChild.top;
        return 1;
    }
    const auto pt = FNativePosition(hwnd->lpWindow.get());
    if (!pt) return 0;
    lpwp->x = pt->x; lpwp->y = pt->y;
    return 1;
}

static void MarkCompatTopmost(HWND hwnd, bool fTopmost) {
    HWND lp;
    bool fWasTopmost = (hwnd->dwExStyle & win32::WS_EX_TOPMOST) != 0;
    if (fTopmost) hwnd->dwExStyle |= win32::WS_EX_TOPMOST;
    else hwnd->dwExStyle &= ~win32::WS_EX_TOPMOST;
    if (hwnd->lpWindow.get() && fTopmost != fWasTopmost) SDL_SetWindowAlwaysOnTop(hwnd->lpWindow.get(), fTopmost);
    for (lp = lpWindows; lp; lp = lp->lpNext)
        if (lp->fAlive && lp->hwndOwner == hwnd) MarkCompatTopmost(lp, fTopmost);
}

static void NormalizeCompatTopmost(void) {
    HWND lp, lpNext, hwndAfter = nullptr;
    for (lp = hwndFirstTop; lp; lp = lpNext) {
        lpNext = lp->hwndZNext;
        if (!(lp->dwExStyle & win32::WS_EX_TOPMOST)) continue;
        UnlinkCompatZ(lp);
        InsertCompatZ(lp, hwndAfter);
        hwndAfter = lp;
    }
}

static void KeepCompatOwnedAbove(HWND hwnd) {
    HWND lp, lpPrev, lpNext;
    bool fBelow;
    for (lp = hwndFirstTop, fBelow = false; lp; lp = lpNext) {
        lpNext = lp->hwndZNext;
        if (lp == hwnd) fBelow = true;
        if (lp->hwndOwner == hwnd) {
            if (fBelow) {
                lpPrev = hwnd->hwndZPrev;
                UnlinkCompatZ(lp); InsertCompatZ(lp, lpPrev);
            }
            KeepCompatOwnedAbove(lp);
        }
    }
}

static bool FCompatInsertAfter(HWND hwnd, HWND hwndAfter) {
    HWND lp;
    if (hwndAfter == win32::HWND_TOP || hwndAfter == win32::HWND_BOTTOM ||
        hwndAfter == win32::HWND_TOPMOST || hwndAfter == win32::HWND_NOTOPMOST) return 1;
    lp = LpCompatWindow(hwndAfter);
    return lp && !lp->fDestroying && lp->hwndParent == hwnd->hwndParent;
}

static void ReorderCompatWindow(HWND hwnd, HWND hwndAfter) {
    HWND lp, hwndPrev;
    bool fTopmost;
    if (hwndAfter == hwnd) return;
    if (hwnd->hwndParent) {
        UnlinkCompatZ(hwnd);
        if (hwndAfter == win32::HWND_BOTTOM) hwndAfter = HwndCompatLast(hwnd->hwndParent->hwndFirstChild);
        else if (hwndAfter == win32::HWND_TOPMOST || hwndAfter == win32::HWND_NOTOPMOST) hwndAfter = nullptr;
        InsertCompatZ(hwnd, hwndAfter);
        return;
    }
    fTopmost = (hwnd->dwExStyle & win32::WS_EX_TOPMOST) != 0;
    if (hwndAfter == win32::HWND_TOPMOST) fTopmost = true;
    else if (hwndAfter == win32::HWND_BOTTOM || hwndAfter == win32::HWND_NOTOPMOST) fTopmost = false;
    else if (hwndAfter && (hwndAfter->dwExStyle & win32::WS_EX_TOPMOST)) fTopmost = 1;
    MarkCompatTopmost(hwnd, fTopmost);
    if (!fTopmost)
        for (lp = hwnd->hwndOwner; lp; lp = lp->hwndOwner) MarkCompatTopmost(lp, false);
    UnlinkCompatZ(hwnd);
    if (hwndAfter == win32::HWND_BOTTOM) hwndAfter = HwndCompatLast(hwndFirstTop);
    else if (hwndAfter == win32::HWND_TOPMOST || (hwndAfter == win32::HWND_TOP && fTopmost)) hwndAfter = nullptr;
    else if (hwndAfter == win32::HWND_TOP || hwndAfter == win32::HWND_NOTOPMOST) {
        hwndPrev = nullptr;
        for (lp = hwndFirstTop; lp && (lp->dwExStyle & win32::WS_EX_TOPMOST); lp = lp->hwndZNext) hwndPrev = lp;
        hwndAfter = hwndPrev;
    }
    InsertCompatZ(hwnd, hwndAfter);
    NormalizeCompatTopmost();
    for (lp = hwndFirstTop; lp; lp = lp->hwndZNext)
        if (!lp->hwndOwner) KeepCompatOwnedAbove(lp);
}

BOOL win32::SetWindowPos(HWND hwnd, HWND hwndAfter, int x, int y, int dx, int dy, UINT flags) {
    HWND lpwin = LpCompatWindow(hwnd);
    WINDOWPOS wp, wpOld;
    bool fShow, fHide, fZorder, fChanged, fRedraw;
    int xNative, yNative;
    const UINT flagsAllowed = win32::SWP_NOSIZE | win32::SWP_NOMOVE | win32::SWP_NOZORDER | win32::SWP_NOREDRAW |
        win32::SWP_NOACTIVATE | win32::SWP_SHOWWINDOW | win32::SWP_HIDEWINDOW | win32::SWP_NOOWNERZORDER | win32::SWP_NOSENDCHANGING;

    if (!lpwin || lpwin->fDestroying || (flags & ~flagsAllowed) ||
        (!(flags & win32::SWP_NOZORDER) && !FCompatInsertAfter(lpwin, hwndAfter))) {
        win32::SetLastError(win32::ERROR_INVALID_PARAMETER);
        return 0;
    }
    wp = WINDOWPOS{hwnd, hwndAfter, x, y, dx, dy, flags};
    wpOld = wp;
    if (!FCompatPosition(lpwin, &wpOld)) return 0;
    if (!(flags & win32::SWP_NOSENDCHANGING)) win32::SendMessageA(hwnd, win32::WM_WINDOWPOSCHANGING, 0, reinterpret_cast<LPARAM>(&wp));
    if (!lpwin->fAlive || lpwin->fDestroying) return 0;
    wp.hwnd = hwnd;
    if ((wp.flags & ~flagsAllowed) ||
        (!(wp.flags & win32::SWP_NOZORDER) && !FCompatInsertAfter(lpwin, wp.hwndInsertAfter))) {
        win32::SetLastError(win32::ERROR_INVALID_PARAMETER);
        return 0;
    }
    if (wp.flags & win32::SWP_NOMOVE) { wp.x = wpOld.x; wp.y = wpOld.y; }
    if (wp.flags & win32::SWP_NOSIZE) { wp.cx = wpOld.cx; wp.cy = wpOld.cy; }
    if (wp.cx < 0) wp.cx = 0;
    if (wp.cy < 0) wp.cy = 0;
    if (static_cast<std::int64_t>(wp.x) + wp.cx > std::numeric_limits<std::int32_t>::max() || static_cast<std::int64_t>(wp.y) + wp.cy > std::numeric_limits<std::int32_t>::max()) {
        win32::SetLastError(win32::ERROR_INVALID_PARAMETER);
        return 0;
    }
    if (wp.x == wpOld.x && wp.y == wpOld.y) wp.flags |= win32::SWP_NOMOVE;
    if (wp.cx == wpOld.cx && wp.cy == wpOld.cy) wp.flags |= win32::SWP_NOSIZE;
    fShow = (wp.flags & win32::SWP_SHOWWINDOW) && !lpwin->fVisible;
    fHide = (wp.flags & win32::SWP_HIDEWINDOW) && lpwin->fVisible;
    fZorder = !(wp.flags & win32::SWP_NOZORDER) && wp.hwndInsertAfter != hwnd;
    fChanged = !(wp.flags & win32::SWP_NOMOVE) || !(wp.flags & win32::SWP_NOSIZE) || fShow || fHide || fZorder;
    fRedraw = !(wp.flags & win32::SWP_NOREDRAW);
    if (lpwin->hwndParent)
        win32::SetRect(&lpwin->rcChild, wp.x, wp.y, wp.x + wp.cx, wp.y + wp.cy);
    else {
        if (!(wp.flags & win32::SWP_NOMOVE)) {
            xNative = yNative = 0;
            if (SDL_GetWindowFlags(lpwin->lpWindow.get()) & (SDL_WINDOW_POPUP_MENU | SDL_WINDOW_TOOLTIP)) {
                const auto ptNative = FNativePosition(SDL_GetWindowParent(lpwin->lpWindow.get()));
                if (!ptNative) return 0;
                xNative = ptNative->x; yNative = ptNative->y;
            }
            if (FNativePositionable(lpwin->lpWindow.get()) &&
                !SDL_SetWindowPosition(lpwin->lpWindow.get(), wp.x - xNative, wp.y - yNative)) return 0;
        }
        if (!(wp.flags & win32::SWP_NOSIZE)) {
            if (!SDL_SetWindowSize(lpwin->lpWindow.get(), StarsMax(1, wp.cx), StarsMax(1, wp.cy))) return 0;
            lpwin->fZeroX = wp.cx == 0; lpwin->fZeroY = wp.cy == 0;
        }
        if (!SDL_SyncWindow(lpwin->lpWindow.get())) return 0;
        FCompatPosition(lpwin, &wp);
    }
    CompatRememberNormal(hwnd);
    if (fZorder) ReorderCompatWindow(lpwin, wp.hwndInsertAfter);
    if (fShow || fHide) ShowCompatWindow(hwnd, fHide ? win32::SW_HIDE : win32::SW_SHOW, false, false);
    if (!lpwin->fAlive) return 1;
    if (!(wp.flags & win32::SWP_NOACTIVATE) && !lpwin->hwndParent && lpwin->fVisible && win32::IsWindowEnabled(hwnd) &&
        lpwin->swState != win32::SW_SHOWMINIMIZED && !(lpwin->dwExStyle & win32::WS_EX_NOACTIVATE)) {
        if (lpwin->hwndOwner && HwndCompatRoot(win32::GetFocus()) == lpwin->hwndOwner)
            lpwin->hwndRestoreFocus = win32::GetFocus();
        SDL_RaiseWindow(lpwin->lpWindow.get());
        win32::SetFocus(hwnd);
        if (!lpwin->fAlive) return 1;
    }
    if (fChanged) win32::SendMessageA(hwnd, win32::WM_WINDOWPOSCHANGED, 0, reinterpret_cast<LPARAM>(&wp));
    if (!lpwin->fAlive) return 1;
    if (fRedraw && fChanged) {
        win32::InvalidateRect(hwnd, nullptr, 1);
        if (lpwin->hwndParent) win32::InvalidateRect(lpwin->hwndParent, nullptr, 1);
        FCompatPresent(hwnd);
    }
    return 1;
}

BOOL win32::MoveWindow(HWND hwnd, int x, int y, int dx, int dy, BOOL fRepaint) {
    if (!win32::SetWindowPos(hwnd, nullptr, x, y, dx, dy, win32::SWP_NOZORDER | win32::SWP_NOACTIVATE |
                      (fRepaint ? 0 : win32::SWP_NOREDRAW))) return 0;
    return !fRepaint || !win32::IsWindow(hwnd) || win32::UpdateWindow(hwnd);
}

BOOL win32::SetWindowTextA(HWND hwnd, LPCSTR psz) {
    return psz && static_cast<BOOL>(win32::SendMessageA(hwnd, win32::WM_SETTEXT, 0, reinterpret_cast<LPARAM>(psz)));
}

int win32::GetWindowTextA(HWND hwnd, LPSTR psz, int cchMax) {
    if (!psz || cchMax <= 0)
        return 0;
    return static_cast<int>(win32::SendMessageA(hwnd, win32::WM_GETTEXT, static_cast<WPARAM>(cchMax), reinterpret_cast<LPARAM>(psz)));
}

int win32::GetClassNameA(HWND hwnd, LPSTR psz, int cchMax) {
    HWND lpwin = LpCompatWindow(hwnd);
    std::size_t cch;

    if (!lpwin || !psz || cchMax <= 0)
        return 0;
    cch = CchUtf8Prefix(lpwin->lpclass->pszClass.get(), static_cast<std::size_t>(cchMax) - 1);
    std::copy_n(lpwin->lpclass->pszClass.get(), cch, psz); psz[cch] = 0;
    return static_cast<int>(cch);
}

HWND HwndCompatRoot(HWND hwnd) {
    HWND lpwin = LpCompatWindow(hwnd);
    if (!lpwin) return nullptr;
    while (lpwin->hwndParent) lpwin = lpwin->hwndParent;
    return lpwin;
}

HWND HwndCompatModalDialog(void) { return LpCompatWindow(hwndModalDialog); }

HWND HwndCompatSetModalDialog(HWND hwnd) {
    HWND hwndPrevious = hwndModalDialog;
    hwndModalDialog = hwnd;
    return hwndPrevious;
}

BOOL win32::IsWindow(HWND hwnd) { return LpCompatWindow(hwnd) != nullptr; }

BOOL win32::IsChild(HWND hwndParent, HWND hwnd) {
    HWND lpwin = LpCompatWindow(hwnd);
    if (!LpCompatWindow(hwndParent)) return 0;
    for (lpwin = lpwin ? lpwin->hwndParent : nullptr; lpwin; lpwin = lpwin->hwndParent)
        if (lpwin == hwndParent) return 1;
    return 0;
}

HWND win32::GetParent(HWND hwnd) {
    HWND lpwin = LpCompatWindow(hwnd);
    return lpwin ? lpwin->hwndParent ? lpwin->hwndParent : lpwin->hwndOwner : nullptr;
}

HWND win32::GetWindow(HWND hwnd, UINT cmd) {
    HWND lpwin = LpCompatWindow(hwnd), hwndFirst;
    if (!lpwin) return nullptr;
    hwndFirst = lpwin->hwndParent ? lpwin->hwndParent->hwndFirstChild : hwndFirstTop;
    switch (cmd) {
    case win32::GW_OWNER: return lpwin->hwndOwner;
    case win32::GW_CHILD: return lpwin->hwndFirstChild;
    case win32::GW_HWNDFIRST: return hwndFirst;
    case win32::GW_HWNDLAST: return HwndCompatLast(hwndFirst);
    case win32::GW_HWNDPREV: return lpwin->hwndZPrev;
    case win32::GW_HWNDNEXT: return lpwin->hwndZNext;
    default: return nullptr;
    }
}
HWND HwndCompatFirstTop(void) { return hwndFirstTop; }

HWND win32::GetDlgItem(HWND hwnd, int id) {
    HWND lp;
    for (lp = win32::GetWindow(hwnd, win32::GW_CHILD); lp; lp = win32::GetWindow(lp, win32::GW_HWNDNEXT))
        if (static_cast<int>(lp->idChild) == id) return lp;
    return nullptr;
}

int win32::GetDlgCtrlID(HWND hwnd) {
    HWND lpwin = LpCompatWindow(hwnd);
    return lpwin ? static_cast<int>(lpwin->idChild) : 0;
}

BOOL win32::GetClientRect(HWND hwnd, LPRECT lprc) {
    if (!CompatGetSurfaceRect(hwnd, lprc)) return 0;
    if (hwnd->lpcombo) return 1;
    if (hwnd->dwStyle & win32::WS_VSCROLL) lprc->right = (((0) > (lprc->right - win32::GetSystemMetrics(win32::SM_CXVSCROLL))) ? (0) : (lprc->right - win32::GetSystemMetrics(win32::SM_CXVSCROLL)));
    if (hwnd->dwStyle & win32::WS_HSCROLL) lprc->bottom = (((0) > (lprc->bottom - win32::GetSystemMetrics(win32::SM_CYHSCROLL))) ? (0) : (lprc->bottom - win32::GetSystemMetrics(win32::SM_CYHSCROLL)));
    return 1;
}

static std::optional<std::pair<std::int64_t, std::int64_t>> FClientOrigin(HWND hwnd) {
    HWND lpwin = LpCompatWindow(hwnd);
    std::int64_t x = 0, y = 0;
    if (!lpwin) return std::nullopt;
    while (lpwin->hwndParent) {
        x += lpwin->rcChild.left;
        y += lpwin->rcChild.top;
        lpwin = lpwin->hwndParent;
    }
    const auto pt = FNativePosition(lpwin->lpWindow.get());
    if (!pt) return std::nullopt;
    x += pt->x; y += pt->y + CyCompatMenuBar(lpwin);
    return std::pair{x, y};
}

static bool FConvertPoint(HWND hwnd, LPPOINT lppt, bool fToScreen) {
    std::int64_t x, y;
    const auto origin = FClientOrigin(hwnd);
    if (!lppt || !origin) return 0;
    x = origin->first; y = origin->second;
    x = static_cast<std::int64_t>(lppt->x) + (fToScreen ? x : -x);
    y = static_cast<std::int64_t>(lppt->y) + (fToScreen ? y : -y);
    if (x < std::numeric_limits<std::int32_t>::min() || x > std::numeric_limits<std::int32_t>::max() || y < std::numeric_limits<std::int32_t>::min() || y > std::numeric_limits<std::int32_t>::max()) return 0;
    lppt->x = static_cast<LONG>(x); lppt->y = static_cast<LONG>(y);
    return 1;
}

BOOL win32::ClientToScreen(HWND hwnd, LPPOINT lppt) { return FConvertPoint(hwnd, lppt, true); }
BOOL win32::ScreenToClient(HWND hwnd, LPPOINT lppt) { return FConvertPoint(hwnd, lppt, false); }

int win32::MapWindowPoints(HWND hwndFrom, HWND hwndTo, LPPOINT rgpt, UINT cpt) {
    std::int64_t xFrom = 0, yFrom = 0, xTo = 0, yTo = 0, dx, dy, x, y;
    std::optional<std::pair<std::int64_t, std::int64_t>> originFrom, originTo;
    UINT i;
    if (!SDL_IsMainThread() || (cpt != 0 && !rgpt)) {
        win32::SetLastError(win32::ERROR_INVALID_PARAMETER); return 0;
    }
    if ((hwndFrom && !(originFrom = FClientOrigin(hwndFrom))) ||
        (hwndTo && !(originTo = FClientOrigin(hwndTo)))) {
        win32::SetLastError(win32::ERROR_INVALID_WINDOW_HANDLE); return 0;
    }
    if (originFrom) { xFrom = originFrom->first; yFrom = originFrom->second; }
    if (originTo) { xTo = originTo->first; yTo = originTo->second; }
    dx = xFrom - xTo; dy = yFrom - yTo;
    /* Validate every coordinate before writing: a failed array mapping is atomic. */
    for (i = 0; i < cpt; i++) {
        x = static_cast<std::int64_t>(rgpt[i].x) + dx; y = static_cast<std::int64_t>(rgpt[i].y) + dy;
        if (x < std::numeric_limits<std::int32_t>::min() || x > std::numeric_limits<std::int32_t>::max() || y < std::numeric_limits<std::int32_t>::min() || y > std::numeric_limits<std::int32_t>::max()) {
            win32::SetLastError(win32::ERROR_ARITHMETIC_OVERFLOW); return 0;
        }
    }
    for (i = 0; i < cpt; i++) { rgpt[i].x = static_cast<LONG>((static_cast<std::int64_t>(rgpt[i].x) + dx)); rgpt[i].y = static_cast<LONG>((static_cast<std::int64_t>(rgpt[i].y) + dy)); }
    return static_cast<int>(static_cast<std::int32_t>(MAKELONG(static_cast<WORD>(dx), static_cast<WORD>(dy))));
}

BOOL win32::GetWindowRect(HWND hwnd, LPRECT lprc) {
    RECT rc;
    std::int64_t x, y;
    const auto origin = FClientOrigin(hwnd);
    if (!lprc || !CompatGetSurfaceRect(hwnd, &rc) || !origin) return 0;
    x = origin->first; y = origin->second;
    y -= CyCompatMenuBar(hwnd); rc.bottom += CyCompatMenuBar(hwnd);
    if (x < std::numeric_limits<std::int32_t>::min() || y < std::numeric_limits<std::int32_t>::min() || x + rc.right > std::numeric_limits<std::int32_t>::max() || y + rc.bottom > std::numeric_limits<std::int32_t>::max())
        return 0;
    return win32::SetRect(lprc, static_cast<LONG>(x), static_cast<LONG>(y), static_cast<LONG>((x + rc.right)), static_cast<LONG>((y + rc.bottom)));
}

BOOL win32::IsWindowEnabled(HWND hwnd) {
    HWND lpwin = LpCompatWindow(hwnd);
    return lpwin && !(lpwin->dwStyle & win32::WS_DISABLED);
}

static void CompatSetActive(HWND hwnd) {
    HWND lpwin;
    if (hwndActive == hwnd) return;
    lpwin = LpCompatWindow(hwndActive);
    if (lpwin) lpwin->fCaptionActive = 0;
    hwndActive = hwnd;
    lpwin = LpCompatWindow(hwnd);
    if (lpwin) lpwin->fCaptionActive = 1;
}

BOOL win32::FlashWindow(HWND hwnd, BOOL fInvert) {
    HWND lpwin = LpCompatWindow(hwnd);
    BOOL fWasActive, fCaptionActive;
    SDL_FlashOperation operation;
    if (!lpwin || lpwin->fDestroying) {
        win32::SetLastError(win32::ERROR_INVALID_WINDOW_HANDLE); return 0;
    }
    if (lpwin->hwndParent) { win32::SetLastError(win32::ERROR_NOT_SUPPORTED); return 0; }
    fWasActive = lpwin->fCaptionActive;
    fCaptionActive = fInvert ? !fWasActive : win32::GetActiveWindow() == hwnd;
    operation = fCaptionActive && win32::GetActiveWindow() != hwnd ? SDL_FLASH_BRIEFLY : SDL_FLASH_CANCEL;
    if (!CompatWindowIO().pfnFlashWindow(lpwin->lpWindow.get(), operation)) {
        win32::SetLastError(win32::ERROR_NOT_SUPPORTED); return 0;
    }
    lpwin->fCaptionActive = fCaptionActive;
    // Caption callbacks can destroy the HWND; retain the prior value locally.
    win32::SendMessageA(hwnd, win32::WM_NCACTIVATE, static_cast<WPARAM>(fCaptionActive), 0);
    return fWasActive;
}

HWND win32::SetFocus(HWND hwnd) {
    HWND lpwin = LpCompatWindow(hwnd), lp, hwndOld = win32::GetFocus();
    if (hwnd && (!lpwin || lpwin->fDestroying)) return nullptr;
    for (lp = lpwin; lp; lp = lp->hwndParent)
        if (lp->dwStyle & win32::WS_DISABLED) return nullptr;
    if (hwndOld == hwnd) return hwndOld;
    // Removing keyboard focus does not deactivate the top-level window.
    if (hwnd) CompatSetActive(HwndCompatRoot(hwnd));
    hwndFocus = hwnd;
    if (hwndOld) win32::SendMessageA(hwndOld, win32::WM_KILLFOCUS, reinterpret_cast<WPARAM>(hwnd), 0);
    // A focus callback can destroy or redirect the requested target.
    if (hwndFocus == hwnd && LpCompatWindow(hwnd))
        win32::SendMessageA(hwnd, win32::WM_SETFOCUS, reinterpret_cast<WPARAM>(hwndOld), 0);
    return hwndOld;
}

BOOL win32::EnableWindow(HWND hwnd, BOOL fEnable) {
    HWND lpwin = LpCompatWindow(hwnd);
    BOOL fWasDisabled;
    if (!lpwin || lpwin->fDestroying) return 0;
    fWasDisabled = (lpwin->dwStyle & win32::WS_DISABLED) != 0;
    fEnable = !!fEnable;
    if (fWasDisabled == !fEnable) return fWasDisabled;
    if (!fEnable) {
        win32::SendMessageA(hwnd, win32::WM_CANCELMODE, 0, 0);
        if (!lpwin->fAlive) return fWasDisabled;
        lpwin->dwStyle |= win32::WS_DISABLED;
        if (win32::GetFocus() == hwnd || win32::IsChild(hwnd, win32::GetFocus())) win32::SetFocus(nullptr);
    } else lpwin->dwStyle &= ~win32::WS_DISABLED;
    /* External modal pickers own focus. Changing native focusability here can
       make a compositor withdraw the fullscreen title while the picker opens. */
    if (lpwin->fAlive && lpwin->lpWindow.get() && lpwin->cNativeFileDialogs == 0)
        SDL_SetWindowFocusable(lpwin->lpWindow.get(), fEnable && !(lpwin->dwExStyle & win32::WS_EX_NOACTIVATE));
    if (lpwin->fAlive) win32::SendMessageA(hwnd, win32::WM_ENABLE, static_cast<WPARAM>(fEnable), 0);
    return fWasDisabled;
}

static COMPATMOUSEHITRESULT HwndCompatHit(HWND hwnd, POINT pt, bool fPoint) {
    HWND lp;
    RECT rc, client;
    if (!win32::IsWindowEnabled(hwnd)) return {nullptr, pt};
    if (!CompatGetSurfaceRect(hwnd, &rc) || pt.x < 0 || pt.y < 0 || pt.x >= rc.right || pt.y >= rc.bottom)
        return {hwnd, pt};
    win32::GetClientRect(hwnd, &client);
    for (lp = win32::GetWindow(hwnd, win32::GW_CHILD); lp; lp = win32::GetWindow(lp, win32::GW_HWNDNEXT)) {
        if ((!lp->fNcScroll && (pt.x >= client.right || pt.y >= client.bottom)) || !win32::IsWindowVisible(lp) || !win32::IsWindowEnabled(lp) ||
            (lp->iControl == 2 && (fPoint || !(lp->dwStyle & win32::SS_NOTIFY))) ||
            (lp->iControl == 1 && (lp->dwStyle & win32::BS_TYPEMASK) == win32::BS_GROUPBOX) ||
            pt.x < lp->rcChild.left || pt.x >= lp->rcChild.right ||
            pt.y < lp->rcChild.top || pt.y >= lp->rcChild.bottom) continue;
        pt.x -= lp->rcChild.left; pt.y -= lp->rcChild.top;
        return HwndCompatHit(lp, pt, fPoint);
    }
    return {hwnd, pt};
}

COMPATMOUSEHITRESULT HwndCompatMouse(HWND hwnd, POINT pt) { return HwndCompatHit(hwnd, pt, false); }

HWND win32::WindowFromPoint(POINT pt) {
    HWND hwnd, hwndPointer = nullptr;
    const char *pszDriver;
    RECT rc;
    POINT ptClient;
    if (!SDL_IsMainThread()) return nullptr;
    pszDriver = CompatInputIO().pfnGetCurrentVideoDriver();
    if (pszDriver && !std::strcmp(pszDriver, "wayland")) hwndPointer = HwndCompatPointerRoot();
    for (hwnd = hwndFirstTop; hwnd; hwnd = hwnd->hwndZNext) {
        // Owner-local coordinates cannot distinguish independent Wayland roots.
        // Route pointer queries through the surface that supplied the event.
        if (hwndPointer && hwnd != hwndPointer) continue;
        if (!win32::IsWindowVisible(hwnd) || !win32::IsWindowEnabled(hwnd) || !win32::GetWindowRect(hwnd, &rc) ||
            !win32::PtInRect(&rc, pt)) continue;
        ptClient = pt;
        if (win32::ScreenToClient(hwnd, &ptClient)) {
            if (ptClient.y < 0 && ptClient.y >= -CyCompatMenuBar(hwnd) && ptClient.x >= 0 &&
                ptClient.x < hwnd->cxMenu) return hwnd;
            return HwndCompatHit(hwnd, ptClient, true).hwnd;
        }
    }
    return nullptr;
}

HWND win32::GetFocus(void) { return LpCompatWindow(hwndFocus); }

HWND win32::GetActiveWindow(void) { return LpCompatWindow(hwndActive); }

void CompatFocusWindow(HWND hwnd) {
    HWND hwndOld = hwndFocus;

    // Queued SDL activation must not give a disabled modal owner input focus.
    if (hwnd && !win32::IsWindowEnabled(hwnd)) return;
    CompatSetActive(HwndCompatRoot(hwnd));
    if (hwnd == hwndOld)
        return;
    hwndFocus = hwnd;
    if (LpCompatWindow(hwndOld)) {
        CompatPostInput(hwndOld, win32::WM_KILLFOCUS, reinterpret_cast<WPARAM>(hwnd), 0);
        CompatPostInput(hwndOld, win32::WM_ACTIVATE, win32::WA_INACTIVE, 0);
    }
    if (hwnd) {
        CompatPostInput(hwnd, win32::WM_SETFOCUS, reinterpret_cast<WPARAM>(hwndOld), 0);
        CompatPostInput(hwnd, win32::WM_ACTIVATE, win32::WA_ACTIVE, 0);
    }
}

static void ShutdownCompatRuntime(bool fNotify) {
    HWND lpwin, lpwinNext;
    COMPATCLASS *lpclass, *lpclassNext;

    if (!SDL_IsMainThread())
        return;
    if (CCompatDispatch() != 0) {
        SDL_SetError("StarsCompatShutdown cannot run inside a window procedure");
        return;
    }
    fShutdown = 1;
    CompatStopAsyncMessages();
    if (fResizeWatch) SDL_RemoveEventWatch(FWatchLiveResize, nullptr);
    fResizeWatch = 0;
    StarsCompatEndDialogSequence();
    for (lpwin = lpWindows; lpwin; lpwin = lpwin->lpNext)
        if (lpwin->fAlive && !lpwin->fDestroying) {
            if (fNotify) win32::DestroyWindow(lpwin);
            else DestroyCompatWindow(lpwin, false, false);
        }
    CompatShutdownInspector();
    CompatClearMessages();
    CompatResetInput();
    CompatClearTimers();
    CompatShutdownImages();
    for (lpwin = lpWindows; lpwin; lpwin = lpwinNext) {
        lpwinNext = lpwin->lpNext;
        delete lpwin;
    }
    for (lpclass = lpClasses; lpclass; lpclass = lpclassNext) {
        lpclassNext = lpclass->lpNext;
        delete lpclass;
    }
    CompatShutdownGdi();
    CompatShutdownMemory();
    CompatShutdownFiles();
    CompatShutdownMenus();
    CompatShutdownAccelerators();
    CompatShutdownAudio();
    lpWindows = nullptr;
    lpClasses = nullptr;
    hwndFocus = nullptr;
    hwndActive = nullptr;
    hwndFirstTop = nullptr;
    atomNext = 1;
    if (fVideoOwned)
        SDL_QuitSubSystem(SDL_INIT_VIDEO);
    fVideoOwned = 0;
    fShutdown = 0;
}

bool StarsCompatCanShutdown() noexcept { return SDL_IsMainThread() && CCompatDispatch() == 0; }

void StarsCompatShutdown(void) { ShutdownCompatRuntime(true); }
void StarsCompatProcessExit(void) { ShutdownCompatRuntime(false); }
