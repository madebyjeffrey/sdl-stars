#include <SDL3/SDL.h>
#include <array>
#include <cerrno>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>
/* Accelerator handles own copied entries; module-loaded tables are cached. */
import stars.win32;
#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <limits>

struct win32::HACCEL__ {
    BOOL fAlive;
    int c;
    ACCEL *rg;
    HRSRC hrsrc;
    HACCEL hnext;
};
static HACCEL haccels;
static HACCEL LpAccel(HACCEL haccel) {
    HACCEL lp;
    if (!SDL_IsMainThread()) return nullptr;
    for (lp = haccels; lp; lp = lp->hnext)
        if (lp == haccel) return lp->fAlive ? lp : nullptr;
    return nullptr;
}
HACCEL win32::CreateAcceleratorTableA(LPACCEL rgaccel, int c) {
    HACCEL lp;
    if (!SDL_IsMainThread() || !rgaccel || c <= 0 || static_cast<std::size_t>(c) > std::numeric_limits<std::size_t>::max() / sizeof(ACCEL)) return nullptr;
    lp = static_cast<HACCEL>((std::calloc(1, sizeof(*lp))));
    NATIVEOWNER<win32::HACCEL__, std::free> lpOwner(lp);
    if (!lp) return nullptr;
    lp->rg = static_cast<ACCEL *>((std::malloc(static_cast<std::size_t>(c) * sizeof(ACCEL))));
    NATIVEARRAYOWNER<ACCEL, std::free> rgOwner(lp->rg);
    if (!lp->rg) return nullptr;
    std::copy_n(rgaccel, c, lp->rg);
    lp->c = c; lp->fAlive = 1; lp->hnext = haccels; haccels = lpOwner.release();
    rgOwner.release();
    return lp;
}
int win32::CopyAcceleratorTableA(HACCEL haccel, LPACCEL rgaccel, int c) {
    HACCEL lp = LpAccel(haccel);
    int i;
    if (!lp) return 0;
    if (!rgaccel) return lp->c;
    if (c <= 0) return 0;
    c = StarsMin(c, lp->c);
    for (i = 0; i < c; i++) { rgaccel[i] = lp->rg[i]; rgaccel[i].fVirt &= ~0x80; }
    return c;
}
BOOL win32::DestroyAcceleratorTable(HACCEL haccel) {
    HACCEL lp = LpAccel(haccel);
    if (!lp) return 0;
    if (lp->hrsrc) return 1; // Module-loaded tables live until module shutdown.
    lp->fAlive = 0; std::free(lp->rg); lp->rg = nullptr;
    return 1;
}
HACCEL win32::LoadAcceleratorsA(HINSTANCE hInstance, LPCSTR pszName) {
    HRSRC hrsrc = win32::FindResourceA(hInstance, pszName, win32::RT_ACCELERATOR);
    const BYTE *rgb = static_cast<const BYTE *>((win32::LockResource(win32::LoadResource(hInstance, hrsrc))));
    DWORD cb = win32::SizeofResource(hInstance, hrsrc);
    ACCEL *rg;
    HACCEL lp;
    int i, c;
    WORD flags;
    if (!rgb || cb == 0 || cb % 8 || cb / 8 > std::numeric_limits<int>::max()) return nullptr;
    for (lp = haccels; lp; lp = lp->hnext) if (lp->hrsrc == hrsrc) return lp;
    c = static_cast<int>((cb / 8));
    rg = static_cast<ACCEL *>((std::calloc(static_cast<std::size_t>(c), sizeof(*rg))));
    NATIVEARRAYOWNER<ACCEL, std::free> rgOwner(rg);
    if (!rg) return nullptr;
    for (i = 0; i < c; i++) {
        flags = static_cast<WORD>((rgb[i * 8] | (rgb[i * 8 + 1] << 8)));
        if ((flags & ~0x9f) || ((flags & 0x80) != (i == c - 1 ? 0x80 : 0))) return nullptr;
        rg[i].fVirt = static_cast<BYTE>((flags & ~0x80));
        rg[i].key = static_cast<WORD>((rgb[i * 8 + 2] | (rgb[i * 8 + 3] << 8)));
        rg[i].cmd = static_cast<WORD>((rgb[i * 8 + 4] | (rgb[i * 8 + 5] << 8)));
    }
    lp = win32::CreateAcceleratorTableA(rg, c);
    if (lp) lp->hrsrc = hrsrc;
    return lp;
}
int win32::TranslateAcceleratorA(HWND hwnd, HACCEL haccel, LPMSG lpmsg) {
    HACCEL lp = LpAccel(haccel);
    ACCEL accel;
    BYTE mod = 0;
    int i, menu;
    BOOL fVirtual, fChar;
    if (!LpCompatWindow(hwnd) || !lp || !lpmsg) return 0;
    fVirtual = lpmsg->message == win32::WM_KEYDOWN || lpmsg->message == win32::WM_SYSKEYDOWN;
    fChar = lpmsg->message == win32::WM_CHAR || lpmsg->message == win32::WM_SYSCHAR;
    if (!fVirtual && !fChar) return 0;
#ifdef __APPLE__
    /* Command aliases Control for letter commands, without changing the
       keyboard snapshot used by text navigation and game input. */
    if ((win32::GetKeyState(win32::VK_LWIN) | win32::GetKeyState(win32::VK_RWIN)) & 0x8000) {
        if (!fVirtual || lpmsg->wParam < 'A' || lpmsg->wParam > 'Z' || (win32::GetKeyState(win32::VK_CONTROL) & 0x8000)) return 0;
        mod |= win32::FCONTROL;
    }
#endif
    if (win32::GetKeyState(win32::VK_SHIFT) & 0x8000) mod |= win32::FSHIFT;
    if (win32::GetKeyState(win32::VK_CONTROL) & 0x8000) mod |= win32::FCONTROL;
    if (win32::GetKeyState(win32::VK_MENU) & 0x8000) mod |= win32::FALT;
    for (i = 0; i < lp->c; i++) {
        accel = lp->rg[i];
        if (accel.key != lpmsg->wParam || !!(accel.fVirt & win32::FVIRTKEY) != fVirtual) continue;
        if ((accel.fVirt & (win32::FSHIFT | win32::FCONTROL | win32::FALT)) != mod) continue;
        if (!win32::IsWindowEnabled(hwnd) || win32::GetCapture()) return 1;
        menu = ICompatAccelMenu(hwnd, accel.cmd, 1);
        if (menu != 2 && !(menu != 0 && win32::IsIconic(hwnd)) && win32::IsWindow(hwnd) && win32::IsWindowEnabled(hwnd) && !win32::GetCapture())
            win32::SendMessageA(hwnd, win32::WM_COMMAND, win32::MAKEWPARAM(accel.cmd, 1), 0);
        return 1;
    }
    return 0;
}
void CompatShutdownAccelerators(void) {
    HACCEL lp, next;
    for (lp = haccels; lp; lp = next) { next = lp->hnext; std::free(lp->rg); std::free(lp); }
    haccels = nullptr;
}
