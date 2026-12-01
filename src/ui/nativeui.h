#ifndef STARS_DECOMPILED_NATIVEUI_H
#define STARS_DECOMPILED_NATIVEUI_H

#include "windows.h"
#include "../platform/native.h"
// The Windows interface's native port helpers. See docs/NATIVE-PORT.md.

#ifndef STARS_MODULE_INTERFACE
#include <cstdint>
#endif
#include "windows.h"

// PointFrom16 widens a Stars point to a Win32 point.
inline POINT PointFrom16(POINT16 pt) {
    POINT out = {pt.x, pt.y};
    return out;
}

// PointTo16 narrows a Win32 point to a Stars point.
inline POINT16 PointTo16(POINT pt) {
    POINT16 out = {static_cast<std::int16_t>(pt.x), static_cast<std::int16_t>(pt.y)};
    return out;
}

struct POINT16CONVERSIONRESULT {
    bool fSuccess;
    POINT16 pt;
};

// GetCursorPos16 stores the cursor position in a Stars point.
inline POINT16CONVERSIONRESULT GetCursorPos16(BOOL (*pfnCursorPos)(LPPOINT) = win32::GetCursorPos) {
    // Callers still use the point when a backend cannot report its position.
    POINT pt = {0, 0};
    bool fSuccess = pfnCursorPos(&pt);
    return {fSuccess, PointTo16(pt)};
}

// ScreenToClient16 converts a Stars point from screen to client coordinates.
inline POINT16CONVERSIONRESULT ScreenToClient16(HWND hwnd, POINT16 pt16) {
    POINT pt = PointFrom16(pt16);
    bool fSuccess = win32::ScreenToClient(hwnd, &pt);
    return {fSuccess, PointTo16(pt)};
}

// ClientToScreen16 converts a Stars point from client to screen coordinates.
inline POINT16CONVERSIONRESULT ClientToScreen16(HWND hwnd, POINT16 pt16) {
    POINT pt = PointFrom16(pt16);
    bool fSuccess = win32::ClientToScreen(hwnd, &pt);
    return {fSuccess, PointTo16(pt)};
}

// GetTextExtent measures text like Win16 GetTextExtent, which Win32 dropped:
// the width in the low word and the height in the high word.
DWORD GetTextExtent(HDC hdc, LPCSTR str, int len);

// FrameWndProcDeferred is the frame window class's procedure; it wraps
// FrameWndProc (see nativeui.c).
LRESULT  FrameWndProcDeferred(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);

// FRouteMouseWheel sends wheel messages to the window under the cursor,
// CWheelNotches gathers wheel deltas into notches and CWheelLines gives the
// lines a notch scrolls (see nativeui.c).
std::int16_t FRouteMouseWheel(win32::MSG *pmsg);
struct WHEELNOTCHESRESULT {
    std::int16_t cNotches;
    std::int16_t dRemainder;
};
WHEELNOTCHESRESULT CWheelNotches(std::int16_t dAccumulated, std::int16_t dWheel);
std::int16_t CWheelLines(std::int16_t cPage);

#endif
