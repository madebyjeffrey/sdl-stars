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
#include <vector>
import stars.ui;
import stars.core;

void SelectOursAtObject(APPSESSION &app, POINT16 *ppt) {
    std::int16_t id;
    POINT16 pt;
    std::int16_t ish;
    std::int16_t i;
    FLEET  *lpfl;
    SCAN    scan;

    if (ppt->x == -1) {
        if (ppt->y & 0x8000) {
            PresentationIO().pfnSelectFleet(app, 0, ppt->y & 0x7fff);
            return;
        }
        pt = app.state.rgptPlan[ppt->y];
    } else {
        pt = *ppt;
    }
    id = idflNone;
    for (ish = 0; ish < app.state.cFleet; ish++) {
        lpfl = app.state.rglpfl[ish];
        if (!app.state.rglpfl[ish])
            break;
        if (pt.x == lpfl->pt.x && pt.y == lpfl->pt.y) {
            if (lpfl->iPlayer == app.state.idPlayer) {
                PresentationIO().pfnSelectFleet(app, 0, lpfl->id);
                return;
            }
            if (id == idflNone) {
                id = lpfl->id;
            }
        }
    }
    for (i = 0; i < app.state.game.cPlanMax; i++) {
        if (app.state.rgptPlan[i].x == pt.x && app.state.rgptPlan[i].y == pt.y) {
            PresentationIO().pfnSelectPlanet(app, 0, i);
            return;
        }
    }
    scan.iwp = iwpNone;
    if (FFindNearestObject(app, pt, grobjThing, &scan) && scan.grobj == grobjThing && scan.ith != ithNone && app.state.lpThings[scan.ith].ith() == ithMineralPacket &&
        app.state.lpThings[scan.ith].thp().iWarp() == 0) {
        ChangeScanSel(app, &scan, 1);
        FEnsurePointOnScreen(app, scan.pt, 1);
        ControlIO().pfnUpdateWindow(app.lpui->hwndScanner);
        ControlIO().pfnSendMessage(app.lpui->hwndScanner, win32::WM_CHAR, 'v', 0);
    } else if (id != idflNone) {
        PresentationIO().pfnSelectFleet(app, 0, id);
    }
    return;
}

void DrawABunchOfStars(APPSESSION &app, HDC hdc, RECT *prc) {
    std::int32_t lPixTot;
    std::int16_t iMax;
    std::int16_t dy;
    std::int16_t i;
    std::int16_t iClr;
    std::int16_t dx;
    RECT    rcOut;
    RECT    rc;

    rc = *prc;
    PushRandom(app, 17, 11);
    win32::InflateRect(&rc, -3, -3);
    dx = rc.right - rc.left;
    dy = rc.bottom - rc.top;
    lPixTot = static_cast<std::uint32_t>((dx * static_cast<std::int16_t>((rc.bottom - rc.top))));
    for (iClr = 0; iClr < 5; iClr++) {
        iMax = LOWORD(static_cast<std::int32_t>((lPixTot / rgDSDivCnt[iClr])));
        for (i = 0; i < iMax; i++) {
            rcOut.left = RandomIO().pfnRandom(app, dx) + rc.left;
            rcOut.top = RandomIO().pfnRandom(app, dy) + rc.top;
            rcOut.right = rcOut.left + 1;
            rcOut.bottom = rcOut.top + 1;
            win32::SetBkColor(hdc, rgcrDrawStars[iClr]);
            win32::ExtTextOutA(hdc, 0, 0, win32::ETO_OPAQUE, &rcOut, nullptr, 0, nullptr);
        }
    }
    for (iClr = 0; iClr < 4; iClr++) {
        iMax = LOWORD(static_cast<std::int32_t>((lPixTot / rgDSDivCnt2[iClr]))) + 1;
        for (i = 0; i < iMax; i++) {
            rcOut.left = RandomIO().pfnRandom(app, dx) + rc.left;
            rcOut.top = RandomIO().pfnRandom(app, dy) + rc.top;
            rcOut.right = rcOut.left + 3;
            rcOut.bottom = rcOut.top + 3;
            win32::SetBkColor(hdc, rgcrDrawStars2b[iClr]);
            win32::ExtTextOutA(hdc, 0, 0, win32::ETO_OPAQUE, &rcOut, nullptr, 0, nullptr);
            win32::SetBkColor(hdc, rgcrDrawStars2a[iClr]);
            win32::InflateRect(&rcOut, -1, 0);
            win32::ExtTextOutA(hdc, 0, 0, win32::ETO_OPAQUE, &rcOut, nullptr, 0, nullptr);
            win32::InflateRect(&rcOut, 1, -1);
            win32::ExtTextOutA(hdc, 0, 0, win32::ETO_OPAQUE, &rcOut, nullptr, 0, nullptr);
        }
    }
    PopRandom(app);
    return;
}
