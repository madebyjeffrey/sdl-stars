#include <SDL3/SDL.h>
#include <array>
#include <cerrno>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>
/* UTF-8 edit controls retain byte offsets at the game-to-UI boundary. */
import stars.win32;
#include <algorithm>
#include <limits>
#include <cstdlib>
#include <cstring>

enum { editUndoSeparate, editUndoTyping, editUndoBackspace, editUndoDelete, editUndoReplace };

static void NotifyEdit(HWND hwnd, UINT code) {
    HWND lp = LpCompatWindow(hwnd);
    if (lp && lp->hwndParent) win32::SendMessageA(lp->hwndParent, win32::WM_COMMAND, win32::MAKEWPARAM(lp->idChild, code), reinterpret_cast<LPARAM>(hwnd));
}

static void SyncEditScroll(HWND hwnd, bool fRedraw = true);

void CompatEditComposition(HWND hwnd, const char *pszUtf, int ich, int cch) {
    char *psz;
    std::string_view szComposition;
    static_cast<void>(ich); static_cast<void>(cch);
    if (!win32::IsWindow(hwnd) || hwnd->iControl != 3 || (hwnd->dwStyle & win32::ES_READONLY)) return;
    if (!pszUtf) pszUtf = "";
    szComposition = pszUtf;
    if (!FUtf8Valid(szComposition) || !(psz = SDL_strdup(pszUtf))) return;
    SDL_free(hwnd->pszEditComposition); hwnd->pszEditComposition = psz;
    hwnd->cchEditComposition = szComposition.size();
    hwnd->ichComposition = hwnd->cchComposition = 0;
    win32::InvalidateRect(hwnd, nullptr, 1);
}

static UINT CchEdit(HWND hwnd) { return static_cast<UINT>(hwnd->cchTitle); }

static UINT IchEditBoundary(HWND hwnd, UINT ich) {
    UINT i = 0, next, cch = CchEdit(hwnd);
    std::optional<UTF8CHAR> uch;
    ich = StarsMin(ich, cch);
    while (i < ich) {
        uch = DecodeUtf8Char(std::string_view{hwnd->pszTitle + i, cch - i});
        next = i + (uch ? static_cast<UINT>(uch->cch) : 1);
        if (next > ich) break;
        i = next;
    }
    return i;
}

static UINT IchEditNext(HWND hwnd, UINT ich) {
    UINT cch = CchEdit(hwnd);
    std::optional<UTF8CHAR> uch;
    if (ich >= cch) return cch;
    uch = DecodeUtf8Char(std::string_view{hwnd->pszTitle + ich, cch - ich});
    return ich + (uch ? static_cast<UINT>(uch->cch) : 1);
}

static UINT IchEditPrev(HWND hwnd, UINT ich) {
    return ich == 0 ? 0 : IchEditBoundary(hwnd, ich - 1);
}

static void SelectEdit(HWND hwnd, UINT ichAnchor, UINT ichCaret) {
    UINT cch = CchEdit(hwnd);
    hwnd->ichAnchor = IchEditBoundary(hwnd, StarsMin(ichAnchor, cch));
    hwnd->ichCaret = IchEditBoundary(hwnd, StarsMin(ichCaret, cch));
    hwnd->fEditTyping = 0;
    hwnd->iEditUndoAction = editUndoSeparate;
    hwnd->fEditManualScroll = 0;
    win32::InvalidateRect(hwnd, nullptr, 1);
}

static void ChangedEdit(HWND hwnd, BOOL fNotify) {
    if (fNotify) hwnd->fEditInputRejected = 0;
    SyncEditScroll(hwnd);
    if (!win32::IsWindow(hwnd)) return;
    win32::InvalidateRect(hwnd, nullptr, 1);
    if (fNotify) {
        NotifyEdit(hwnd, win32::EN_UPDATE);
        if (win32::IsWindow(hwnd)) NotifyEdit(hwnd, win32::EN_CHANGE);
    }
}

static void EmptyEditUndo(HWND hwnd) {
    SDL_free(hwnd->pszEditUndo);
    hwnd->pszEditUndo = nullptr;
    hwnd->cchEditUndo = 0;
    hwnd->fEditTyping = 0; hwnd->iEditUndoAction = editUndoSeparate;
}

static BYTE ChEditCase(BYTE ch, BOOL fUpper) {
    if (fUpper && ch >= 'a' && ch <= 'z') return ch - 32;
    if (!fUpper && ch >= 'A' && ch <= 'Z') return ch + 32;
    return ch;
}

static void NormalizeEditCase(HWND hwnd) {
    char *pch;
    if (!(hwnd->dwStyle & (win32::ES_UPPERCASE | win32::ES_LOWERCASE))) return;
    for (pch = hwnd->pszTitle; *pch; pch++)
        *pch = static_cast<char>(ChEditCase(static_cast<BYTE>(*pch), (hwnd->dwStyle & win32::ES_UPPERCASE) != 0));
}

static void ReplaceEdit(HWND hwnd, LPCSTR psz, BOOL fUser, BOOL fUndo, UINT iUndoAction) {
    UINT ichFirst = StarsMin(hwnd->ichAnchor, hwnd->ichCaret), ichLast = StarsMax(hwnd->ichAnchor, hwnd->ichCaret);
    std::size_t cchOld = CchEdit(hwnd), cch = std::string_view{psz}.size(), cchBase = cchOld - (ichLast - ichFirst), i;
    char *pszNew, *pszUndo = nullptr;
    NATIVEOWNER<char, SDL_free> newOwner, undoOwner;
    BOOL fLimit, fGroup;
    fGroup = iUndoAction != editUndoSeparate && hwnd->pszEditUndo &&
             iUndoAction == hwnd->iEditUndoAction &&
             (iUndoAction == editUndoBackspace ? ichLast == hwnd->ichTypingEnd : ichFirst == hwnd->ichTypingEnd);
    /* Adjacent removals share an undo range even when Delete and Backspace
       alternate. Cursor/selection changes still terminate the group. */
    if (hwnd->pszEditUndo && hwnd->cchUndoAfter == 0 &&
        (iUndoAction == editUndoBackspace || iUndoAction == editUndoDelete) &&
        (hwnd->iEditUndoAction == editUndoBackspace || hwnd->iEditUndoAction == editUndoDelete) &&
        (ichFirst == hwnd->ichUndoPosition || ichLast == hwnd->ichUndoPosition)) fGroup = 1;
    if (hwnd->pszEditUndo && iUndoAction == editUndoTyping && hwnd->iEditUndoAction == editUndoReplace &&
        ichFirst == ichLast && ichFirst == hwnd->ichTypingEnd) fGroup = 1;
    if (!FUtf8Valid(psz)) {
        hwnd->fEditInputRejected = 1;
        return;
    }
    if (fUser && (hwnd->dwStyle & win32::ES_READONLY)) return;
    fLimit = cch > (hwnd->cchLimit > cchBase ? hwnd->cchLimit - cchBase : 0);
    if (fLimit && fUser && (hwnd->dwStyle & win32::ES_PASSWORD)) {
        hwnd->fEditInputRejected = 1;
        hwnd->fModified = 1;
        NotifyEdit(hwnd, win32::EN_MAXTEXT);
        return;
    }
    if (fLimit) cch = hwnd->cchLimit > cchBase ? hwnd->cchLimit - cchBase : 0;
    cch = CchUtf8Prefix(psz, cch);
    if (fLimit && cch == 0 && ichFirst == ichLast) {
        // The SDK still notifies at the limit, but no text entered the undo buffer.
        hwnd->fModified = 1; NotifyEdit(hwnd, win32::EN_MAXTEXT);
        if (win32::IsWindow(hwnd)) ChangedEdit(hwnd, 1);
        return;
    }
    if (cchBase > std::numeric_limits<int>::max() || cch > std::numeric_limits<int>::max() - cchBase) return;
    pszNew = static_cast<char *>((SDL_malloc(cchBase + cch + 1)));
    newOwner.reset(pszNew);
    if (!pszNew) { NotifyEdit(hwnd, win32::EN_ERRSPACE); return; }
    if (fUndo && !fGroup && !(pszUndo = SDL_strdup(hwnd->pszTitle))) {
        newOwner.reset(); NotifyEdit(hwnd, win32::EN_ERRSPACE); return;
    }
    undoOwner.reset(pszUndo);
    std::copy_n(hwnd->pszTitle, ichFirst, pszNew);
    std::copy_n(psz, cch, pszNew + ichFirst);
    std::copy_n(hwnd->pszTitle + ichLast, cchOld - ichLast + 1, pszNew + ichFirst + cch);
    for (i = ichFirst; i < ichFirst + cch; i++) {
        if (hwnd->dwStyle & win32::ES_UPPERCASE) pszNew[i] = static_cast<char>(ChEditCase(static_cast<BYTE>(pszNew[i]), 1));
        else if (hwnd->dwStyle & win32::ES_LOWERCASE) pszNew[i] = static_cast<char>(ChEditCase(static_cast<BYTE>(pszNew[i]), 0));
    }
    if (!fGroup) {
        EmptyEditUndo(hwnd); hwnd->pszEditUndo = undoOwner.release(); hwnd->cchEditUndo = cchOld;
        hwnd->ichUndoPosition = ichFirst;
        hwnd->cchUndoBefore = ichLast - ichFirst; hwnd->cchUndoAfter = static_cast<UINT>(cch);
    } else {
        if (iUndoAction == editUndoBackspace) hwnd->ichUndoPosition = ichFirst;
        hwnd->cchUndoBefore += ichLast - ichFirst; hwnd->cchUndoAfter += static_cast<UINT>(cch);
    }
    hwnd->fEditTyping = iUndoAction == editUndoTyping;
    hwnd->iEditUndoAction = iUndoAction;
    hwnd->ichTypingEnd = ichFirst + static_cast<UINT>(cch);
    hwnd->fEditManualScroll = 0;
    SDL_free(hwnd->pszTitle); hwnd->pszTitle = newOwner.release(); hwnd->cchTitle = cchBase + cch;
    hwnd->ichAnchor = hwnd->ichCaret = ichFirst + static_cast<UINT>(cch);
    hwnd->fModified = 1;
    if (fLimit) NotifyEdit(hwnd, win32::EN_MAXTEXT);
    if (win32::IsWindow(hwnd)) ChangedEdit(hwnd, 1);
}

static bool UndoEdit(HWND hwnd) {
    char *psz;
    UINT ichFirst, ichLast, cchBefore;
    hwnd->fEditTyping = 0;
    hwnd->iEditUndoAction = editUndoSeparate;
    if (hwnd->dwStyle & win32::ES_READONLY) return !(hwnd->dwStyle & win32::ES_MULTILINE);
    if (!hwnd->pszEditUndo) {
        // Clearing history retains its position; an empty undo still notifies.
        SelectEdit(hwnd, hwnd->ichUndoPosition, hwnd->ichUndoPosition);
        ChangedEdit(hwnd, 0);
        if (win32::IsWindow(hwnd)) NotifyEdit(hwnd, win32::EN_CHANGE);
        return 1;
    }
    psz = hwnd->pszTitle; hwnd->pszTitle = hwnd->pszEditUndo; hwnd->pszEditUndo = psz;
    std::swap(hwnd->cchTitle, hwnd->cchEditUndo);
    ichFirst = hwnd->ichUndoPosition; ichLast = ichFirst + hwnd->cchUndoBefore;
    cchBefore = hwnd->cchUndoBefore; hwnd->cchUndoBefore = hwnd->cchUndoAfter; hwnd->cchUndoAfter = cchBefore;
    hwnd->fModified = 1;
    SelectEdit(hwnd, ichLast, ichLast);
    ChangedEdit(hwnd, 1);
    if (win32::IsWindow(hwnd)) {
        // The final change notification observes the restored range, not just its caret.
        SelectEdit(hwnd, ichFirst, ichLast);
        NotifyEdit(hwnd, win32::EN_CHANGE);
    }
    return 1;
}

static bool CopyEdit(HWND hwnd) {
    UINT ichFirst = StarsMin(hwnd->ichAnchor, hwnd->ichCaret), ichLast = StarsMax(hwnd->ichAnchor, hwnd->ichCaret);
    char *psz;
    bool fOk;
    std::size_t cch = ichLast - ichFirst;
    if (ichFirst == ichLast || (hwnd->dwStyle & win32::ES_PASSWORD)) return 0;
    psz = static_cast<char *>((SDL_malloc(cch + 1)));
    NATIVEOWNER<char, SDL_free> pszOwner(psz);
    if (!psz) return 0;
    std::copy_n(hwnd->pszTitle + ichFirst, cch, psz); psz[cch] = 0;
    fOk = SDL_SetClipboardText(psz);
    return fOk;
}

static void PasteEdit(HWND hwnd) {
    char *pszUtf, *pch;
    if (hwnd->dwStyle & win32::ES_READONLY) return;
    pszUtf = SDL_GetClipboardText();
    NATIVEOWNER<char, SDL_free> textOwner(pszUtf);
    if (!pszUtf) return;
    if (!FUtf8Valid(pszUtf)) {
        hwnd->fEditInputRejected = 1;
        return;
    }
    pch = std::strpbrk(pszUtf, "\r\n");
    if (pch && !(hwnd->dwStyle & win32::ES_MULTILINE)) *pch = 0;
    ReplaceEdit(hwnd, pszUtf, 1, 1, editUndoSeparate);
}

static void EditFormat(HWND hwnd, RECT *lprc) {
    if (hwnd->fEditFormat) *lprc = hwnd->rcEditFormat;
    else { win32::GetClientRect(hwnd, lprc); win32::InflateRect(lprc, -2, -2); }
    lprc->right = StarsMax(lprc->left + 1, lprc->right);
    lprc->bottom = StarsMax(lprc->top + 1, lprc->bottom);
}

static UINT IchLineEnd(HWND hwnd, UINT ich) {
    UINT cch = CchEdit(hwnd), ichEnd = ich, lo, hi, mid, i;
    HDC hdc;
    RECT rc;
    SIZE size;
    while (ichEnd < cch && hwnd->pszTitle[ichEnd] != '\r' && hwnd->pszTitle[ichEnd] != '\n') ichEnd++;
    if (!(hwnd->dwStyle & win32::ES_MULTILINE) || ((hwnd->dwStyle & win32::ES_AUTOHSCROLL) || hwnd->fEditH) || ichEnd == ich) return ichEnd;
    EditFormat(hwnd, &rc);
    hdc = win32::GetDC(hwnd);
    if (!hdc) return ichEnd;
    if (hwnd->hfontControl) win32::SelectObject(hdc, hwnd->hfontControl);
    lo = ich; hi = ichEnd;
    while (lo < hi) {
        mid = lo + (hi - lo + 1) / 2;
        if (!win32::GetTextExtentPoint32A(hdc, hwnd->pszTitle + ich,
                                  static_cast<int>(CchUtf8Prefix(hwnd->pszTitle + ich, mid - ich)), &size)) {
            win32::ReleaseDC(hwnd, hdc);
            return ichEnd;
        }
        if (size.cx <= rc.right - rc.left) lo = mid; else hi = mid - 1;
    }
    win32::ReleaseDC(hwnd, hdc);
    if (lo == ichEnd) return ichEnd;
    lo = IchEditBoundary(hwnd, lo);
    if (lo == ich) lo = IchEditNext(hwnd, ich);
    for (i = lo; i > ich; i--) if (hwnd->pszTitle[i - 1] == ' ' || hwnd->pszTitle[i - 1] == '\t') return i;
    return lo;
}

static UINT IchNextLine(HWND hwnd, UINT ich) {
    ich = IchLineEnd(hwnd, ich);
    if (hwnd->pszTitle[ich] == '\r') ich++;
    if (hwnd->pszTitle[ich] == '\n') ich++;
    return ich;
}

static UINT IchLineStart(HWND hwnd, UINT ich) {
    UINT first = 0, next, cch = CchEdit(hwnd);
    ich = StarsMin(ich, cch);
    while (first < cch) {
        next = IchNextLine(hwnd, first);
        if (next <= first || next > ich || (next == cch && (cch == 0 || hwnd->pszTitle[cch - 1] != '\n'))) break;
        first = next;
    }
    return first;
}

static UINT IchEditLine(HWND hwnd, UINT iLine) {
    UINT ich = 0, next, i, cch = CchEdit(hwnd);
    for (i = 0; i < iLine; i++) {
        next = IchNextLine(hwnd, ich);
        if (next <= ich || (next == cch && (cch == 0 || hwnd->pszTitle[cch - 1] != '\n'))) return std::numeric_limits<unsigned int>::max();
        ich = next;
    }
    return ich;
}

static UINT IEditLine(HWND hwnd, UINT ich) {
    UINT first = 0, next, line = 0, cch = CchEdit(hwnd);
    while (first < cch) {
        next = IchNextLine(hwnd, first);
        if (next <= first || next > ich || (next == cch && (cch == 0 || hwnd->pszTitle[cch - 1] != '\n'))) break;
        first = next; line++;
    }
    return line;
}

static int CyEdit(HWND hwnd) {
    HDC hdc = win32::GetDC(hwnd);
    TEXTMETRICA tm = {};
    if (hdc) {
        if (hwnd->hfontControl) win32::SelectObject(hdc, hwnd->hfontControl);
        win32::GetTextMetricsA(hdc, &tm); win32::ReleaseDC(hwnd, hdc);
    }
    return StarsMax(1, tm.tmHeight);
}

static void SyncEditScroll(HWND hwnd, bool fRedraw) {
    SCROLLINFO si = {sizeof(si), win32::SIF_RANGE | win32::SIF_PAGE | win32::SIF_POS, 0, 0, 0, 0, 0};
    RECT rc;
    HDC hdc;
    SIZE size;
    UINT ich, next, end, cch;
    int cy, cxMax = 0;
    if (!(hwnd->dwStyle & win32::ES_MULTILINE) || hwnd->fEditScrollSync || hwnd->fDestroying) return;
    StarsRestore<bool> restoreSync(hwnd->fEditScrollSync);
    hwnd->fEditScrollSync = 1;
    EditFormat(hwnd, &rc); cy = CyEdit(hwnd); cch = CchEdit(hwnd);
    if (hwnd->fEditV) {
        si.nMax = static_cast<int>(IEditLine(hwnd, cch)); si.nPage = static_cast<UINT>((((1) > ((rc.bottom - rc.top) / cy)) ? (1) : ((rc.bottom - rc.top) / cy)));
        si.nPos = hwnd->yEditScroll / cy;
        hwnd->yEditScroll = win32::SetScrollInfo(hwnd, win32::SB_VERT, &si, fRedraw) * cy;
        if (!win32::IsWindow(hwnd)) return;
    }
    if (hwnd->fEditH) {
        EditFormat(hwnd, &rc); hdc = win32::GetDC(hwnd);
        if (hdc) {
            if (hwnd->hfontControl) win32::SelectObject(hdc, hwnd->hfontControl);
            for (ich = 0; ich <= cch; ich = next) {
                end = IchLineEnd(hwnd, ich);
                if (win32::GetTextExtentPoint32A(hdc, hwnd->pszTitle + ich, static_cast<int>((end - ich)), &size)) cxMax = StarsMax(cxMax, size.cx);
                next = IchNextLine(hwnd, ich); if (next <= ich || end == cch) break;
            }
            win32::ReleaseDC(hwnd, hdc);
        }
        si.nMax = StarsMax(0, cxMax - 1); si.nPage = static_cast<UINT>(StarsMax(1, rc.right - rc.left)); si.nPos = hwnd->xEditScroll;
        hwnd->xEditScroll = win32::SetScrollInfo(hwnd, win32::SB_HORZ, &si, fRedraw);
        if (!win32::IsWindow(hwnd)) return;
    }
}

static void ScrollEdit(HWND hwnd, int dx, int dy) {
    RECT rc;
    int cy = CyEdit(hwnd), cLine = static_cast<int>(IEditLine(hwnd, CchEdit(hwnd))) + 1;
    EditFormat(hwnd, &rc);
    hwnd->yEditScroll = static_cast<int>((((static_cast<std::int64_t>(0)) > ((((static_cast<std::int64_t>((((0) > (cLine - (((1) > ((rc.bottom - rc.top) / cy)) ? (1) : ((rc.bottom - rc.top) / cy)))) ? (0) : (cLine - (((1) > ((rc.bottom - rc.top) / cy)) ? (1) : ((rc.bottom - rc.top) / cy))))) * cy) < (static_cast<std::int64_t>(hwnd->yEditScroll) + static_cast<std::int64_t>(dy) * cy)) ? (static_cast<std::int64_t>((((0) > (cLine - (((1) > ((rc.bottom - rc.top) / cy)) ? (1) : ((rc.bottom - rc.top) / cy)))) ? (0) : (cLine - (((1) > ((rc.bottom - rc.top) / cy)) ? (1) : ((rc.bottom - rc.top) / cy))))) * cy) : (static_cast<std::int64_t>(hwnd->yEditScroll) + static_cast<std::int64_t>(dy) * cy)))) ? (static_cast<std::int64_t>(0)) : ((((static_cast<std::int64_t>((((0) > (cLine - (((1) > ((rc.bottom - rc.top) / cy)) ? (1) : ((rc.bottom - rc.top) / cy)))) ? (0) : (cLine - (((1) > ((rc.bottom - rc.top) / cy)) ? (1) : ((rc.bottom - rc.top) / cy))))) * cy) < (static_cast<std::int64_t>(hwnd->yEditScroll) + static_cast<std::int64_t>(dy) * cy)) ? (static_cast<std::int64_t>((((0) > (cLine - (((1) > ((rc.bottom - rc.top) / cy)) ? (1) : ((rc.bottom - rc.top) / cy)))) ? (0) : (cLine - (((1) > ((rc.bottom - rc.top) / cy)) ? (1) : ((rc.bottom - rc.top) / cy))))) * cy) : (static_cast<std::int64_t>(hwnd->yEditScroll) + static_cast<std::int64_t>(dy) * cy)))));
    hwnd->xEditScroll = static_cast<int>((((static_cast<std::int64_t>(std::numeric_limits<int>::max())) < ((((static_cast<std::int64_t>(0)) > (static_cast<std::int64_t>(hwnd->xEditScroll) + static_cast<std::int64_t>(dx) * 8)) ? (static_cast<std::int64_t>(0)) : (static_cast<std::int64_t>(hwnd->xEditScroll) + static_cast<std::int64_t>(dx) * 8)))) ? (static_cast<std::int64_t>(std::numeric_limits<int>::max())) : ((((static_cast<std::int64_t>(0)) > (static_cast<std::int64_t>(hwnd->xEditScroll) + static_cast<std::int64_t>(dx) * 8)) ? (static_cast<std::int64_t>(0)) : (static_cast<std::int64_t>(hwnd->xEditScroll) + static_cast<std::int64_t>(dx) * 8)))));
    hwnd->fEditManualScroll = 1;
    SyncEditScroll(hwnd);
    if (!win32::IsWindow(hwnd)) return;
    win32::InvalidateRect(hwnd, nullptr, 1);
}

static int ChEditClass(BYTE ch) {
    if (SDL_isspace(ch)) return 0;
    return SDL_isalnum(ch) || ch >= 128 || ch == '_' ? 1 : 2;
}

static UINT IchEditWord(HWND hwnd, UINT ich, BOOL fRight) {
    UINT cch = CchEdit(hwnd);
    int kind;
    if (fRight) {
        kind = ChEditClass(static_cast<BYTE>(hwnd->pszTitle[ich]));
        while (ich < cch && ChEditClass(static_cast<BYTE>(hwnd->pszTitle[ich])) == kind) ich = IchEditNext(hwnd, ich);
        while (ich < cch && SDL_isspace(static_cast<BYTE>(hwnd->pszTitle[ich]))) ich = IchEditNext(hwnd, ich);
    } else {
        while (ich != 0 && SDL_isspace(static_cast<BYTE>(hwnd->pszTitle[ich - 1]))) ich = IchEditPrev(hwnd, ich);
        kind = ich != 0 ? ChEditClass(static_cast<BYTE>(hwnd->pszTitle[ich - 1])) : 0;
        while (ich != 0 && ChEditClass(static_cast<BYTE>(hwnd->pszTitle[ich - 1])) == kind) ich = IchEditPrev(hwnd, ich);
    }
    return ich;
}

static int CxEdit(HDC hdc, LPCSTR psz, UINT cch, BOOL fPassword) {
    SIZE size;
    UINT i;
    int cx = 0;
    if (!fPassword) return win32::GetTextExtentPoint32A(hdc, psz, static_cast<int>(cch), &size) ? size.cx : 0;
    if (!win32::GetTextExtentPoint32A(hdc, "*", 1, &size)) return 0;
    for (i = 0; i < cch; i++) cx += size.cx;
    return cx;
}

static void PaintEdit(HWND hwnd) {
    PAINTSTRUCT ps;
    HDC hdc = win32::BeginPaint(hwnd, &ps);
    HBRUSH hbr, hbrOwn = nullptr;
    HFONT hfontOld = nullptr;
    TEXTMETRICA tm;
    RECT rc, rcSel, format;
    UINT cch, ich, ichEnd, ichNext, ichFirst, ichLast, i;
    int x, y = 2, cy, cx, cxCaret, cxShift = 0, yCaret = 2, cLine = 0;
    BOOL fPassword = (hwnd->dwStyle & win32::ES_PASSWORD) != 0, fFocus = win32::GetFocus() == hwnd;
    COLORREF crText, crBk;
    char *pszDisplay;
    NATIVEOWNER<char, SDL_free> displayOwner;
    if (!hdc) return;
    win32::GetClientRect(hwnd, &rc);
    win32::SetTextColor(hdc, win32::GetSysColor(win32::IsWindowEnabled(hwnd) ? win32::COLOR_WINDOWTEXT : win32::COLOR_GRAYTEXT));
    win32::SetBkColor(hdc, win32::GetSysColor(win32::COLOR_WINDOW)); win32::SetBkMode(hdc, win32::TRANSPARENT);
    if (hwnd->hfontControl) hfontOld = static_cast<HFONT>(win32::SelectObject(hdc, hwnd->hfontControl));
    hbr = reinterpret_cast<HBRUSH>(win32::SendMessageA(hwnd->hwndParent,
          (hwnd->dwStyle & win32::ES_READONLY) || !win32::IsWindowEnabled(hwnd) ? win32::WM_CTLCOLORSTATIC : win32::WM_CTLCOLOREDIT,
          reinterpret_cast<WPARAM>(hdc), reinterpret_cast<LPARAM>(hwnd)));
    if (!win32::IsWindow(hwnd)) return;
    if (!hbr) hbr = hbrOwn = win32::CreateSolidBrush(win32::GetBkColor(hdc));
    win32::FillRect(hdc, &rc, hbr);
    if ((hwnd->dwStyle & win32::WS_BORDER) || (hwnd->dwExStyle & win32::WS_EX_CLIENTEDGE)) CompatDrawClassicEdge(hdc, &rc, 1, 1);
    EditFormat(hwnd, &format);
    win32::IntersectClipRect(hdc, format.left, format.top, format.right, format.bottom);
    y = yCaret = format.top;
    win32::GetTextMetricsA(hdc, &tm); cy = StarsMax(1, tm.tmHeight);
    cch = CchEdit(hwnd); pszDisplay = SDL_strdup(hwnd->pszTitle);
    displayOwner.reset(pszDisplay);
    if (!pszDisplay) goto done;
    if (fPassword) for (i = 0; i < cch; i++) if (pszDisplay[i] != '\r' && pszDisplay[i] != '\n') pszDisplay[i] = '*';
    ichFirst = StarsMin(hwnd->ichAnchor, hwnd->ichCaret); ichLast = StarsMax(hwnd->ichAnchor, hwnd->ichCaret);
    crText = win32::SetTextColor(hdc, win32::GetSysColor(win32::COLOR_WINDOWTEXT));
    win32::SetTextColor(hdc, crText); crBk = win32::GetBkColor(hdc);
    cxCaret = CxEdit(hdc, pszDisplay + IchLineStart(hwnd, hwnd->ichCaret), hwnd->ichCaret - IchLineStart(hwnd, hwnd->ichCaret), 0);
    if (!(hwnd->dwStyle & win32::ES_MULTILINE) && (hwnd->dwStyle & win32::ES_AUTOHSCROLL)) cxShift = (((0) > (cxCaret - StarsMax(0, rc.right - 6))) ? (0) : (cxCaret - StarsMax(0, rc.right - 6)));
    if (hwnd->dwStyle & win32::ES_MULTILINE) {
        cLine = static_cast<int>(IEditLine(hwnd, hwnd->ichCaret));
        if ((hwnd->dwStyle & win32::ES_AUTOVSCROLL) && !hwnd->fEditManualScroll) {
            if (cLine * cy < hwnd->yEditScroll) hwnd->yEditScroll = cLine * cy;
            else if (cLine * cy + cy > hwnd->yEditScroll + StarsMax(0, format.bottom - format.top))
                hwnd->yEditScroll = (((0) > (cLine * cy + cy - StarsMax(0, format.bottom - format.top))) ? (0) : (cLine * cy + cy - StarsMax(0, format.bottom - format.top)));
        }
        y -= hwnd->yEditScroll;
    }
    if ((hwnd->dwStyle & win32::ES_MULTILINE) && (hwnd->dwStyle & (win32::ES_AUTOHSCROLL | win32::WS_HSCROLL))) cxShift = hwnd->xEditScroll;
    hwnd->xEditScroll = cxShift;
    // Updating scroll ranges while painting must not invalidate this edit again.
    // A perpetual pending paint prevents presentation and starves timer messages.
    SyncEditScroll(hwnd, false);
    if (!win32::IsWindow(hwnd)) return;
    for (ich = 0; ich <= cch; ich = ichNext) {
        ichEnd = hwnd->dwStyle & win32::ES_MULTILINE ? IchLineEnd(hwnd, ich) : cch;
        ichNext = ichEnd;
        if (ichNext < cch && hwnd->pszTitle[ichNext] == '\r') ichNext++;
        if (ichNext < cch && hwnd->pszTitle[ichNext] == '\n') ichNext++;
        cx = CxEdit(hdc, pszDisplay + ich, ichEnd - ich, 0);
        x = format.left - cxShift;
        if (hwnd->dwStyle & win32::ES_RIGHT) x += StarsMax(0, format.right - format.left - cx);
        else if (hwnd->dwStyle & win32::ES_CENTER) x += (((0) > ((format.right - format.left - cx) / 2)) ? (0) : ((format.right - format.left - cx) / 2));
        win32::TextOutA(hdc, x, y, pszDisplay + ich, static_cast<int>((ichEnd - ich)));
        if ((fFocus || (hwnd->dwStyle & win32::ES_NOHIDESEL)) && ichFirst < ichEnd && ichLast > ich) {
            UINT ichLo = StarsMax(ichFirst, ich), ichHi = StarsMin(ichLast, ichEnd);
            win32::SetRect(&rcSel, x + CxEdit(hdc, pszDisplay + ich, ichLo - ich, 0), y,
                    x + CxEdit(hdc, pszDisplay + ich, ichHi - ich, 0), y + cy);
            hbr = win32::CreateSolidBrush(win32::GetSysColor(win32::COLOR_HIGHLIGHT)); win32::FillRect(hdc, &rcSel, hbr); win32::DeleteObject(hbr);
            win32::SetTextColor(hdc, win32::GetSysColor(win32::COLOR_HIGHLIGHTTEXT)); win32::SetBkMode(hdc, win32::TRANSPARENT);
            win32::TextOutA(hdc, rcSel.left, y, pszDisplay + ichLo, static_cast<int>((ichHi - ichLo))); win32::SetTextColor(hdc, crText); win32::SetBkColor(hdc, crBk);
        }
        if (hwnd->ichCaret >= ich && hwnd->ichCaret <= ichEnd) {
            cxCaret = x + CxEdit(hdc, pszDisplay + ich, hwnd->ichCaret - ich, 0); yCaret = y;
        }
        if (ichEnd == cch || ichNext == ich) break;
        y += cy;
    }
    if (fFocus && hwnd->pszEditComposition && *hwnd->pszEditComposition) {
        UINT cchComp = static_cast<UINT>(hwnd->cchEditComposition);
        char *pszComp = SDL_strdup(hwnd->pszEditComposition);
        NATIVEOWNER<char, SDL_free> compositionOwner(pszComp);
        if (pszComp) {
            if (fPassword) std::fill_n(pszComp, cchComp, '*');
            cx = CxEdit(hdc, pszComp, cchComp, 0);
            win32::SetRect(&rcSel, cxCaret, yCaret, cxCaret + cx, yCaret + cy);
            hbr = win32::CreateSolidBrush(crBk); win32::FillRect(hdc, &rcSel, hbr); win32::DeleteObject(hbr);
            win32::TextOutA(hdc, cxCaret, yCaret, pszComp, static_cast<int>(cchComp));
            win32::MoveToEx(hdc, cxCaret, yCaret + cy - 1, nullptr); win32::LineTo(hdc, cxCaret + cx, yCaret + cy - 1);
        }
    } else if (fFocus && hwnd->fEditCaret && ichFirst == ichLast) {
        HPEN hpenOld = static_cast<HPEN>(win32::SelectObject(hdc, win32::GetStockObject(win32::BLACK_PEN)));
        win32::MoveToEx(hdc, cxCaret, yCaret, nullptr); win32::LineTo(hdc, cxCaret, yCaret + cy);
        win32::SelectObject(hdc, hpenOld);
    }
    displayOwner.reset();
done:
    if (hfontOld) win32::SelectObject(hdc, hfontOld);
    if (hbrOwn) win32::DeleteObject(hbrOwn);
    win32::EndPaint(hwnd, &ps);
}

static UINT IchEditPoint(HWND hwnd, LPARAM l) {
    HDC hdc = win32::GetDC(hwnd);
    HFONT hfontOld = nullptr;
    TEXTMETRICA tm;
    UINT ich = 0, ichEnd, cch = CchEdit(hwnd);
    int x = static_cast<std::int16_t>(LOWORD(l)) + hwnd->xEditScroll;
    int y = static_cast<std::int16_t>(HIWORD(l)) + hwnd->yEditScroll, cx, cxPrev = 0;
    RECT rc;
    if (!hdc) return hwnd->ichCaret;
    if (hwnd->hfontControl) hfontOld = static_cast<HFONT>(win32::SelectObject(hdc, hwnd->hfontControl));
    win32::GetTextMetricsA(hdc, &tm);
    EditFormat(hwnd, &rc); x -= rc.left; y -= rc.top;
    if (hwnd->dwStyle & win32::ES_MULTILINE) while (y >= StarsMax(1, tm.tmHeight) && ich < cch) {
        ich = IchLineEnd(hwnd, ich);
        if (ich < cch && hwnd->pszTitle[ich] == '\r') ich++;
        if (ich < cch && hwnd->pszTitle[ich] == '\n') ich++;
        y -= StarsMax(1, tm.tmHeight);
    }
    ichEnd = hwnd->dwStyle & win32::ES_MULTILINE ? IchLineEnd(hwnd, ich) : cch;
    EditFormat(hwnd, &rc);
    cx = CxEdit(hdc, hwnd->pszTitle + ich, ichEnd - ich, (hwnd->dwStyle & win32::ES_PASSWORD) != 0);
    if (hwnd->dwStyle & win32::ES_RIGHT) x -= StarsMax(0, rc.right - rc.left - cx);
    else if (hwnd->dwStyle & win32::ES_CENTER) x -= (((0) > ((rc.right - rc.left - cx) / 2)) ? (0) : ((rc.right - rc.left - cx) / 2));
    for (; ich < ichEnd; ich = IchEditNext(hwnd, ich)) {
        cx = CxEdit(hdc, hwnd->pszTitle + ich, IchEditNext(hwnd, ich) - ich, (hwnd->dwStyle & win32::ES_PASSWORD) != 0);
        if (x < cxPrev + cx / 2) break;
        cxPrev += cx;
    }
    if (hfontOld) win32::SelectObject(hdc, hfontOld);
    win32::ReleaseDC(hwnd, hdc);
    return ich;
}

static void EditContextMenu(HWND hwnd, LPARAM l) {
    HMENU hmenu;
    POINT pt = {static_cast<std::int16_t>(LOWORD(l)), static_cast<std::int16_t>(HIWORD(l))};
    BOOL fSelection = hwnd->ichAnchor != hwnd->ichCaret;
    BOOL fWrite = !(hwnd->dwStyle & win32::ES_READONLY), fCopy = fSelection && !(hwnd->dwStyle & win32::ES_PASSWORD);
    UINT id;
    hmenu = win32::CreatePopupMenu();
    if (!hmenu) return;
    if (l == -1) { pt = POINT{2, 2}; win32::ClientToScreen(hwnd, &pt); }
    win32::AppendMenuA(hmenu, win32::MF_STRING | (hwnd->pszEditUndo && fWrite ? 0 : win32::MF_GRAYED), win32::WM_UNDO, "&Undo");
    win32::AppendMenuA(hmenu, win32::MF_SEPARATOR, 0, nullptr);
    win32::AppendMenuA(hmenu, win32::MF_STRING | (fCopy && fWrite ? 0 : win32::MF_GRAYED), win32::WM_CUT, "Cu&t");
    win32::AppendMenuA(hmenu, win32::MF_STRING | (fCopy ? 0 : win32::MF_GRAYED), win32::WM_COPY, "&Copy");
    win32::AppendMenuA(hmenu, win32::MF_STRING | (fWrite && SDL_HasClipboardText() ? 0 : win32::MF_GRAYED), win32::WM_PASTE, "&Paste");
    win32::AppendMenuA(hmenu, win32::MF_STRING | (fSelection && fWrite ? 0 : win32::MF_GRAYED), win32::WM_CLEAR, "&Delete");
    win32::AppendMenuA(hmenu, win32::MF_SEPARATOR, 0, nullptr);
    win32::AppendMenuA(hmenu, win32::MF_STRING | (CchEdit(hwnd) != 0 ? 0 : win32::MF_GRAYED), 0xff00, "Select &All");
    id = static_cast<UINT>(CompatChoiceIO().pfnTrackPopupMenu(hmenu, win32::TPM_RETURNCMD | win32::TPM_RIGHTBUTTON, pt.x, pt.y, 0, hwnd, nullptr));
    win32::DestroyMenu(hmenu);
    if (!win32::IsWindow(hwnd)) return;
    if (id == 0xff00) win32::SendMessageA(hwnd, win32::EM_SETSEL, 0, -1);
    else if (id != 0) win32::SendMessageA(hwnd, id, 0, 0);
}

LRESULT  CompatEditProc(HWND hwnd, UINT msg, WPARAM w, LPARAM l) {
    HWND lp = LpCompatWindow(hwnd);
    UINT cch, ich, ichStart, ichEnd, iLine, cchColumn, cLine, iUndoAction;
    BOOL fShift, fCtrl, fWord, fShortcut;
    LRESULT result;
    WORD cchMax;
    RECT rc;
    char sz[8];
    char *pch;
    if (!lp) return 0;
    cch = CchEdit(hwnd);
    switch (msg) {
    case win32::WM_SETCURSOR:
        if (LOWORD(l) != win32::HTCLIENT) return win32::DefWindowProcA(hwnd, msg, w, l);
        win32::SetCursor(win32::LoadCursorA(nullptr, win32::MAKEINTRESOURCE(32513)));
        return 1;
    case win32::WM_NCCREATE:
        lp->iControl = 3; lp->cchLimit = 30000;
        NormalizeEditCase(hwnd);
        lp->fEditV = (lp->dwStyle & win32::WS_VSCROLL) != 0; lp->fEditH = (lp->dwStyle & win32::WS_HSCROLL) != 0;
        return 1;
    case win32::WM_GETDLGCODE: return win32::DLGC_WANTARROWS | win32::DLGC_WANTCHARS | win32::DLGC_HASSETSEL;
    case win32::EM_GETSEL:
        ichStart = StarsMin(lp->ichAnchor, lp->ichCaret); ichEnd = StarsMax(lp->ichAnchor, lp->ichCaret);
        if (w) *reinterpret_cast<DWORD *>(w) = ichStart;
        if (l) *reinterpret_cast<DWORD *>(l) = ichEnd;
        return ichStart > std::numeric_limits<std::uint16_t>::max() || ichEnd > std::numeric_limits<std::uint16_t>::max() ? -1 : static_cast<LRESULT>(MAKELONG(ichStart, ichEnd));
    case win32::EM_SETSEL:
        if (static_cast<INT_PTR>(w) == -1) SelectEdit(hwnd, lp->ichCaret, lp->ichCaret);
        else SelectEdit(hwnd, static_cast<UINT>(w), l == -1 ? cch : static_cast<UINT>(l));
        return 0;
    case win32::EM_LIMITTEXT: lp->cchLimit = w ? (((static_cast<UINT_PTR>(std::numeric_limits<int>::max())) < (w)) ? (static_cast<UINT_PTR>(std::numeric_limits<int>::max())) : (w)) : std::numeric_limits<int>::max(); return 0;
    case win32::EM_GETLIMITTEXT: return lp->cchLimit;
    case win32::EM_GETMODIFY: return lp->fModified;
    case win32::EM_SETMODIFY: lp->fModified = w != 0; return 0;
    case win32::EM_SETREADONLY:
        if (w) lp->dwStyle |= win32::ES_READONLY; else lp->dwStyle &= ~win32::ES_READONLY;
        win32::InvalidateRect(hwnd, nullptr, 1); return 1;
    case win32::EM_REPLACESEL: if (l) ReplaceEdit(hwnd, reinterpret_cast<LPCSTR>(l), 0, w != 0, w ? editUndoReplace : editUndoSeparate); return 0;
    case win32::EM_CANUNDO: return lp->pszEditUndo != nullptr;
    case win32::EM_UNDO: case win32::WM_UNDO: return UndoEdit(hwnd);
    case win32::EM_EMPTYUNDOBUFFER: EmptyEditUndo(hwnd); return 0;
    case win32::WM_COPY: CopyEdit(hwnd); return 0;
    case win32::WM_CUT:
        if (!(lp->dwStyle & win32::ES_READONLY) && CopyEdit(hwnd)) ReplaceEdit(hwnd, "", 1, 1, editUndoSeparate);
        return 0;
    case win32::WM_CLEAR:
        if (lp->ichAnchor != lp->ichCaret) ReplaceEdit(hwnd, "", 1, 1, editUndoSeparate);
        return 0;
    case win32::WM_PASTE: PasteEdit(hwnd); return 0;
    case win32::EM_GETRECT: if (l) EditFormat(hwnd, reinterpret_cast<RECT *>(l)); return 0;
    case win32::EM_SETRECT: case win32::EM_SETRECTNP:
        if (!(lp->dwStyle & win32::ES_MULTILINE)) return 0;
        lp->fEditFormat = l != 0;
        if (l) lp->rcEditFormat = *reinterpret_cast<RECT *>(l);
        if (msg == win32::EM_SETRECT) win32::InvalidateRect(hwnd, nullptr, 1);
        return 0;
    case win32::EM_GETFIRSTVISIBLELINE: return lp->dwStyle & win32::ES_MULTILINE ? lp->yEditScroll / CyEdit(hwnd) : 0;
    case win32::EM_LINESCROLL:
        if (!(lp->dwStyle & win32::ES_MULTILINE)) return 0;
        ScrollEdit(hwnd, static_cast<int>(w), static_cast<int>(l)); return 1;
    case win32::EM_SCROLLCARET: lp->fEditManualScroll = 0; win32::InvalidateRect(hwnd, nullptr, 1); return 0;
    case win32::WM_HSCROLL:
        if (LOWORD(w) == win32::SB_LINELEFT) ScrollEdit(hwnd, -1, 0);
        else if (LOWORD(w) == win32::SB_LINERIGHT) ScrollEdit(hwnd, 1, 0);
        else if (LOWORD(w) == win32::SB_PAGELEFT || LOWORD(w) == win32::SB_PAGERIGHT) {
            EditFormat(hwnd, &rc); ScrollEdit(hwnd, (LOWORD(w) == win32::SB_PAGELEFT ? -1 : 1) * (((1) > ((rc.right - rc.left) / 8)) ? (1) : ((rc.right - rc.left) / 8)), 0);
        } else if (LOWORD(w) == win32::SB_THUMBTRACK || LOWORD(w) == win32::SB_THUMBPOSITION) {
            lp->xEditScroll = win32::IsWindow(lp->rghwndScroll[win32::SB_HORZ]) && lp->rghwndScroll[win32::SB_HORZ]->fTracking ?
                lp->rghwndScroll[win32::SB_HORZ]->iScrollTrack : HIWORD(w);
            ScrollEdit(hwnd, 0, 0);
        }
        return 0;
    case win32::EM_SCROLL: case win32::WM_VSCROLL:
        EditFormat(hwnd, &rc); cLine = static_cast<UINT>((((1) > ((rc.bottom - rc.top) / CyEdit(hwnd))) ? (1) : ((rc.bottom - rc.top) / CyEdit(hwnd))));
        ichStart = static_cast<UINT>((lp->yEditScroll / CyEdit(hwnd)));
        if (LOWORD(w) == win32::SB_LINEUP) ScrollEdit(hwnd, 0, -1);
        else if (LOWORD(w) == win32::SB_LINEDOWN) ScrollEdit(hwnd, 0, 1);
        else if (LOWORD(w) == win32::SB_PAGEUP) ScrollEdit(hwnd, 0, -static_cast<int>(cLine));
        else if (LOWORD(w) == win32::SB_PAGEDOWN) ScrollEdit(hwnd, 0, static_cast<int>(cLine));
        else if (LOWORD(w) == win32::SB_TOP) ScrollEdit(hwnd, 0, -static_cast<int>(ichStart));
        else if (LOWORD(w) == win32::SB_BOTTOM) ScrollEdit(hwnd, 0, std::numeric_limits<int>::max());
        else if (LOWORD(w) == win32::SB_THUMBTRACK || LOWORD(w) == win32::SB_THUMBPOSITION) {
            int iPos = win32::IsWindow(lp->rghwndScroll[win32::SB_VERT]) && lp->rghwndScroll[win32::SB_VERT]->fTracking ?
                lp->rghwndScroll[win32::SB_VERT]->iScrollTrack : HIWORD(w);
            ScrollEdit(hwnd, 0, iPos - static_cast<int>(ichStart));
        }
        return MAKELONG(lp->yEditScroll / CyEdit(hwnd) - static_cast<int>(ichStart), 1);
    case win32::EM_GETLINECOUNT:
        return lp->dwStyle & win32::ES_MULTILINE ? IEditLine(hwnd, cch) + 1 : 1;
    case win32::EM_LINEFROMCHAR:
        ichEnd = static_cast<INT_PTR>(w) == -1 ? lp->ichCaret : (((static_cast<UINT>(w)) < (cch)) ? (static_cast<UINT>(w)) : (cch));
        return lp->dwStyle & win32::ES_MULTILINE ? IEditLine(hwnd, ichEnd) : 0;
    case win32::EM_LINEINDEX:
        if (static_cast<INT_PTR>(w) == -1) return IchLineStart(hwnd, lp->ichCaret);
        ich = IchEditLine(hwnd, static_cast<UINT>(w)); return ich == std::numeric_limits<unsigned int>::max() ? -1 : static_cast<LRESULT>(ich);
    case win32::EM_LINELENGTH:
        ich = static_cast<INT_PTR>(w) == -1 ? lp->ichCaret : (((static_cast<UINT>(w)) < (cch)) ? (static_cast<UINT>(w)) : (cch));
        ichStart = IchLineStart(hwnd, ich);
        return IchLineEnd(hwnd, ichStart) - ichStart;
    case win32::EM_GETLINE:
        ich = IchEditLine(hwnd, static_cast<UINT>(w));
        if (!l || ich == std::numeric_limits<unsigned int>::max()) return 0;
        std::memcpy(&cchMax, reinterpret_cast<void *>(l), sizeof(cchMax));
        cLine = static_cast<UINT>(CchUtf8Prefix(lp->pszTitle + ich, (((cchMax) < (IchLineEnd(hwnd, ich) - ich)) ? (cchMax) : (IchLineEnd(hwnd, ich) - ich))));
        std::copy_n(lp->pszTitle + ich, cLine, reinterpret_cast<char *>(l)); return cLine;
    case win32::WM_SETTEXT:
        result = win32::DefWindowProcA(hwnd, msg, w, l ? l : reinterpret_cast<LPARAM>(""));
        if (result) {
            lp->fEditInputRejected = 0;
            NormalizeEditCase(hwnd);
            EmptyEditUndo(hwnd);
            lp->ichAnchor = lp->ichCaret = 0; lp->fModified = 0;
            lp->xEditScroll = lp->yEditScroll = 0;
            ChangedEdit(hwnd, !(lp->dwStyle & win32::ES_MULTILINE));
        }
        return result;
    case win32::WM_RBUTTONUP:
        {
            POINT pt = {static_cast<std::int16_t>(LOWORD(l)), static_cast<std::int16_t>(HIWORD(l))};
            win32::ClientToScreen(hwnd, &pt); EditContextMenu(hwnd, win32::MAKELPARAM(pt.x, pt.y));
        }
        return 0;
    case win32::WM_CONTEXTMENU: EditContextMenu(hwnd, l); return 0;
    case win32::WM_GETFONT: return reinterpret_cast<LRESULT>(lp->hfontControl);
    case win32::WM_SETFONT: lp->hfontControl = reinterpret_cast<HFONT>(w); SyncEditScroll(hwnd); if (l && win32::IsWindow(hwnd)) win32::InvalidateRect(hwnd, nullptr, 1); return 0;
    case win32::WM_PAINT: PaintEdit(hwnd); return 0;
    case win32::WM_ERASEBKGND: return 1;
    case win32::WM_ENABLE: case win32::WM_SIZE:
        SyncEditScroll(hwnd); if (win32::IsWindow(hwnd)) win32::InvalidateRect(hwnd, nullptr, 1); return 0;
    case win32::WM_SETFOCUS: case win32::WM_KILLFOCUS:
        lp->fEditCaret = msg == win32::WM_SETFOCUS; lp->fEditTyping = 0; lp->iEditUndoAction = editUndoSeparate;
        if (msg == win32::WM_KILLFOCUS) { SDL_free(lp->pszEditComposition); lp->pszEditComposition = nullptr; lp->cchEditComposition = 0; }
        if (lp->idEditCaretTimer) win32::KillTimer(hwnd, lp->idEditCaretTimer);
        lp->idEditCaretTimer = msg == win32::WM_SETFOCUS ? win32::SetTimer(hwnd, std::numeric_limits<std::uintptr_t>::max() - 2, 530, nullptr) : 0;
        win32::InvalidateRect(hwnd, nullptr, 1); NotifyEdit(hwnd, msg == win32::WM_SETFOCUS ? win32::EN_SETFOCUS : win32::EN_KILLFOCUS); return 0;
    case win32::WM_TIMER:
        if (w == lp->idEditCaretTimer && win32::GetFocus() == hwnd) { lp->fEditCaret = !lp->fEditCaret; win32::InvalidateRect(hwnd, nullptr, 0); }
        return 0;
    case win32::WM_LBUTTONDBLCLK:
        win32::SetFocus(hwnd); if (!win32::IsWindow(hwnd)) return 0;
        ich = IchEditPoint(hwnd, l); ichStart = ich;
        if (ich < cch) {
            int kind = ChEditClass(static_cast<BYTE>(lp->pszTitle[ich]));
            while (ichStart != 0 && ChEditClass(static_cast<BYTE>(lp->pszTitle[ichStart - 1])) == kind) ichStart = IchEditPrev(hwnd, ichStart);
            while (ich < cch && ChEditClass(static_cast<BYTE>(lp->pszTitle[ich])) == kind) ich++;
        }
        SelectEdit(hwnd, ichStart, ich); return 0;
    case win32::WM_LBUTTONDOWN:
        win32::SetFocus(hwnd); if (!win32::IsWindow(hwnd)) return 0;
        ich = IchEditPoint(hwnd, l);
        SelectEdit(hwnd, w & win32::MK_SHIFT ? lp->ichAnchor : ich, ich);
        win32::SetCapture(hwnd); return 0;
    case win32::WM_MOUSEMOVE:
        if (win32::GetCapture() == hwnd && (w & win32::MK_LBUTTON)) SelectEdit(hwnd, lp->ichAnchor, IchEditPoint(hwnd, l));
        return 0;
    case win32::WM_LBUTTONUP: if (win32::GetCapture() == hwnd) win32::ReleaseCapture(); return 0;
    case win32::WM_KEYDOWN:
        fShift = (win32::GetKeyState(win32::VK_SHIFT) & 0x8000) != 0;
        fCtrl = (win32::GetKeyState(win32::VK_CONTROL) & 0x8000) != 0;
        fWord = fCtrl;
        fShortcut = fCtrl;
#ifdef __APPLE__
        fWord = fWord || (win32::GetKeyState(win32::VK_MENU) & 0x8000);
        fShortcut = fShortcut || ((win32::GetKeyState(win32::VK_LWIN) | win32::GetKeyState(win32::VK_RWIN)) & 0x8000);
        /* Command arrows use the same line boundaries and Shift anchor as Home/End. */
        if ((win32::GetKeyState(win32::VK_LWIN) | win32::GetKeyState(win32::VK_RWIN)) & 0x8000) {
            if (w == win32::VK_LEFT) w = win32::VK_HOME;
            else if (w == win32::VK_RIGHT) w = win32::VK_END;
        }
#endif
        ich = lp->ichCaret;
        if (w == win32::VK_APPS || (w == win32::VK_F10 && fShift)) { EditContextMenu(hwnd, -1); return 0; }
        if (fShortcut && w == 'A') { SelectEdit(hwnd, 0, cch); return 0; }
        if (fShortcut && w == 'C') { CopyEdit(hwnd); return 0; }
        if (fShortcut && w == 'X') return CompatEditProc(hwnd, win32::WM_CUT, 0, 0);
        if (fShortcut && w == 'V') { PasteEdit(hwnd); return 0; }
        if (fShortcut && w == 'Z') { UndoEdit(hwnd); return 0; }
        if (w == win32::VK_LEFT) {
            if (fWord) ich = IchEditWord(hwnd, ich, 0);
            else if (!fShift && lp->ichAnchor != ich) ich = StarsMin(lp->ichAnchor, ich);
            else if (ich != 0) { ich = IchEditPrev(hwnd, ich); if (ich != 0 && lp->pszTitle[ich] == '\n' && lp->pszTitle[ich - 1] == '\r') ich--; }
        } else if (w == win32::VK_RIGHT) {
            if (fWord) ich = IchEditWord(hwnd, ich, 1);
            else if (!fShift && lp->ichAnchor != ich) ich = StarsMax(lp->ichAnchor, ich);
            else if (ich < cch) { if (lp->pszTitle[ich] == '\r' && lp->pszTitle[ich + 1] == '\n') ich++; ich = IchEditNext(hwnd, ich); }
        }
        else if (w == win32::VK_HOME) ich = !fCtrl && (lp->dwStyle & win32::ES_MULTILINE) ? IchLineStart(hwnd, ich) : 0;
        else if (w == win32::VK_END) ich = !fCtrl && (lp->dwStyle & win32::ES_MULTILINE) ? IchLineEnd(hwnd, ich) : cch;
        else if ((w == win32::VK_UP || w == win32::VK_DOWN || w == win32::VK_PRIOR || w == win32::VK_NEXT) && (lp->dwStyle & win32::ES_MULTILINE)) {
            ichStart = IchLineStart(hwnd, ich); cchColumn = ich - ichStart;
            EditFormat(hwnd, &rc);
            iLine = IEditLine(hwnd, ich);
            cLine = w == win32::VK_PRIOR || w == win32::VK_NEXT ? static_cast<UINT>((((1) > ((rc.bottom - rc.top) / CyEdit(hwnd))) ? (1) : ((rc.bottom - rc.top) / CyEdit(hwnd)))) : 1;
            iLine = w == win32::VK_UP || w == win32::VK_PRIOR ? (iLine > cLine ? iLine - cLine : 0) :
                    (((IEditLine(hwnd, cch)) < (iLine + cLine)) ? (IEditLine(hwnd, cch)) : (iLine + cLine));
            ichStart = IchEditLine(hwnd, iLine);
            ich = (((ichStart + cchColumn) < (IchLineEnd(hwnd, ichStart))) ? (ichStart + cchColumn) : (IchLineEnd(hwnd, ichStart)));
        }
        else if (w == win32::VK_DELETE) {
            if (lp->dwStyle & win32::ES_READONLY) return 0;
            iUndoAction = lp->ichAnchor == lp->ichCaret ? editUndoDelete : editUndoSeparate;
            if (lp->ichAnchor == ich && ich < cch) {
                lp->ichCaret = IchEditNext(hwnd, ich);
                if (lp->pszTitle[ich] == '\r' && lp->pszTitle[ich + 1] == '\n') lp->ichCaret++;
            }
            if (lp->ichAnchor != lp->ichCaret) ReplaceEdit(hwnd, "", 1, 1, iUndoAction);
            return 0;
        } else return 0;
        SelectEdit(hwnd, fShift ? lp->ichAnchor : ich, ich); return 0;
    case win32::WM_CHAR:
        if (lp->dwStyle & win32::ES_READONLY) return 0;
        if (w == '\b') {
            iUndoAction = lp->ichAnchor == lp->ichCaret ? editUndoBackspace : editUndoSeparate;
            if (lp->ichAnchor == lp->ichCaret && lp->ichCaret != 0) {
                lp->ichAnchor = IchEditPrev(hwnd, lp->ichAnchor);
                if (lp->ichAnchor != 0 && lp->pszTitle[lp->ichAnchor] == '\n' && lp->pszTitle[lp->ichAnchor - 1] == '\r') lp->ichAnchor--;
            }
            if (lp->ichAnchor != lp->ichCaret) ReplaceEdit(hwnd, "", 1, 1, iUndoAction);
        } else if (w == '\r' && (lp->dwStyle & win32::ES_MULTILINE)) ReplaceEdit(hwnd, "\r\n", 1, 1, editUndoSeparate);
        else if (w >= 32 && w <= 0x10ffff && !(w >= 0xd800 && w <= 0xdfff) &&
                 (!(lp->dwStyle & win32::ES_NUMBER) || (w >= '0' && w <= '9'))) {
            pch = SDL_UCS4ToUTF8(static_cast<Uint32>(w), sz); *pch = 0; ReplaceEdit(hwnd, sz, 1, 1, editUndoTyping);
        }
        return 0;
    default: return win32::DefWindowProcA(hwnd, msg, w, l);
    }
}

bool StarsCompatTextInputRejected(HWND hwnd) {
    HWND lp = LpCompatWindow(hwnd);
    return lp && lp->fEditInputRejected;
}
