#include <SDL3/SDL.h>
#include <array>
#include <cerrno>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <limits>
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
#include <algorithm>
#include <cstdio>

#define CHECK(f) do { if (!(f)) { std::fprintf(stderr, "line %d: %s\n", __LINE__, #f); return 1; } } while (0)

static int cNotify;
static bool fBadNotify, fDestroyOnNotify;
static HWND hwndTab;

static LRESULT OwnerProc(HWND hwnd, UINT msg, WPARAM w, LPARAM l) {
    if (msg == win32::WM_NOTIFY) {
        const NMHDR *lpnmhdr = reinterpret_cast<const NMHDR *>(l);
        fBadNotify |= !lpnmhdr || lpnmhdr->hwndFrom != hwndTab ||
            lpnmhdr->idFrom != 42 || w != 42 || lpnmhdr->code != win32::TCN_SELCHANGE;
        cNotify++;
        if (fDestroyOnNotify) win32::DestroyWindow(hwndTab);
        return 0;
    }
    return win32::DefWindowProcA(hwnd, msg, w, l);
}

int main() {
    WNDCLASSA wc{};
    HWND hwndOwner;
    TCITEMA item{};
    char szText[64] = "A";
    char szSecond[] = "B";
    char szUnicode[] = "Caf\xc3\xa9";
    std::weak_ptr<COMPATTAB> lptabWeak;
    HDC hdc;
    int i;

    wc.hInstance = win32::GetModuleHandleA(nullptr);
    wc.lpfnWndProc = OwnerProc;
    wc.lpszClassName = "TabOwnerTest";
    CHECK(win32::RegisterClassA(&wc));
    hwndOwner = win32::CreateWindowExA(0, wc.lpszClassName, "Tabs", win32::WS_OVERLAPPEDWINDOW | win32::WS_VISIBLE,
                                     0, 0, 400, 200, nullptr, nullptr, wc.hInstance, nullptr);
    CHECK(hwndOwner);
    wc.lpfnWndProc = CompatTabProc;
    wc.lpszClassName = "TabControlTest";
    CHECK(win32::RegisterClassA(&wc));
    hwndTab = win32::CreateWindowExA(0, wc.lpszClassName, "", win32::WS_CHILD | win32::WS_VISIBLE,
                                   0, 0, 300, 30, hwndOwner, reinterpret_cast<HMENU>(42), wc.hInstance, nullptr);
    CHECK(hwndTab && hwndTab->lptab && hwndTab->iControl != 3);
    CHECK(win32::SendMessageA(hwndTab, win32::TCM_GETCURSEL, 0, 0) == -1);
    CHECK(win32::SendMessageA(hwndTab, win32::WM_GETDLGCODE, 0, 0) == (win32::DLGC_WANTARROWS | win32::DLGC_WANTCHARS));
    CHECK(win32::SendMessageA(hwndTab, win32::TCM_INSERTITEMA, 0, 0) == -1);
    CHECK(win32::SendMessageA(hwndTab, win32::TCM_INSERTITEMA, 0, reinterpret_cast<LPARAM>(&item)) == -1);
    item.mask = win32::TCIF_TEXT;
    CHECK(win32::SendMessageA(hwndTab, win32::TCM_INSERTITEMA, 0, reinterpret_cast<LPARAM>(&item)) == -1);
    item.pszText = szText;
    CHECK(win32::SendMessageA(hwndTab, win32::TCM_INSERTITEMA, 99, reinterpret_cast<LPARAM>(&item)) == 0);
    CHECK(win32::SendMessageA(hwndTab, win32::TCM_GETCURSEL, 0, 0) == 0);
    item.pszText = szSecond;
    CHECK(win32::SendMessageA(hwndTab, win32::TCM_INSERTITEMA, 99, reinterpret_cast<LPARAM>(&item)) == 1);
    std::fill_n(szText, 63, 'W'); // The control must retain its own copy of "A".
    szText[63] = 0;
    CHECK(win32::SendMessageA(hwndTab, win32::TCM_SETCURSEL, 1, 0) == 0 && cNotify == 0);
    CHECK(win32::SendMessageA(hwndTab, win32::TCM_SETCURSEL, 99, 0) == 1);
    CHECK(win32::SendMessageA(hwndTab, win32::TCM_SETCURSEL, static_cast<WPARAM>(-1), 0) == 1);
    CHECK(win32::SendMessageA(hwndTab, win32::TCM_GETCURSEL, 0, 0) == 1);
    win32::SendMessageA(hwndTab, win32::WM_KEYDOWN, win32::VK_LEFT, 0);
    CHECK(cNotify == 1 && win32::SendMessageA(hwndTab, win32::TCM_GETCURSEL, 0, 0) == 0);
    win32::SendMessageA(hwndTab, win32::WM_KEYDOWN, win32::VK_LEFT, 0);
    CHECK(cNotify == 1);
    win32::SendMessageA(hwndTab, win32::WM_LBUTTONDOWN, 0, win32::MAKELPARAM(80, 10));
    CHECK(cNotify == 2 && win32::SendMessageA(hwndTab, win32::TCM_GETCURSEL, 0, 0) == 1);
    win32::SendMessageA(hwndTab, win32::WM_LBUTTONDOWN, 0, win32::MAKELPARAM(80, 10));
    win32::SendMessageA(hwndTab, win32::WM_LBUTTONDOWN, 0, win32::MAKELPARAM(-2, -2));
    win32::SendMessageA(hwndTab, win32::WM_KEYDOWN, win32::VK_RIGHT, 0);
    CHECK(cNotify == 2 && !fBadNotify);
    CHECK(win32::UpdateWindow(hwndTab));
    hdc = win32::GetDC(hwndTab);
    CHECK(hdc && win32::GetPixel(hdc, 200, 10) == win32::GetSysColor(win32::COLOR_BTNFACE));
    CHECK(win32::ReleaseDC(hwndTab, hdc));

    item.pszText = szUnicode;
    CHECK(win32::SendMessageA(hwndTab, win32::TCM_INSERTITEMA, static_cast<WPARAM>(-1), reinterpret_cast<LPARAM>(&item)) == 0);
    // Preserve the old index-based selection when inserting before it.
    CHECK(win32::SendMessageA(hwndTab, win32::TCM_GETCURSEL, 0, 0) == 1 && cNotify == 2);
    for (i = 3; i < 20; i++)
        CHECK(win32::SendMessageA(hwndTab, win32::TCM_INSERTITEMA, i, reinterpret_cast<LPARAM>(&item)) == i);
    CHECK(win32::UpdateWindow(hwndTab));
    CHECK(win32::SendMessageA(hwndTab, win32::TCM_DELETEALLITEMS, 0, 0) == 1);
    CHECK(win32::SendMessageA(hwndTab, win32::TCM_GETCURSEL, 0, 0) == -1 && cNotify == 2);
    CHECK(win32::SendMessageA(hwndTab, win32::TCM_DELETEALLITEMS, 0, 0) == 1);
    for (i = 0; i < 2; i++)
        CHECK(win32::SendMessageA(hwndTab, win32::TCM_INSERTITEMA, i, reinterpret_cast<LPARAM>(&item)) == i);
    lptabWeak = hwndTab->lptab;
    fDestroyOnNotify = true;
    win32::SendMessageA(hwndTab, win32::WM_KEYDOWN, win32::VK_RIGHT, 0);
    CHECK(cNotify == 3 && !fBadNotify && !win32::IsWindow(hwndTab) && lptabWeak.expired());
    CHECK(win32::DestroyWindow(hwndOwner));
    std::puts("Tab insertion, text ownership, selection, notification, painting and reentrant teardown passed");
    return 0;
}
