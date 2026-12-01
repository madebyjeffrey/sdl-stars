#include <SDL3/SDL.h>
#include <algorithm>
#include <array>
#include <cerrno>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <limits>
#include <memory>
#include <mutex>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>
/* C++20 adaptation of Free API message queue and winuser_message.cpp.
 * Copyright (c) 2026 Robert Vokac. MIT license: ../LICENSE.free-api.
 * Stars adaptation: real filters, synchronous sends and no fallback window routing.
 */
import stars.win32;
#include <cstring>
#include <cstdlib>
import stars.foundation;
#include <atomic>
#include <initializer_list>
#include <new>



struct COMPATMESSAGE {
    win32::MSG msg;
    STARSCOMPATPAYLOAD payload;
    void *lpvCallbackContext;
    BOOL fTimer, fInput;
    BYTE rgbKey[256];
    struct COMPATMESSAGE *lpNext;
};

static COMPATMESSAGE *lpFirst, *lpLast;
static void FreeMessage(COMPATMESSAGE *lp) noexcept {
    if (lp) { lp->~COMPATMESSAGE(); std::free(lp); }
}
using COMPATMESSAGEOWNER = NATIVEOWNER<COMPATMESSAGE, FreeMessage>;
static COMPATMESSAGE *lpPending, *lpDispatchPayload;

static COMPATMESSAGEOWNER TakePayloadMessage(const win32::MSG &msg) noexcept {
    for (auto **first : {&lpPending, &lpFirst}) {
        COMPATMESSAGE **lplpMatched = nullptr;
        COMPATMESSAGE **lplpTimed = nullptr;
        for (auto **link = first; *link; link = &(*link)->lpNext) {
            auto *lp = *link;
            if ((lp->payload || (lp->fTimer && lp->lpvCallbackContext)) && lp->msg.hwnd == msg.hwnd && lp->msg.message == msg.message &&
                lp->msg.wParam == msg.wParam && lp->msg.lParam == msg.lParam) {
                lplpMatched = link;
                if (msg.message != win32::WM_TIMER) break;
                // Dequeued timers are stored newest first. Prefer the capture for this tick,
                // then the oldest capture if multiple timer messages share a tick.
                if (lp->msg.time == msg.time) lplpTimed = link;
            }
        }
        if (lplpTimed) lplpMatched = lplpTimed;
        if (lplpMatched) {
            auto *lp = *lplpMatched;
            *lplpMatched = lp->lpNext;
            if (lpLast == lp) {
                lpLast = lpFirst;
                if (lpLast) while (lpLast->lpNext) lpLast = lpLast->lpNext;
            }
            lp->lpNext = nullptr;
            return COMPATMESSAGEOWNER(lp);
        }
    }
    return {};
}

void *PvCompatMessagePayload(WPARAM id) noexcept {
    return lpDispatchPayload && lpDispatchPayload->msg.wParam == id ? lpDispatchPayload->payload.get() : nullptr;
}

static int cDispatch;

class COMPATDISPATCHSCOPE {
public:
    COMPATDISPATCHSCOPE() noexcept { cDispatch++; }
    ~COMPATDISPATCHSCOPE() noexcept { cDispatch--; }
    COMPATDISPATCHSCOPE(const COMPATDISPATCHSCOPE &) = delete;
    COMPATDISPATCHSCOPE &operator=(const COMPATDISPATCHSCOPE &) = delete;
};

int CCompatDispatch(void) { return cDispatch; }

BOOL win32::PostMessageA(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    COMPATMESSAGE *lpmsg;

    if (!SDL_IsMainThread() || (hwnd && !LpCompatWindow(hwnd)))
        return 0;
    lpmsg = static_cast<COMPATMESSAGE *>((CompatMessageAllocIO().pfnAllocateZero(1, sizeof(*lpmsg))));
    if (!lpmsg) {
        SDL_SetError("Win32 message allocation failed");
        return 0;
    }
    lpmsg = ::new (lpmsg) COMPATMESSAGE{};
    COMPATMESSAGEOWNER message(lpmsg);
    lpmsg->msg.hwnd = hwnd;
    lpmsg->msg.message = msg;
    lpmsg->msg.wParam = wParam;
    lpmsg->msg.lParam = lParam;
    lpmsg->msg.time = win32::GetTickCount();
    if (lpLast)
        lpLast->lpNext = lpmsg;
    else
        lpFirst = lpmsg;
    lpLast = lpmsg;
    message.release();
    return 1;
}

struct COMPATASYNCPOST {
    HWND hwnd = nullptr;
    std::uint64_t idWindow = 0;
    UINT msg = 0;
    WPARAM wParam = 0;
    LPARAM lParam = 0;
    STARSCOMPATPAYLOAD payload;
    std::atomic<unsigned> cRef{2}; // Producer and registry; SDL only borrows.
    std::uintptr_t id = 0;
    COMPATASYNCPOST *lpNext = nullptr;
};

static NATIVEFLAGLOCK lockPosts;
static COMPATASYNCPOST *lpPosts;
static bool fAcceptPosts = true;
static std::uintptr_t idPostNext = 1;
static WPARAM idPayloadNext = 1;

static void ReleasePost(COMPATASYNCPOST *lp) noexcept {
    if (lp->cRef.fetch_sub(1, std::memory_order_acq_rel) == 1) {
        lp->~COMPATASYNCPOST();
        std::free(lp);
    }
}

using COMPATASYNCOWNER = NATIVEOWNER<COMPATASYNCPOST, ReleasePost>;

static COMPATASYNCOWNER TakePost(const void *pv, std::uintptr_t id) noexcept {
    std::unique_lock guard(lockPosts);
    for (auto **link = &lpPosts; *link; link = &(*link)->lpNext) {
        auto *lp = *link;
        if (lp == pv && lp->id == id) {
            *link = lp->lpNext;
            lp->lpNext = nullptr;
            return COMPATASYNCOWNER(lp);
        }
    }
    return {};
}

void CompatStartAsyncMessages() noexcept {
    std::unique_lock guard(lockPosts);
    fAcceptPosts = true;
}

void CompatStopAsyncMessages() noexcept {
    COMPATASYNCPOST *lp;
    {
        std::unique_lock guard(lockPosts);
        fAcceptPosts = false;
        lp = std::exchange(lpPosts, nullptr);
    }
    while (lp) {
        auto *next = lp->lpNext;
        COMPATASYNCOWNER post(lp);
        lp = next;
    }
}

static bool PostOwnedMessage(std::uint64_t idWindow, UINT msg, STARSCOMPATPAYLOAD payload, LPARAM lParam) {
    {
        std::unique_lock guard(lockPosts);
        if (!fAcceptPosts) return 0;
    }
    HWND hwnd = StarsCompatResolveWindow(idWindow);
    if (!hwnd || !payload || idPayloadNext == 0) return 0;
    WPARAM id = idPayloadNext++;
    if (!win32::PostMessageA(hwnd, msg, id, lParam)) return 0;
    lpLast->payload = std::move(payload);
    return 1;
}

static bool PushAsyncPost(COMPATASYNCPOST *lp) noexcept {
    COMPATASYNCOWNER producer(lp);
    {
        std::unique_lock guard(lockPosts);
        if (!fAcceptPosts || idPostNext == 0) {
            // Only the producer owns a record that was never registered.
            lp->cRef.store(1, std::memory_order_relaxed);
            return 0;
        }
        lp->id = idPostNext++;
        lp->lpNext = lpPosts;
        lpPosts = lp;
    }
    SDL_Event event{};
    event.type = SDL_EVENT_USER;
    event.user.code = COMPAT_ASYNC_POST_CODE;
    event.user.data1 = lp;
    event.user.data2 = reinterpret_cast<void *>(lp->id);
    BOOL fOk = 0;
    // Do not hold the registry lock across SDL event-watch callbacks.
    try { fOk = SDL_PushEvent(&event); } catch (...) {}
    if (!fOk) {
        auto registered = TakePost(lp, lp->id);
    }
    return fOk;
}

bool StarsCompatPostMessageAsync(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    if (SDL_IsMainThread()) return win32::PostMessageA(hwnd, msg, wParam, lParam);
    void *pv = CompatMessageAllocIO().pfnAllocate(sizeof(COMPATASYNCPOST));
    if (!pv) return 0;
    auto *lp = ::new (pv) COMPATASYNCPOST;
    lp->hwnd = hwnd; lp->msg = msg; lp->wParam = wParam; lp->lParam = lParam;
    return PushAsyncPost(lp);
}

bool StarsCompatPostOwnedMessageAsync(std::uint64_t idWindow, UINT msg, STARSCOMPATPAYLOAD payload, LPARAM lParam) {
    if (SDL_IsMainThread()) return PostOwnedMessage(idWindow, msg, std::move(payload), lParam);
    if (!payload) return 0;
    void *pv = CompatMessageAllocIO().pfnAllocate(sizeof(COMPATASYNCPOST));
    if (!pv) return 0;
    auto *lp = ::new (pv) COMPATASYNCPOST;
    lp->idWindow = idWindow; lp->msg = msg; lp->lParam = lParam;
    lp->payload = std::move(payload);
    return PushAsyncPost(lp);
}

void CompatConsumeAsyncMessage(const SDL_Event *event) {
    auto post = TakePost(event->user.data1, reinterpret_cast<std::uintptr_t>(event->user.data2));
    if (!post) return; // Canceled/stale SDL events never dereference their old data.
    auto *lp = post.get();
    if (lp->payload) PostOwnedMessage(lp->idWindow, lp->msg, std::move(lp->payload), lp->lParam);
    else win32::PostMessageA(lp->hwnd, lp->msg, lp->wParam, lp->lParam);
}

bool CompatPostInput(HWND hwnd, UINT msg, WPARAM w, LPARAM l) {
    /* Keep the newest consecutive motion, without merging across button/key
       changes or application-posted messages. Old pointer positions otherwise
       accumulate behind expensive map redraws during captured thumb dragging. */
    if (SDL_IsMainThread() && msg == win32::WM_MOUSEMOVE && lpLast && lpLast->fInput &&
        lpLast->msg.hwnd == hwnd && lpLast->msg.message == msg && lpLast->msg.wParam == w) {
        lpLast->msg.lParam = l;
        lpLast->msg.time = win32::GetTickCount();
        if (const auto pt = CompatCopyInput(std::span<BYTE, 256>{lpLast->rgbKey}); pt) lpLast->msg.pt = *pt;
        return 1;
    }
    if (!win32::PostMessageA(hwnd, msg, w, l)) return 0;
    lpLast->fInput = 1;
    if (const auto pt = CompatCopyInput(std::span<BYTE, 256>{lpLast->rgbKey}); pt) lpLast->msg.pt = *pt;
    return 1;
}

bool CompatQueueTimer(HWND hwnd, UINT_PTR id, TIMERPROC lpfn, void *lpvCallbackContext) {
    if (!win32::PostMessageA(hwnd, win32::WM_TIMER, id, reinterpret_cast<LPARAM>(lpfn))) return 0;
    lpLast->fTimer = 1;
    lpLast->lpvCallbackContext = lpvCallbackContext;
    return 1;
}

static void PurgeMessageChain(COMPATMESSAGE *&first, HWND hwnd, bool fAll) noexcept {
    for (auto **link = &first; *link;) {
        auto *lp = *link;
        if (fAll || lp->msg.hwnd == hwnd) {
            *link = lp->lpNext;
            FreeMessage(lp);
        } else link = &lp->lpNext;
    }
}

void CompatPurgeMessages(HWND hwnd) {
    PurgeMessageChain(lpFirst, hwnd, false);
    PurgeMessageChain(lpPending, hwnd, false);
    lpLast = lpFirst;
    if (lpLast) while (lpLast->lpNext) lpLast = lpLast->lpNext;
}

void CompatClearMessages() {
    CompatStopAsyncMessages();
    PurgeMessageChain(lpFirst, nullptr, true);
    PurgeMessageChain(lpPending, nullptr, true);
    lpLast = nullptr;
}

static bool FMessageMatches(const win32::MSG *lpmsg, HWND hwnd, UINT msgMin, UINT msgMax) {
    if (lpmsg->message == win32::WM_QUIT)
        return 1;
    if (reinterpret_cast<INT_PTR>(hwnd) == -1) {
        if (lpmsg->hwnd)
            return 0;
    } else if (hwnd && lpmsg->hwnd != hwnd && !win32::IsChild(hwnd, lpmsg->hwnd))
        return 0;
    return (msgMin == 0 && msgMax == 0) || (lpmsg->message >= msgMin && lpmsg->message <= msgMax);
}

static bool FValidFilter(HWND hwnd, UINT msgMin, UINT msgMax) {
    if (!SDL_IsMainThread() || (hwnd && reinterpret_cast<INT_PTR>(hwnd) != -1 && !LpCompatWindow(hwnd)) || msgMin > msgMax) {
        SDL_SetError("Invalid window or message filter on Win32 UI thread");
        return 0;
    }
    return 1;
}

static bool FQueuedMessage(LPMSG lpOut, HWND hwnd, UINT msgMin, UINT msgMax, UINT flags, BOOL fTimer) {
    COMPATMESSAGE *lpmsg, *lpPrev = nullptr;

    for (lpmsg = lpFirst; lpmsg; lpPrev = lpmsg, lpmsg = lpmsg->lpNext) {
        if (lpmsg->fTimer != fTimer || !FMessageMatches(&lpmsg->msg, hwnd, msgMin, msgMax))
            continue;
        *lpOut = lpmsg->msg;
        if (flags & win32::PM_REMOVE) {
            if (lpmsg->fInput) CompatReadInput(std::span<const BYTE, 256>{lpmsg->rgbKey});
            if (lpPrev) lpPrev->lpNext = lpmsg->lpNext;
            else lpFirst = lpmsg->lpNext;
            if (lpLast == lpmsg) lpLast = lpPrev;
            if (lpmsg->fTimer) CompatTimerDequeued(lpmsg->msg.hwnd, lpmsg->msg.wParam);
            if (lpmsg->payload || (lpmsg->fTimer && lpmsg->lpvCallbackContext)) {
                lpmsg->lpNext = lpPending;
                lpPending = lpmsg;
            } else FreeMessage(lpmsg);
        }
        return 1;
    }
    return 0;
}

BOOL win32::PeekMessageA(LPMSG lpOut, HWND hwnd, UINT msgMin, UINT msgMax, UINT flags) {
    SDL_Event event;

    if (!lpOut || !FValidFilter(hwnd, msgMin, msgMax)) return 0;
    if (SDL_WasInit(SDL_INIT_VIDEO) & SDL_INIT_VIDEO) {
#ifdef __APPLE__
        if (HwndCompatModalDialog()) {
            CompatRunModalEventSession();
            while (SDL_PeepEvents(&event, 1, SDL_GETEVENT, SDL_EVENT_FIRST, SDL_EVENT_LAST) > 0) CompatRouteEvent(&event);
        } else
#endif
            while (SDL_PollEvent(&event)) CompatRouteEvent(&event);
    }
    if (FQueuedMessage(lpOut, hwnd, msgMin, msgMax, flags, 0)) return 1;
    if (CompatPeekPaint(lpOut, hwnd, msgMin, msgMax)) return 1;
    // A caller may validate after drawing with GetDC instead of entering WM_PAINT.
    CompatFlushPresent();
    CompatGenerateTimer(hwnd, msgMin, msgMax);
    return FQueuedMessage(lpOut, hwnd, msgMin, msgMax, flags, 1);
}

BOOL win32::GetMessageA(LPMSG lpmsg, HWND hwnd, UINT msgMin, UINT msgMax) {
    SDL_Event event;
    int cMillis;
    BOOL fMessage;

    if (!lpmsg || !FValidFilter(hwnd, msgMin, msgMax))
        return -1;
    for (;;) {
        // Thread timers have no enclosing HWND to abort. Let every modal
        // pump finish its C cleanup before the C++ caller receives the error.
        if (FStarsErrorPending()) return -1;
        fMessage = win32::PeekMessageA(lpmsg, hwnd, msgMin, msgMax, win32::PM_REMOVE);
        // Peeking also routes SDL events, which can invoke application code.
        if (FStarsErrorPending()) return -1;
        if (fMessage)
            return lpmsg->message == win32::WM_QUIT ? 0 : 1;
        cMillis = CMillisCompatTimerWait(hwnd, msgMin, msgMax);
        if (!(SDL_WasInit(SDL_INIT_EVENTS) & SDL_INIT_EVENTS)) return -1;
#ifdef __APPLE__
        if (HwndCompatModalDialog()) {
            SDL_Delay(cMillis < 0 ? 10u : static_cast<Uint32>(StarsMax(1, StarsMin(cMillis, 10))));
            continue;
        }
#endif
        if (SDL_WaitEventTimeout(&event, cMillis)) CompatRouteEvent(&event);
        else if (cMillis == -1) return -1;
    }
}

BOOL win32::WaitMessage(void) {
    win32::MSG msg;
    SDL_Event event;
    int cMillis;

    if (!SDL_IsMainThread())
        return 0;
    while (!win32::PeekMessageA(&msg, nullptr, 0, 0, win32::PM_NOREMOVE)) {
        cMillis = CMillisCompatTimerWait(nullptr, 0, 0);
        if (!(SDL_WasInit(SDL_INIT_EVENTS) & SDL_INIT_EVENTS)) return 0;
#ifdef __APPLE__
        if (HwndCompatModalDialog()) {
            SDL_Delay(cMillis < 0 ? 10u : static_cast<Uint32>(StarsMax(1, StarsMin(cMillis, 10))));
            continue;
        }
#endif
        if (SDL_WaitEventTimeout(&event, cMillis)) CompatRouteEvent(&event);
        else if (cMillis == -1) return 0;
    }
    return 1;
}

void win32::PostQuitMessage(int code) {
    win32::PostMessageA(nullptr, win32::WM_QUIT, static_cast<WPARAM>(code), 0);
}

LRESULT win32::CallWindowProcA(WNDPROC lpfn, HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    if (!SDL_IsMainThread() || !lpfn)
        return 0;
    COMPATDISPATCHSCOPE dispatch;
    return CompatInvokeWindowProc(lpfn, hwnd, msg, wParam, lParam);
}

LRESULT win32::SendMessageA(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    HWND lpwin = LpCompatWindow(hwnd);

    if (!lpwin)
        return 0;
    if (msg == win32::WM_SIZE) CompatLayoutScrollbars(hwnd);
    if (!win32::IsWindow(hwnd)) return 0;
    return win32::CallWindowProcA(lpwin->lpfnWndProc, hwnd, msg, wParam, lParam);
}

LRESULT win32::DispatchMessageA(const win32::MSG *lpmsg) {
    if (!lpmsg || !SDL_IsMainThread() || lpmsg->message == win32::WM_QUIT) return 0;
    auto payload = TakePayloadMessage(*lpmsg);
    StarsRestore restorePayload(lpDispatchPayload);
    lpDispatchPayload = payload.get();
    if (lpmsg->message == win32::WM_TIMER && lpmsg->lParam) {
        if (lpmsg->hwnd && !LpCompatWindow(lpmsg->hwnd)) return 0;
        COMPATDISPATCHSCOPE dispatch;
        COMPATCALLBACKCONTEXTSCOPE context(payload ? payload->lpvCallbackContext : PvCompatCallbackContext());
        CompatInvokeTimerProc(reinterpret_cast<TIMERPROC>(lpmsg->lParam), lpmsg->hwnd, win32::WM_TIMER, lpmsg->wParam, win32::GetTickCount());
        return 0;
    }
    if (!lpmsg->hwnd) return 0;
    return win32::SendMessageA(lpmsg->hwnd, lpmsg->message, lpmsg->wParam, lpmsg->lParam);
}

BOOL win32::TranslateMessage(const win32::MSG *lpmsg) {
    // SDL text events supply printable characters, but omit control characters.
    if (lpmsg && (lpmsg->message == win32::WM_KEYDOWN || lpmsg->message == win32::WM_SYSKEYDOWN) &&
        (lpmsg->wParam == win32::VK_BACK || lpmsg->wParam == win32::VK_TAB ||
         lpmsg->wParam == win32::VK_RETURN || lpmsg->wParam == win32::VK_ESCAPE))
        win32::PostMessageA(lpmsg->hwnd, lpmsg->message == win32::WM_KEYDOWN ? win32::WM_CHAR : win32::WM_SYSCHAR,
                     lpmsg->wParam, lpmsg->lParam);
    return lpmsg && (lpmsg->message == win32::WM_KEYDOWN || lpmsg->message == win32::WM_KEYUP ||
                     lpmsg->message == win32::WM_SYSKEYDOWN || lpmsg->message == win32::WM_SYSKEYUP);
}

LRESULT win32::DefWindowProcA(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    HWND lpwin = LpCompatWindow(hwnd);
    std::size_t cch;
    const char *psz;
    char *pszNew;

    if (!lpwin)
        return 0;
    if (FCompatMenuMessage(hwnd, msg, wParam, lParam)) return 0;
    switch (msg) {
    case win32::WM_SETCURSOR:
        if (lpwin->hwndParent && win32::SendMessageA(lpwin->hwndParent, msg, wParam, lParam)) return 1;
        if (!LpCompatWindow(hwnd)) return 0;
        if (LOWORD(lParam) != win32::HTCLIENT) { win32::SetCursor(win32::LoadCursorA(nullptr, win32::MAKEINTRESOURCE(32512))); return 1; }
        if (lpwin->lpclass->wc.hCursor) { win32::SetCursor(lpwin->lpclass->wc.hCursor); return 1; }
        return 0;
    case win32::WM_NCACTIVATE:
        lpwin->fCaptionActive = !!wParam;
        return 1;
    case win32::WM_MOUSEWHEEL:
    case win32::WM_MOUSEHWHEEL:
        if (lpwin->hwndParent) return win32::SendMessageA(lpwin->hwndParent, msg, wParam, lParam);
        return 0;
    case win32::WM_CANCELMODE:
        if (win32::GetCapture() == hwnd) win32::ReleaseCapture();
        return 0;
    case win32::WM_PAINT: {
        PAINTSTRUCT ps;
        if (win32::BeginPaint(hwnd, &ps))
            win32::EndPaint(hwnd, &ps);
        return 0;
    }
    case win32::WM_ERASEBKGND:
        if (lpwin->lpclass->wc.hbrBackground) {
            RECT rc;
            win32::GetClientRect(hwnd, &rc);
            return win32::FillRect(reinterpret_cast<HDC>(wParam), &rc, lpwin->lpclass->wc.hbrBackground);
        }
        return 0;
    case win32::WM_WINDOWPOSCHANGING: {
        WINDOWPOS *lpwp = reinterpret_cast<WINDOWPOS *>(lParam);
        MINMAXINFO mmi = {};
        const SDL_DisplayMode *lpMode;
        if (!lpwp || (lpwp->flags & win32::SWP_NOSIZE) || lpwin->hwndParent ||
            ((lpwin->dwStyle & win32::WS_POPUP) && !(lpwin->dwStyle & win32::WS_THICKFRAME))) return 0;
        lpMode = SDL_GetCurrentDisplayMode(SDL_GetDisplayForWindow(lpwin->lpWindow.get()));
        if (lpMode) {
            mmi.ptMaxSize.x = mmi.ptMaxTrackSize.x = lpMode->w;
            mmi.ptMaxSize.y = mmi.ptMaxTrackSize.y = lpMode->h;
        }
        win32::SendMessageA(hwnd, win32::WM_GETMINMAXINFO, 0, reinterpret_cast<LPARAM>(&mmi));
        if (!LpCompatWindow(hwnd)) return 0;
        if (mmi.ptMinTrackSize.x > 0) lpwp->cx = StarsMax(lpwp->cx, mmi.ptMinTrackSize.x);
        if (mmi.ptMinTrackSize.y > 0) lpwp->cy = StarsMax(lpwp->cy, mmi.ptMinTrackSize.y);
        if (mmi.ptMaxTrackSize.x > 0) lpwp->cx = StarsMin(lpwp->cx, mmi.ptMaxTrackSize.x);
        if (mmi.ptMaxTrackSize.y > 0) lpwp->cy = StarsMin(lpwp->cy, mmi.ptMaxTrackSize.y);
        return 0;
    }
    case win32::WM_WINDOWPOSCHANGED: {
        const WINDOWPOS *lpwp = reinterpret_cast<const WINDOWPOS *>(lParam);
        RECT rc;
        POINT pt = {0, 0};
        UINT flags;
        if (!lpwp) return 0;
        flags = lpwp->flags;
        if (!(flags & win32::SWP_NOSIZE) && win32::GetClientRect(hwnd, &rc))
            win32::SendMessageA(hwnd, win32::WM_SIZE, win32::IsIconic(hwnd) ? win32::SIZE_MINIMIZED :
                         win32::IsZoomed(hwnd) ? win32::SIZE_MAXIMIZED : win32::SIZE_RESTORED, win32::MAKELPARAM(rc.right, rc.bottom));
        if (!(flags & win32::SWP_NOMOVE) && LpCompatWindow(hwnd)) {
            if (lpwin->hwndParent) {
                pt.x = lpwin->rcChild.left; pt.y = lpwin->rcChild.top;
            } else win32::ClientToScreen(hwnd, &pt);
            win32::SendMessageA(hwnd, win32::WM_MOVE, 0, win32::MAKELPARAM(pt.x, pt.y));
        }
        return 0;
    }
    case win32::WM_NCCREATE:
        return 1;
    case win32::WM_CLOSE:
        win32::DestroyWindow(hwnd);
        return 0;
    case win32::WM_SETTEXT: {
        std::string_view szText;
        if (!lParam) return 0;
        szText = reinterpret_cast<const char *>(lParam);
        if (!FUtf8Valid(szText) || !(pszNew = SDL_strdup(szText.data()))) return 0;
        NATIVEOWNER<char, SDL_free> pszOwner(pszNew);
        if (lpwin->lpWindow.get() && !FCompatNativeTitle(lpwin->lpWindow.get(), pszNew)) {
            return 0;
        }
        SDL_free(lpwin->pszTitle);
        lpwin->pszTitle = pszOwner.release();
        lpwin->cchTitle = szText.size();
        return 1;
    }
    case win32::WM_GETTEXT:
        if (!lParam || wParam == 0)
            return 0;
        psz = lpwin->pszTitle;
        cch = CchUtf8Prefix(psz, static_cast<std::size_t>(wParam) - 1);
        std::copy_n(psz, cch, reinterpret_cast<char *>(lParam)); (reinterpret_cast<char *>(lParam))[cch] = 0;
        return static_cast<LRESULT>(cch);
    case win32::WM_GETTEXTLENGTH:
        return static_cast<LRESULT>(lpwin->cchTitle);
    default:
        // WM_DESTROY does not quit: the application's last-window policy owns WM_QUIT.
        return 0;
    }
}
