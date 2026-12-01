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
#include <mutex>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <variant>
#include <vector>
import stars.ui;
import stars.controls;
import stars.core;
import stars.errors;
#include <memory>
#include <new>

constexpr auto wmRefitPlanetPane = (win32::WM_USER + 37);

struct PLANETPANE {
    HWND hwndContent;
    int x, y, dxContent, dyContent, dxOuter, dyOuter;
    int idSelection, grobjSelection;
    std::int16_t dWheel;
    bool fRefitting, fPending;
};

static PLANETPANE *LpPlanetPane(HWND hwnd) {
    return reinterpret_cast<PLANETPANE *>(win32::GetWindowLongPtrA(hwnd, win32::GWLP_USERDATA));
}

static void RefitPlanetPane(APPSESSION &app, HWND hwnd) {
    PLANETPANE *lp = LpPlanetPane(hwnd);
    TILE *rgtile;
    RECT rcContent;
    int dx = 198, dy = 0, cTile, i;

    if (!lp || lp->fRefitting || !win32::IsWindow(lp->hwndContent)) return;
    lp->fRefitting = 1; lp->fPending = 0;
    rgtile = app.state.sel.grobj == grobjFleet ? app.lpui->rgtileShip : app.lpui->rgtilePlanet;
    cTile = app.state.sel.grobj == grobjFleet ? 7 : 6;
    if (app.state.sel.id != -1) {
        for (i = 0; i < cTile; i++) {
            dx = (((dx) > ((rgtile[i].iCol + 1) * 198)) ? (dx) : ((rgtile[i].iCol + 1) * 198));
            dy = (((dy) > (rgtile[i].yTop + (rgtile[i].fPopped ? rgtile[i].dyFull : app.state.dyArial8 + 3) + 4)) ? (dy) : (rgtile[i].yTop + (rgtile[i].fPopped ? rgtile[i].dyFull : app.state.dyArial8 + 3) + 4));
        }
    }
    if (lp->idSelection != app.state.sel.id || lp->grobjSelection != app.state.sel.grobj) {
        lp->x = lp->y = 0; lp->dWheel = 0;
        lp->idSelection = app.state.sel.id; lp->grobjSelection = app.state.sel.grobj;
    }
    win32::GetWindowRect(lp->hwndContent, &rcContent);
    {
        const controls::ScrollPanel panel(hwnd);
        panel.SetContent(controls::ControlRef(lp->hwndContent), false);
        // The planet window retains its game-specific wheel and tile policies.
        // Mark controls before Fit sends the content's synchronous resize.
        RECT rcViewport{};
        ControlIO().pfnGetClientRect(hwnd, &rcViewport);
        if (rcContent.right - rcContent.left != std::max(dx, rcViewport.right) ||
            rcContent.bottom - rcContent.top != std::max(dy, rcViewport.bottom) || dx != lp->dxContent || dy != lp->dyContent)
            for (i = 0; i < cTile; ++i) rgtile[i].fFixCtls = 1;
        lp->dxContent = dx; lp->dyContent = dy;
        panel.Fit({dx, dy}, {lp->x, lp->y});
        if (!panel.FAlive()) return;
        const auto position = panel.Position();
        lp->x = position.x; lp->y = position.y;
    }
    lp->fRefitting = 0;
}

LRESULT  PlanetPaneWndProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam) {
    APPSESSION &app = AppCompatCallbackContext();

    PLANETPANE *lp = LpPlanetPane(hwnd);
    RECT rc;
    WHEELNOTCHESRESULT wheel;
    int iAxis, iCode, iPosition, d, c;

    switch (message) {
    case win32::WM_CREATE: {
        std::unique_ptr<PLANETPANE> pane(new (std::nothrow) PLANETPANE{});
        lp = pane.get();
        if (!lp) return -1;
        win32::SetWindowLongPtrA(hwnd, win32::GWLP_USERDATA, reinterpret_cast<LONG_PTR>(lp));
        pane.release();
        lp->hwndContent = ui::CreateWindowEx(0, app.lpui->szPlanet, nullptr, win32::WS_CHILD | win32::WS_VISIBLE, 0, 0, 198, 1, hwnd, nullptr, app.lpui->hInst, nullptr);
        return lp->hwndContent ? 0 : -1;
    }
    case win32::WM_SIZE:
    case wmRefitPlanetPane:
        RefitPlanetPane(app, hwnd);
        return 0;
    case win32::WM_HSCROLL:
    case win32::WM_VSCROLL:
        if (!lp) return 0;
        iAxis = message == win32::WM_VSCROLL ? win32::SB_VERT : win32::SB_HORZ;
        iCode = LOWORD(wParam); iPosition = iAxis == win32::SB_VERT ? lp->y : lp->x;
        ControlIO().pfnGetClientRect(hwnd, &rc); d = iAxis == win32::SB_VERT ? rc.bottom : rc.right;
        if (iCode == win32::SB_LINEUP) iPosition -= StarsMax(1, app.state.dyArial8 + 4);
        else if (iCode == win32::SB_LINEDOWN) iPosition += StarsMax(1, app.state.dyArial8 + 4);
        else if (iCode == win32::SB_PAGEUP) iPosition -= d;
        else if (iCode == win32::SB_PAGEDOWN) iPosition += d;
        else if (iCode == win32::SB_TOP) iPosition = 0;
        else if (iCode == win32::SB_BOTTOM) iPosition = iAxis == win32::SB_VERT ? lp->dyContent : lp->dxContent;
        else if (iCode == win32::SB_THUMBPOSITION || iCode == win32::SB_THUMBTRACK) iPosition = HIWORD(wParam);
        else return 0;
        if (iAxis == win32::SB_VERT) lp->y = iPosition; else lp->x = iPosition;
        RefitPlanetPane(app, hwnd);
        return 0;
    case win32::WM_MOUSEWHEEL:
    case win32::WM_MOUSEHWHEEL:
        if (!lp) return 0;
        wheel = CWheelNotches(lp->dWheel, static_cast<std::int16_t>(HIWORD(wParam)));
        lp->dWheel = wheel.dRemainder;
        c = wheel.cNotches;
        if (c == 0) return 0;
        ControlIO().pfnGetClientRect(hwnd, &rc);
        d = StarsMax(1, app.state.dyArial8 + 4);
        iAxis = message == win32::WM_MOUSEHWHEEL || (LOWORD(wParam) & win32::MK_SHIFT) ? win32::SB_HORZ : win32::SB_VERT;
        d = c * CWheelLines((((1) > ((iAxis == win32::SB_VERT ? rc.bottom : rc.right) / d)) ? (1) : ((iAxis == win32::SB_VERT ? rc.bottom : rc.right) / d))) * d;
        if (message == win32::WM_MOUSEHWHEEL) lp->x += d;
        else if (LOWORD(wParam) & win32::MK_SHIFT) lp->x -= d;
        else lp->y -= d;
        RefitPlanetPane(app, hwnd);
        return 0;
    case win32::WM_DESTROY: {
        std::unique_ptr<PLANETPANE> pane(lp);
        win32::SetWindowLongPtrA(hwnd, win32::GWLP_USERDATA, 0);
        return 0;
    }
    }
    return ui::DefWindowProc(hwnd, message, wParam, lParam);
}

HWND CreatePlanetPane(APPSESSION &app, HWND hwndParent) {
    HWND hwnd;
    PLANETPANE *lp;

    hwnd = ui::CreateWindowEx(0, "StarsPlanetPane", nullptr, win32::WS_CHILD | win32::WS_VISIBLE | win32::WS_HSCROLL | win32::WS_VSCROLL | win32::WS_CLIPCHILDREN,
                        -500, -500, 10, 10, hwndParent, nullptr, app.lpui->hInst, nullptr);
    lp = hwnd ? LpPlanetPane(hwnd) : nullptr;
    return lp ? lp->hwndContent : nullptr;
}

void MovePlanetPane(APPSESSION &app, int x, int y, int dx, int dy) {
    if (win32::IsWindow(app.lpui->hwndPlanet)) ui::MoveWindow(win32::GetParent(app.lpui->hwndPlanet), x, y, dx, dy, 1);
}

void QueuePlanetPaneLayout(APPSESSION &app) {
    HWND hwnd;
    PLANETPANE *lp;

    if (!win32::IsWindow(app.lpui->hwndPlanet)) return;
    hwnd = win32::GetParent(app.lpui->hwndPlanet); lp = LpPlanetPane(hwnd);
    // Painting can hold a DC on the old canvas. Defer size changes until that
    // DC has been released, and coalesce repeated tile draws into one refit.
    if (lp && !lp->fPending && !lp->fRefitting) {
        lp->fPending = win32::PostMessageA(hwnd, wmRefitPlanetPane, 0, 0);
    }
}

void ClosePlanetPane(APPSESSION &app) {
    HWND hwnd;

    if (!win32::IsWindow(app.lpui->hwndPlanet)) return;
    hwnd = win32::GetParent(app.lpui->hwndPlanet);
    // WM_QUIT can leave the frame alive. Destroy the owned pane while game
    // state and brushes still exist; final SDL cleanup does not call WNDPROCs.
    ControlIO().pfnDestroyWindow(hwnd);
    app.lpui->hwndPlanet = nullptr;
}
