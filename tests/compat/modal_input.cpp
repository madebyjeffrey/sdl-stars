#include <SDL3/SDL.h>
#include <cstdio>
import stars.win32;

static int cOutsideClicks;
static LRESULT OwnerProc(HWND hwnd, UINT msg, WPARAM w, LPARAM l) {
    if (msg == win32::WM_LBUTTONUP) ++cOutsideClicks;
    return win32::DefWindowProcA(hwnd, msg, w, l);
}
static void Drain() {
    win32::MSG msg;
    while (win32::PeekMessageA(&msg, nullptr, 0, 0, win32::PM_REMOVE)) {
        win32::TranslateMessage(&msg);
        win32::DispatchMessageA(&msg);
    }
}
static void Click(HWND hwnd, float x, float y) {
    SDL_Event event{};
    event.type = SDL_EVENT_MOUSE_BUTTON_DOWN;
    event.button.windowID = hwnd->id;
    event.button.button = SDL_BUTTON_LEFT;
    event.button.down = true;
    event.button.x = x; event.button.y = y;
    CompatRouteEvent(&event); Drain();
    event.type = SDL_EVENT_MOUSE_BUTTON_UP;
    event.button.down = false;
    CompatRouteEvent(&event); Drain();
}
#define CHECK(f) do { if (!(f)) { std::fprintf(stderr, "line %d: %s\n", __LINE__, #f); return 1; } } while (0)
int main() {
    WNDCLASSA wc{};
    HWND hwndOwner, hwndDialog, hwndCombo, hwndPopup;
    int cy;
    wc.lpfnWndProc = OwnerProc; wc.lpszClassName = "ModalInputOwner";
    CHECK(win32::RegisterClassA(&wc));
    hwndOwner = win32::CreateWindowExA(0, wc.lpszClassName, "Owner", win32::WS_OVERLAPPEDWINDOW | win32::WS_VISIBLE,
        0, 0, 300, 200, nullptr, nullptr, nullptr, nullptr);
    CHECK(hwndOwner);
    hwndDialog = win32::CreateWindowExA(0, wc.lpszClassName, "Modal", win32::WS_POPUP | win32::WS_VISIBLE,
        20, 20, 240, 160, hwndOwner, nullptr, nullptr, nullptr);
    CHECK(hwndDialog);
    hwndCombo = win32::CreateWindowExA(0, "ComboBox", "", win32::WS_CHILD | win32::WS_VISIBLE | win32::CBS_DROPDOWNLIST,
        10, 10, 150, 100, hwndDialog, nullptr, nullptr, nullptr);
    CHECK(hwndCombo);
    CHECK(win32::SendMessageA(hwndCombo, win32::CB_ADDSTRING, 0, reinterpret_cast<LPARAM>("First")) == 0);
    CHECK(win32::SendMessageA(hwndCombo, win32::CB_ADDSTRING, 0, reinterpret_cast<LPARAM>("Second")) == 1);
    CHECK(win32::SendMessageA(hwndCombo, win32::CB_SETCURSEL, 0, 0) == 0);
    win32::SetFocus(hwndCombo); Drain();
    HwndCompatSetModalDialog(hwndDialog);
    win32::SendMessageA(hwndCombo, win32::CB_SHOWDROPDOWN, 1, 0);
    hwndPopup = hwndCombo->lpcombo->hwndPopup;
    CHECK(hwndPopup && win32::GetWindow(hwndPopup, win32::GW_OWNER) == hwndDialog);
    cy = static_cast<int>(win32::SendMessageA(hwndCombo, win32::CB_GETITEMHEIGHT, 0, 0));
    // Real SDL input names the popup's window, not the modal dialog's window.
    Click(hwndPopup, 8, static_cast<float>(1 + cy + cy / 2));
    CHECK(!win32::SendMessageA(hwndCombo, win32::CB_GETDROPPEDSTATE, 0, 0));
    CHECK(win32::SendMessageA(hwndCombo, win32::CB_GETCURSEL, 0, 0) == 1);
#ifdef __APPLE__
    Click(hwndOwner, 8, 8);
    CHECK(cOutsideClicks == 0);
#endif
    HwndCompatSetModalDialog(nullptr);
    Click(hwndOwner, 8, 8);
    CHECK(cOutsideClicks == 1);
    CHECK(win32::DestroyWindow(hwndDialog) && win32::DestroyWindow(hwndOwner));
    StarsCompatShutdown(); SDL_Quit();
    std::puts("Modal popup input selects a row while unrelated windows remain blocked");
    return 0;
}
