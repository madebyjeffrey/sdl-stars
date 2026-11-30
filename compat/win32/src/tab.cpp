#include <SDL3/SDL.h>
#include <algorithm>
#include <array>
#include <cerrno>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>
import stars.win32;
#include <limits>
#include <new>

struct COMPATTAB {
    std::vector<std::string> rgszTab;
    int iTab = -1;
    int CTabs() const noexcept { return static_cast<int>(rgszTab.size()); }
};

static BOOL FTabRect(HWND hwnd, int iTab, RECT *prc) {
    auto lptabKeep = hwnd->lptab;
    COMPATTAB *lp = lptabKeep.get();
    HDC hdc;
    SIZE size;
    RECT rc;
    int i, x = 2, dx;

    if (!lp || iTab < 0 || iTab >= lp->CTabs() || !win32::GetClientRect(hwnd, &rc)) return 0;
    hdc = win32::GetDC(hwnd);
    if (!hdc) return 0;
    COMPATCLEANUPSCOPE dcOwner([&] { win32::ReleaseDC(hwnd, hdc); });
    for (i = 0; i <= iTab; i++) {
        if (!win32::GetTextExtentPoint32A(hdc, lp->rgszTab[i].c_str(), static_cast<int>(lp->rgszTab[i].size()), &size)) return 0;
        dx = StarsMax(72, size.cx + 24);
        if (i == iTab) {
            win32::SetRect(prc, x, 2, StarsMin(rc.right, x + dx), rc.bottom - 1);
            return 1;
        }
        x += dx - 1;
    }
    return 0;
}

static void DrawTab(HWND hwnd, HDC hdc, int iTab) {
    auto lptabKeep = hwnd->lptab;
    COMPATTAB *lp = lptabKeep.get();
    RECT rc, rcText;
    HBRUSH hbr;
    BOOL fSelected;

    if (!lp || !FTabRect(hwnd, iTab, &rc)) return;
    fSelected = iTab == lp->iTab;
    CompatDrawClassicEdge(hdc, &rc, false, true);
    if (fSelected) {
        hbr = win32::CreateSolidBrush(win32::GetSysColor(win32::COLOR_BTNFACE));
        if (hbr) {
            COMPATCLEANUPSCOPE brushOwner([&] { win32::DeleteObject(hbr); });
            /* The active tab joins the page, so its lower border disappears. */
            win32::SetRect(&rcText, rc.left, rc.bottom - 1, rc.right, rc.bottom);
            win32::FillRect(hdc, &rcText, hbr);
        }
    }
    rcText = rc;
    win32::InflateRect(&rcText, -6, -2);
    win32::SetBkMode(hdc, win32::TRANSPARENT);
    win32::SetTextColor(hdc, win32::GetSysColor(win32::COLOR_BTNTEXT));
    win32::DrawTextA(hdc, lp->rgszTab[iTab].c_str(), -1, &rcText, win32::DT_CENTER | win32::DT_VCENTER | win32::DT_SINGLELINE);
}

static void SelectTab(HWND hwnd, int iTab, BOOL fNotify) {
    auto lptabKeep = hwnd->lptab;
    COMPATTAB *lp = lptabKeep.get();
    NMHDR nmhdr{};

    if (!lp || iTab < 0 || iTab >= lp->CTabs() || lp->iTab == iTab) return;
    lp->iTab = iTab;
    win32::InvalidateRect(hwnd, nullptr, 1);
    if (!fNotify || !hwnd->hwndParent) return;
    nmhdr.hwndFrom = hwnd;
    nmhdr.idFrom = static_cast<UINT_PTR>(hwnd->idChild);
    nmhdr.code = win32::TCN_SELCHANGE;
    win32::SendMessageA(hwnd->hwndParent, win32::WM_NOTIFY, nmhdr.idFrom, reinterpret_cast<LPARAM>(&nmhdr));
}

LRESULT CompatTabProc(HWND hwnd, UINT msg, WPARAM w, LPARAM l) {
    HWND lpwin = LpCompatWindow(hwnd);
    COMPATTAB *lp;
    const TCITEMA *lpitem;
    RECT rc;
    PAINTSTRUCT ps;
    HDC hdc;
    HBRUSH hbr;
    POINT pt = {static_cast<std::int16_t>(LOWORD(l)), static_cast<std::int16_t>(HIWORD(l))};
    int i, iTab;

    if (!lpwin) return 0;
    auto lptabKeep = lpwin->lptab;
    lp = lptabKeep.get();
    if (msg == win32::WM_NCCREATE) {
        try { lpwin->lptab = std::make_shared<COMPATTAB>(); }
        catch (const std::bad_alloc &) { return 0; }
        // Control kind 3 now belongs to edit controls and their input routing.
        lpwin->iControl = 8;
        return 1;
    }
    if (!lp) return win32::DefWindowProcA(hwnd, msg, w, l);
    switch (msg) {
    case win32::WM_CREATE:
        return 0;
    case win32::WM_GETDLGCODE:
        return win32::DLGC_WANTARROWS | win32::DLGC_WANTCHARS;
    case win32::TCM_GETCURSEL:
        return lp->iTab;
    case win32::TCM_GETITEMCOUNT:
        return lp->CTabs();
    case win32::TCM_DELETEITEM:
        if (w >= static_cast<WPARAM>(lp->CTabs())) return 0;
        lp->rgszTab.erase(lp->rgszTab.begin() + static_cast<int>(w));
        if (lp->iTab > static_cast<int>(w)) --lp->iTab;
        else if (lp->iTab >= lp->CTabs()) lp->iTab = lp->CTabs() - 1;
        win32::InvalidateRect(hwnd, nullptr, 1);
        return 1;
    case win32::TCM_SETCURSEL:
        iTab = lp->iTab;
        if (static_cast<int>(w) >= 0 && static_cast<int>(w) < lp->CTabs()) {
            lp->iTab = static_cast<int>(w);
            win32::InvalidateRect(hwnd, nullptr, 1);
        }
        return iTab;
    case win32::TCM_INSERTITEMA:
        lpitem = reinterpret_cast<const TCITEMA *>(l);
        if (!lpitem || !(lpitem->mask & win32::TCIF_TEXT) || !lpitem->pszText ||
            lp->CTabs() == std::numeric_limits<int>::max()) return -1;
        iTab = StarsMax(0, StarsMin(static_cast<int>(w), lp->CTabs()));
        try { lp->rgszTab.emplace(lp->rgszTab.begin() + iTab, lpitem->pszText); }
        catch (const std::bad_alloc &) { return -1; }
        if (lp->iTab < 0) lp->iTab = 0;
        win32::InvalidateRect(hwnd, nullptr, 1);
        return iTab;
    case win32::TCM_DELETEALLITEMS:
        lp->rgszTab.clear();
        lp->iTab = -1;
        win32::InvalidateRect(hwnd, nullptr, 1);
        return 1;
    case win32::WM_LBUTTONDOWN:
        win32::SetFocus(hwnd);
        iTab = -1;
        for (i = 0; i < lp->CTabs(); i++) {
            if (FTabRect(hwnd, i, &rc) && win32::PtInRect(&rc, pt)) {
                iTab = i;
                break;
            }
        }
        SelectTab(hwnd, iTab, 1);
        return 0;
    case win32::WM_KEYDOWN:
        if (w == win32::VK_LEFT && lp->iTab > 0) SelectTab(hwnd, lp->iTab - 1, 1);
        else if (w == win32::VK_RIGHT && lp->iTab + 1 < lp->CTabs()) SelectTab(hwnd, lp->iTab + 1, 1);
        return 0;
    case win32::WM_ERASEBKGND:
        return 1;
    case win32::WM_PAINT: {
        hdc = win32::BeginPaint(hwnd, &ps);
        if (!hdc) return 0;
        COMPATCLEANUPSCOPE paintOwner([&] { win32::EndPaint(hwnd, &ps); });
        win32::GetClientRect(hwnd, &rc);
        hbr = win32::CreateSolidBrush(win32::GetSysColor(win32::COLOR_BTNFACE));
        if (hbr) {
            COMPATCLEANUPSCOPE brushOwner([&] { win32::DeleteObject(hbr); });
            win32::FillRect(hdc, &rc, hbr);
        }
        for (i = 0; i < lp->CTabs(); i++) DrawTab(hwnd, hdc, i);
        return 0;
    }
    case win32::WM_SIZE:
        win32::InvalidateRect(hwnd, nullptr, 1);
        return 0;
    case win32::WM_DESTROY:
        lp->rgszTab.clear();
        return 0;
    case win32::WM_NCDESTROY:
        lpwin->lptab.reset();
        return 0;
    default:
        return win32::DefWindowProcA(hwnd, msg, w, l);
    }
}
