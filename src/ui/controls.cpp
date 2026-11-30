#include <algorithm>
#include <climits>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>
import stars.controls;
import stars.encoding;

namespace controls {
struct ScrollState {
    ControlRef content;
    ControlSize size;
    POINT position{};
    bool fHandleInput = true, fFitting = false;
    int wheel = 0;
};
struct NumericRange { int minimum, maximum, step; };
struct ControlState {
    HWND hwnd;
    WNDPROC lpfnPrevious;
    std::shared_ptr<CustomControl> lpCustom;
    std::shared_ptr<EventRouter> lpEvents;
    std::shared_ptr<Layout> lpLayout;
    std::shared_ptr<ScrollState> lpScroll;
    bool fReflowing = false, fForward = false;
    std::optional<NumericRange> number = {};
};
namespace {
// A subclass remains installed until NCDESTROY, even when the last reference
// is dropped. This permits old subclasses above it to keep forwarding safely.
LRESULT ControlProc(HWND hwnd, UINT msg, WPARAM w, LPARAM l) {
    const auto lpState = std::static_pointer_cast<ControlState>(StarsCompatControlBinding(hwnd));
    if (!lpState) return win32::DefWindowProcA(hwnd, msg, w, l);
    const auto lpCustom = lpState->lpCustom;
    if (msg == win32::WM_NCDESTROY) {
        lpState->hwnd = nullptr;
        lpState->lpCustom.reset();
        lpState->lpEvents.reset();
        lpState->lpLayout.reset();
        lpState->lpScroll.reset();
        return win32::CallWindowProcA(lpState->lpfnPrevious, hwnd, msg, w, l);
    }
    if (lpState->number && msg == win32::WM_KEYDOWN && (w == win32::VK_UP || w == win32::VK_DOWN)) {
        const auto range = *lpState->number;
        NumericEdit(hwnd).Step(w == win32::VK_UP ? range.step : -range.step, range.minimum, range.maximum);
        return 0;
    }
    if (msg == win32::WM_SIZE && lpState->lpLayout) Panel(hwnd).Reflow();
    if (!lpState->hwnd) return 0;
    const auto scroll = lpState->lpScroll;
    if (scroll && scroll->fHandleInput && !scroll->fFitting) {
        if (msg == win32::WM_SIZE) ScrollPanel(hwnd).Fit(scroll->size, scroll->position);
        if (msg == win32::WM_HSCROLL || msg == win32::WM_VSCROLL || msg == win32::WM_MOUSEWHEEL || msg == win32::WM_MOUSEHWHEEL || msg == win32::WM_KEYDOWN) {
            RECT rc{};
            win32::GetClientRect(hwnd, &rc);
            auto position = scroll->position;
            const bool horizontal = msg == win32::WM_HSCROLL || msg == win32::WM_MOUSEHWHEEL ||
                (msg == win32::WM_MOUSEWHEEL && (LOWORD(w) & win32::MK_SHIFT)) ||
                (msg == win32::WM_KEYDOWN && (w == win32::VK_LEFT || w == win32::VK_RIGHT));
            auto &value = horizontal ? position.x : position.y;
            const auto page = horizontal ? rc.right : rc.bottom;
            const auto size = horizontal ? scroll->size.dx : scroll->size.dy;
            if (msg == win32::WM_MOUSEWHEEL || msg == win32::WM_MOUSEHWHEEL) {
                scroll->wheel += static_cast<short>(HIWORD(w));
                value += (msg == win32::WM_MOUSEHWHEEL ? 1 : -1) * (scroll->wheel / 120) * 48;
                scroll->wheel %= 120;
            } else {
                auto code = LOWORD(w);
                if (msg == win32::WM_KEYDOWN) {
                    if (w == win32::VK_LEFT || w == win32::VK_UP) code = win32::SB_LINEUP;
                    else if (w == win32::VK_RIGHT || w == win32::VK_DOWN) code = win32::SB_LINEDOWN;
                    else if (w == win32::VK_PRIOR) code = win32::SB_PAGEUP;
                    else if (w == win32::VK_NEXT) code = win32::SB_PAGEDOWN;
                    else if (w == win32::VK_HOME) code = win32::SB_TOP;
                    else if (w == win32::VK_END) code = win32::SB_BOTTOM;
                    else return win32::CallWindowProcA(lpState->lpfnPrevious, hwnd, msg, w, l);
                }
                if (code == win32::SB_LINEUP) value -= 16;
                else if (code == win32::SB_LINEDOWN) value += 16;
                else if (code == win32::SB_PAGEUP) value -= page;
                else if (code == win32::SB_PAGEDOWN) value += page;
                else if (code == win32::SB_TOP) value = 0;
                else if (code == win32::SB_BOTTOM) value = size;
                else if (code == win32::SB_THUMBTRACK || code == win32::SB_THUMBPOSITION)
                    value = ScrollBar(hwnd, horizontal ? win32::SB_HORZ : win32::SB_VERT).TrackPosition();
            }
            ScrollPanel(hwnd).ScrollTo(position);
            return 0;
        }
    }
    if (!lpState->hwnd) return 0;
    if (lpState->fForward && (msg == win32::WM_COMMAND || msg == win32::WM_NOTIFY || msg == win32::WM_DRAWITEM)) {
        const auto result = RouteEvents(hwnd, msg, w, l);
        if (result) return *result;
        if (!lpState->hwnd) return 0;
        const auto parent = win32::GetParent(hwnd);
        if (parent) return win32::SendMessageA(parent, msg, w, l);
    }
    if (lpCustom && msg != win32::WM_DESTROY) {
        const ControlRef control(hwnd);
        if (msg == win32::WM_PAINT) {
            struct PaintScope {
                HWND hwnd;
                PAINTSTRUCT ps{};
                ~PaintScope() { win32::EndPaint(hwnd, &ps); }
            } paint{hwnd};
            RECT rc{};
            const auto hdc = win32::BeginPaint(hwnd, &paint.ps);
            if (!hdc || !control.FAlive()) return 0;
            win32::GetClientRect(hwnd, &rc);
            lpCustom->Paint(control, hdc, rc);
            return 0;
        }
        const auto result = lpCustom->Message(control, msg, w, l);
        if (result) return *result;
        if (!lpState->hwnd) return 0;
    }
    return win32::CallWindowProcA(lpState->lpfnPrevious, hwnd, msg, w, l);
}

std::string OwnedText(std::string_view sz) {
    if (!FUtf8Valid(sz)) throw std::invalid_argument("Control text must be valid UTF-8 without NUL");
    return std::string(sz);
}
int AddItem(HWND hwnd, UINT msg, int i, std::string_view sz) {
    const auto text = OwnedText(sz);
    const auto result = ui::SendMessage(hwnd, msg, i, reinterpret_cast<LPARAM>(text.c_str()));
    if (result < 0) throw std::runtime_error("Cannot add control item");
    return static_cast<int>(result);
}
std::string ReadItem(HWND hwnd, UINT msgLength, UINT msgText, int i) {
    const auto cch = ui::SendMessage(hwnd, msgLength, i, 0);
    if (cch < 0 || cch >= INT_MAX) throw std::out_of_range("Control item index");
    std::string sz(static_cast<std::size_t>(cch) + 1, '\0');
    const auto cchRead = ui::SendMessage(hwnd, msgText, i, reinterpret_cast<LPARAM>(sz.data()));
    if (cchRead < 0 || cchRead > cch) throw std::runtime_error("Cannot read control item");
    sz.resize(static_cast<std::size_t>(cchRead));
    return sz;
}
std::optional<int> ReadSelection(HWND hwnd, UINT msg) {
    const auto i = ui::SendMessage(hwnd, msg, 0, 0);
    if (i < 0) return std::nullopt;
    return static_cast<int>(i);
}
bool SetSelection(HWND hwnd, UINT msg, std::optional<int> i) {
    if (i && *i < 0) throw std::out_of_range("Negative control selection");
    const auto result = ui::SendMessage(hwnd, msg, i.value_or(-1), 0);
    // Clearing a selection deliberately returns the Win32 error sentinel.
    // Legacy callers can attempt a saved selection absent from the filtered
    // list. Preserve the control's clearing behaviour and report failure.
    return !i || result >= 0;
}
}

ControlRef::ControlRef(HWND hwnd) {
    if (!hwnd) return;
    if (!win32::IsWindow(hwnd)) throw std::invalid_argument("Cannot bind a dead control");
    auto lp = std::static_pointer_cast<ControlState>(StarsCompatControlBinding(hwnd));
    if (!lp) {
        lp = std::make_shared<ControlState>(ControlState{hwnd, nullptr, {}, {}, {}, {}});
        if (StarsCompatControlBinding(hwnd, lp) != lp) throw std::logic_error("Cannot bind a destroying control");
        lp->lpfnPrevious = reinterpret_cast<WNDPROC>(win32::SetWindowLongPtrA(hwnd, win32::GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(ControlProc)));
    }
    lpState = lp;
}
ControlRef::ControlRef(HWND hwndParent, int id) : ControlRef(win32::GetDlgItem(hwndParent, id)) {}
HWND ControlRef::Hwnd() const noexcept {
    const auto lp = lpState.lock();
    return lp ? lp->hwnd : nullptr;
}
bool ControlRef::FAlive() const noexcept { return Hwnd() != nullptr; }
HWND ControlRef::HwndRequired() const {
    const auto hwnd = Hwnd();
    if (!hwnd) throw std::logic_error("Expired control reference");
    return hwnd;
}
void ControlRef::Enable(bool fEnable) const { ui::EnableWindow(HwndRequired(), fEnable); }
void ControlRef::Show(bool fShow) const { ui::ShowWindow(HwndRequired(), fShow ? win32::SW_SHOW : win32::SW_HIDE); }
void ControlRef::Focus() const { ui::SetFocus(HwndRequired()); }
void ControlRef::Invalidate(bool fErase) const { win32::InvalidateRect(HwndRequired(), nullptr, fErase); }
RECT ControlRef::Bounds() const {
    const auto hwnd = HwndRequired();
    RECT rc{};
    POINT pt{};
    win32::GetWindowRect(hwnd, &rc);
    pt = {rc.left, rc.top};
    if (win32::GetWindowLongPtrA(hwnd, win32::GWL_STYLE) & win32::WS_CHILD)
        win32::ScreenToClient(win32::GetParent(hwnd), &pt);
    return {pt.x, pt.y, pt.x + rc.right - rc.left, pt.y + rc.bottom - rc.top};
}
void ControlRef::Arrange(RECT rc) const {
    if (rc.right < rc.left || rc.bottom < rc.top) throw std::invalid_argument("Negative control extent");
    ui::SetWindowPos(HwndRequired(), nullptr, rc.left, rc.top, rc.right - rc.left, rc.bottom - rc.top,
                     win32::SWP_NOZORDER | win32::SWP_NOACTIVATE);
}
void ControlRef::SetText(std::string_view sz) const {
    const auto text = OwnedText(sz);
    if (!ui::SetWindowText(HwndRequired(), text.c_str())) throw std::runtime_error("Cannot set control text");
}
std::string ControlRef::Text() const {
    const auto control = *this;
    const auto hwnd = control.HwndRequired();
    const auto cch = ui::SendMessage(hwnd, win32::WM_GETTEXTLENGTH, 0, 0);
    if (cch < 0 || cch >= INT_MAX) throw std::runtime_error("Invalid control text length");
    std::string sz(static_cast<std::size_t>(cch) + 1, '\0');
    const auto cchRead = win32::GetWindowTextA(control.HwndRequired(), sz.data(), static_cast<int>(sz.size()));
    if (cchRead < 0 || cchRead > cch) throw std::runtime_error("Cannot read control text");
    sz.resize(static_cast<std::size_t>(cchRead));
    return sz;
}
void ControlRef::CopyText(std::span<char> rgch) const { CchCopyUtf8Prefix(rgch, Text()); }
void ControlRef::SetCustom(std::shared_ptr<CustomControl> lpCustom) const {
    HwndRequired();
    lpState.lock()->lpCustom = std::move(lpCustom);
}
std::shared_ptr<EventRouter> ControlRef::Events() const {
    HwndRequired();
    const auto lp = lpState.lock();
    if (!lp->lpEvents) lp->lpEvents = std::make_shared<EventRouter>();
    return lp->lpEvents;
}
std::optional<LRESULT> RouteEvents(HWND hwndParent, UINT msg, WPARAM w, LPARAM l) {
    const auto lp = std::static_pointer_cast<ControlState>(StarsCompatControlBinding(hwndParent));
    const auto lpEvents = lp ? lp->lpEvents : nullptr;
    return lpEvents ? lpEvents->Route(msg, w, l) : std::nullopt;
}
CheckState CheckBox::State() const {
    return static_cast<CheckState>(ui::SendMessage(HwndRequired(), win32::BM_GETCHECK, 0, 0));
}
void CheckBox::SetState(CheckState md) const { ui::SendMessage(HwndRequired(), win32::BM_SETCHECK, static_cast<WPARAM>(md), 0); }
bool CheckBox::FChecked() const { return State() == CheckState::checked; }
void CheckBox::Check(bool fChecked) const { SetState(fChecked ? CheckState::checked : CheckState::unchecked); }
void TextEdit::LimitBytes(int cch) const {
    if (cch <= 0) throw std::invalid_argument("Text byte limit must be positive");
    ui::SendMessage(HwndRequired(), win32::EM_LIMITTEXT, cch, 0);
}
void TextEdit::Select(int ichFirst, int ichLast) const { ui::SendMessage(HwndRequired(), win32::EM_SETSEL, ichFirst, ichLast); }
int ListBox::Add(std::string_view sz) const { return AddItem(HwndRequired(), win32::LB_ADDSTRING, 0, sz); }
void ListBox::Clear() const { ui::SendMessage(HwndRequired(), win32::LB_RESETCONTENT, 0, 0); }
int ListBox::Count() const { return static_cast<int>(ui::SendMessage(HwndRequired(), win32::LB_GETCOUNT, 0, 0)); }
std::optional<int> ListBox::Selection() const { return ReadSelection(HwndRequired(), win32::LB_GETCURSEL); }
bool ListBox::Select(std::optional<int> i) const { return SetSelection(HwndRequired(), win32::LB_SETCURSEL, i); }
void ListBox::ScrollTo(int i) const {
    if (i < 0 || ui::SendMessage(HwndRequired(), win32::LB_SETTOPINDEX, i, 0) < 0) throw std::out_of_range("Control scroll index");
}
std::string ListBox::ItemText(int i) const { return ReadItem(HwndRequired(), win32::LB_GETTEXTLEN, win32::LB_GETTEXT, i); }
int ComboBox::Add(std::string_view sz) const { return AddItem(HwndRequired(), win32::CB_ADDSTRING, 0, sz); }
void ComboBox::Clear() const { ui::SendMessage(HwndRequired(), win32::CB_RESETCONTENT, 0, 0); }
int ComboBox::Count() const { return static_cast<int>(ui::SendMessage(HwndRequired(), win32::CB_GETCOUNT, 0, 0)); }
std::optional<int> ComboBox::Selection() const { return ReadSelection(HwndRequired(), win32::CB_GETCURSEL); }
bool ComboBox::Select(std::optional<int> i) const { return SetSelection(HwndRequired(), win32::CB_SETCURSEL, i); }
void ComboBox::Remove(int i) const {
    if (i < 0 || ui::SendMessage(HwndRequired(), win32::CB_DELETESTRING, i, 0) < 0) throw std::out_of_range("Control item index");
}
int ComboBox::Insert(int i, std::string_view sz) const { return AddItem(HwndRequired(), win32::CB_INSERTSTRING, i, sz); }
std::string ComboBox::ItemText(int i) const { return ReadItem(HwndRequired(), win32::CB_GETLBTEXTLEN, win32::CB_GETLBTEXT, i); }

struct EventRouter::Binding {
    ControlRef control;
    UINT msg;
    unsigned code;
    CommandHandler fnCommand;
    DrawHandler fnDraw;
    NotifyHandler fnNotify;
};
void EventRouter::OnCommand(ControlRef control, unsigned code, CommandHandler fn) {
    rgBinding.push_back(std::make_shared<Binding>(Binding{control, win32::WM_COMMAND, code, std::move(fn), {}, {}}));
}
void EventRouter::OnClick(Button control, CommandHandler fn) { OnCommand(control, win32::BN_CLICKED, std::move(fn)); }
void EventRouter::OnTextChanged(TextEdit control, CommandHandler fn) { OnCommand(control, win32::EN_CHANGE, std::move(fn)); }
void EventRouter::OnSelectionChanged(ListBox control, CommandHandler fn) { OnCommand(control, win32::LBN_SELCHANGE, std::move(fn)); }
void EventRouter::OnSelectionChanged(ComboBox control, CommandHandler fn) { OnCommand(control, win32::CBN_SELCHANGE, std::move(fn)); }
void EventRouter::OnDraw(ControlRef control, DrawHandler fn) {
    rgBinding.push_back(std::make_shared<Binding>(Binding{control, win32::WM_DRAWITEM, 0, {}, std::move(fn), {}}));
}
void EventRouter::OnNotify(ControlRef control, unsigned code, NotifyHandler fn) {
    rgBinding.push_back(std::make_shared<Binding>(Binding{control, win32::WM_NOTIFY, code, {}, {}, std::move(fn)}));
}
std::optional<LRESULT> EventRouter::Route(UINT msg, WPARAM w, LPARAM l) const {
    HWND hwnd = nullptr;
    unsigned code = 0;
    if (!l) return std::nullopt;
    if (msg == win32::WM_COMMAND) {
        hwnd = reinterpret_cast<HWND>(l);
        code = static_cast<unsigned>((w >> 16) & 0xffff);
    } else if (msg == win32::WM_DRAWITEM) {
        hwnd = reinterpret_cast<const DRAWITEMSTRUCT *>(l)->hwndItem;
    } else if (msg == win32::WM_NOTIFY) {
        const auto &header = *reinterpret_cast<const NMHDR *>(l);
        hwnd = header.hwndFrom; code = header.code;
    } else return std::nullopt;
    for (const auto &lp : rgBinding) {
        if (lp->msg != msg || lp->code != code || !lp->control.FAlive() || lp->control.Hwnd() != hwnd) continue;
        if (msg == win32::WM_COMMAND && static_cast<unsigned>(win32::GetDlgCtrlID(hwnd)) != (w & 0xffff)) continue;
        const auto lpRetained = lp;
        if (msg == win32::WM_COMMAND) return lpRetained->fnCommand();
        if (msg == win32::WM_NOTIFY) return lpRetained->fnNotify(*reinterpret_cast<const NMHDR *>(l));
        lpRetained->fnDraw(*reinterpret_cast<const DRAWITEMSTRUCT *>(l));
        return 1;
    }
    return std::nullopt;
}
std::optional<LRESULT> CustomControl::Message(ControlRef, UINT, WPARAM, LPARAM) { return std::nullopt; }
ControlSize CustomControl::Measure(ControlSize available) const { return available; }
ControlSize ControlRef::Measure(ControlSize available) const {
    const auto state = std::static_pointer_cast<ControlState>(StarsCompatControlBinding(HwndRequired()));
    const auto custom = state->lpCustom;
    if (custom) return custom->Measure(available);
    const auto rc = Bounds();
    return {rc.right - rc.left, rc.bottom - rc.top};
}
ControlSize LayoutItem::Measure(ControlSize available) const {
    const auto fn = fnMeasure;
    const auto layout = lpLayout;
    const auto minSize = minimum, maxSize = maximum;
    if (minSize.dx < 0 || minSize.dy < 0 || maxSize.dx < minSize.dx || maxSize.dy < minSize.dy || stretch < 0)
        throw std::invalid_argument("Invalid layout constraints");
    const auto size = fn ? fn(available) : layout ? layout->Measure(available) :
        preferred.dx == 0 && preferred.dy == 0 && control.FAlive() ? control.Measure(available) : preferred;
    return {std::clamp(size.dx, minSize.dx, maxSize.dx), std::clamp(size.dy, minSize.dy, maxSize.dy)};
}
void LayoutItem::Arrange(RECT rc) const {
    const auto child = control;
    const auto layout = lpLayout;
    if (child.FAlive()) child.Arrange(rc);
    if (layout) layout->Arrange(rc);
}
FixedLayout::FixedLayout(std::vector<FixedLayoutItem> rg) : rgItem(std::move(rg)) {}
ControlSize FixedLayout::Measure(ControlSize) const {
    ControlSize size;
    for (const auto &item : rgItem) {
        size.dx = std::max(size.dx, static_cast<int>(item.rc.right));
        size.dy = std::max(size.dy, static_cast<int>(item.rc.bottom));
    }
    return size;
}
void FixedLayout::Arrange(RECT rc) const {
    // Snapshot references before callbacks from SetWindowPos can close the
    // dialog and destroy this layout. Expired remaining children are skipped.
    const auto rg = rgItem;
    for (const auto &item : rg) item.item.Arrange({rc.left + item.rc.left, rc.top + item.rc.top,
                                                rc.left + item.rc.right, rc.top + item.rc.bottom});
}
void Panel::SetLayout(std::shared_ptr<Layout> layout) const {
    const auto state = std::static_pointer_cast<ControlState>(StarsCompatControlBinding(HwndRequired()));
    win32::SetWindowLongPtrA(state->hwnd, win32::GWL_EXSTYLE, win32::GetWindowLongPtrA(state->hwnd, win32::GWL_EXSTYLE) | win32::WS_EX_CONTROLPARENT);
    state->lpLayout = std::move(layout); Reflow();
}
void NumericEdit::EnableArrowSteps(int minimum, int maximum, int step) const {
    if (minimum > maximum || step <= 0) throw std::invalid_argument("Numeric step range");
    std::static_pointer_cast<ControlState>(StarsCompatControlBinding(HwndRequired()))->number = NumericRange{minimum, maximum, step};
}
void Panel::ForwardEvents(bool fForward) const {
    win32::SetWindowLongPtrA(HwndRequired(), win32::GWL_EXSTYLE, win32::GetWindowLongPtrA(HwndRequired(), win32::GWL_EXSTYLE) | win32::WS_EX_CONTROLPARENT);
    std::static_pointer_cast<ControlState>(StarsCompatControlBinding(HwndRequired()))->fForward = fForward;
}
void Panel::Reflow() const {
    const auto hwnd = HwndRequired();
    const auto state = std::static_pointer_cast<ControlState>(StarsCompatControlBinding(hwnd));
    const auto layout = state->lpLayout;
    if (!layout || state->fReflowing) return;
    state->fReflowing = true;
    struct Guard { bool &flag; ~Guard() { flag = false; } } guard{state->fReflowing};
    RECT rc{};
    win32::GetClientRect(hwnd, &rc); layout->Arrange(rc);
}
void ScrollPanel::SetContent(ControlRef content, bool fHandleInput) const {
    const auto hwnd = HwndRequired();
    if (!content.FAlive() || win32::GetParent(content.Hwnd()) != hwnd) throw std::invalid_argument("Scroll content must be a direct child");
    const auto state = std::static_pointer_cast<ControlState>(StarsCompatControlBinding(hwnd));
    if (!state->lpScroll) state->lpScroll = std::make_shared<ScrollState>();
    state->lpScroll->content = content; state->lpScroll->fHandleInput = fHandleInput;
}
void ScrollPanel::Fit(ControlSize size, POINT position) const {
    const auto control = *this;
    const auto hwnd = control.HwndRequired();
    const auto state = std::static_pointer_cast<ControlState>(StarsCompatControlBinding(hwnd));
    const auto scroll = state->lpScroll;
    if (!scroll || !scroll->content.FAlive()) throw std::logic_error("Missing scroll content");
    if (size.dx < 0 || size.dy < 0 || size.dx > 0x3fffffff || size.dy > 0x3fffffff) throw std::invalid_argument("Scroll content extent");
    if (scroll->fFitting) return;
    scroll->fFitting = true;
    struct Guard { bool &flag; ~Guard() { flag = false; } } guard{scroll->fFitting};
    RECT rc{};
    win32::GetClientRect(hwnd, &rc);
    const auto style = win32::GetWindowLongPtrA(hwnd, win32::GWL_STYLE);
    const auto dxBar = win32::GetSystemMetrics(win32::SM_CXVSCROLL), dyBar = win32::GetSystemMetrics(win32::SM_CYHSCROLL);
    const auto dx = rc.right + ((style & win32::WS_VSCROLL) ? dxBar : 0);
    const auto dy = rc.bottom + ((style & win32::WS_HSCROLL) ? dyBar : 0);
    bool fHorizontal = false, fVertical = false;
    for (int i = 0; i < 3; ++i) {
        fHorizontal = size.dx > dx - (fVertical ? dxBar : 0);
        fVertical = size.dy > dy - (fHorizontal ? dyBar : 0);
    }
    scroll->size = size;
    win32::ShowScrollBar(hwnd, win32::SB_VERT, fVertical);
    if (!control.FAlive()) return;
    win32::ShowScrollBar(hwnd, win32::SB_HORZ, fHorizontal);
    if (!control.FAlive()) return;
    win32::GetClientRect(hwnd, &rc);
    position.x = std::clamp(position.x, 0, std::max(0, size.dx - rc.right));
    position.y = std::clamp(position.y, 0, std::max(0, size.dy - rc.bottom));
    scroll->position = position;
    ScrollBar(hwnd, win32::SB_HORZ).SetRange(0, std::max(0, size.dx - 1), std::max(1, rc.right), position.x);
    if (!control.FAlive()) return;
    ScrollBar(hwnd, win32::SB_VERT).SetRange(0, std::max(0, size.dy - 1), std::max(1, rc.bottom), position.y);
    if (!control.FAlive() || !scroll->content.FAlive()) return;
    const RECT desired{-position.x, -position.y, -position.x + std::max(size.dx, rc.right), -position.y + std::max(size.dy, rc.bottom)};
    const auto old = scroll->content.Bounds();
    if (old.left != desired.left || old.top != desired.top || old.right != desired.right || old.bottom != desired.bottom)
        scroll->content.Arrange(desired);
}
void ScrollPanel::ScrollTo(POINT position) const {
    const auto state = std::static_pointer_cast<ControlState>(StarsCompatControlBinding(HwndRequired()));
    if (!state->lpScroll) throw std::logic_error("Missing scroll content");
    Fit(state->lpScroll->size, position);
}
POINT ScrollPanel::Position() const {
    const auto state = std::static_pointer_cast<ControlState>(StarsCompatControlBinding(HwndRequired()));
    if (!state->lpScroll) throw std::logic_error("Missing scroll content");
    return state->lpScroll->position;
}
void ScrollPanel::EnsureVisible(RECT content) const {
    RECT rc{};
    auto position = Position();
    win32::GetClientRect(HwndRequired(), &rc);
    if (content.left < position.x) position.x = content.left;
    else if (content.right > position.x + rc.right) position.x = content.right - rc.right;
    if (content.top < position.y) position.y = content.top;
    else if (content.bottom > position.y + rc.bottom) position.y = content.bottom - rc.bottom;
    ScrollTo(position);
}

}
