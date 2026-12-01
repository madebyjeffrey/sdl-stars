#include <algorithm>
#include <charconv>
#include <cstdint>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>
import stars.controls;
import stars.encoding;

namespace controls {
Panel Panel::Create(HWND hwndParent, int id, RECT rc) {
    if (!win32::IsWindow(hwndParent) || rc.right < rc.left || rc.bottom < rc.top) throw std::invalid_argument("Panel parent/extent");
    const auto hwnd = ui::CreateWindowEx(win32::WS_EX_CONTROLPARENT, "STATIC", "", win32::WS_CHILD | win32::WS_VISIBLE | win32::WS_CLIPCHILDREN,
        rc.left, rc.top, rc.right - rc.left, rc.bottom - rc.top, hwndParent,
        reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), nullptr, nullptr);
    if (!hwnd) throw std::runtime_error("Cannot create panel");
    const Panel panel(hwnd);
    panel.ForwardEvents();
    return panel;
}
ControlSize ControlRef::MeasureText(int dxAvailable, bool fWrap) const {
    const auto hwnd = HwndRequired();
    const auto sz = Text();
    const auto hdc = win32::GetDC(hwnd);
    if (!hdc) throw std::runtime_error("Cannot measure control text");
    struct DcScope {
        HWND hwnd; HDC hdc; HGDIOBJ previous = nullptr;
        ~DcScope() { if (previous) win32::SelectObject(hdc, previous); win32::ReleaseDC(hwnd, hdc); }
    } scope{hwnd, hdc};
    const auto font = reinterpret_cast<HFONT>(ui::SendMessage(hwnd, win32::WM_GETFONT, 0, 0));
    if (font) scope.previous = win32::SelectObject(hdc, font);
    RECT rc{0, 0, std::max(1, dxAvailable), 0};
    win32::DrawTextA(hdc, sz.c_str(), static_cast<int>(sz.size()), &rc,
        win32::DT_CALCRECT | (fWrap ? win32::DT_WORDBREAK : win32::DT_SINGLELINE));
    return {rc.right - rc.left, rc.bottom - rc.top};
}
void Label::SetAlignment(Alignment alignment) const {
    const auto hwnd = HwndRequired();
    auto style = win32::GetWindowLongPtrA(hwnd, win32::GWL_STYLE);
    style = (style & ~0x1f) | (alignment == Alignment::center ? win32::SS_CENTER :
                             alignment == Alignment::end ? win32::SS_RIGHT : win32::SS_LEFT);
    win32::SetWindowLongPtrA(hwnd, win32::GWL_STYLE, style); Invalidate();
}
void Label::Wrap(bool fWrap) const {
    const auto hwnd = HwndRequired();
    auto style = win32::GetWindowLongPtrA(hwnd, win32::GWL_STYLE);
    // SS_CENTERIMAGE is the wrapper's single-line flag for all alignments.
    if (fWrap) {
        style &= ~win32::SS_CENTERIMAGE;
        if ((style & 0x1f) == win32::SS_LEFTNOWORDWRAP || (style & 0x1f) == win32::SS_SIMPLE) style &= ~0x1f;
    } else style |= win32::SS_CENTERIMAGE;
    win32::SetWindowLongPtrA(hwnd, win32::GWL_STYLE, style); Invalidate();
}
ControlSize Label::Measure(ControlSize available) const {
    const auto style = win32::GetWindowLongPtrA(HwndRequired(), win32::GWL_STYLE);
    return MeasureText(available.dx, !(style & win32::SS_CENTERIMAGE) &&
        (style & 0x1f) != win32::SS_LEFTNOWORDWRAP && (style & 0x1f) != win32::SS_SIMPLE);
}
LayoutItem Label::Item() const {
    const auto label = *this;
    return {label, {}, [label](ControlSize available) { return label.FAlive() ? label.Measure(available) : ControlSize{}; }};
}
GroupBox GroupBox::Create(HWND hwndParent, int id, RECT rc, std::string_view title) {
    if (!win32::IsWindow(hwndParent) || rc.right < rc.left || rc.bottom < rc.top || !FUtf8Valid(title))
        throw std::invalid_argument("Group parent/extent/title");
    const std::string sz(title);
    const auto hwnd = ui::CreateWindowEx(0, "BUTTON", sz.c_str(), win32::WS_CHILD | win32::WS_VISIBLE | win32::BS_GROUPBOX,
        rc.left, rc.top, rc.right - rc.left, rc.bottom - rc.top, hwndParent,
        reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), nullptr, nullptr);
    if (!hwnd) throw std::runtime_error("Cannot create group box");
    ui::SendMessage(hwnd, win32::WM_SETFONT, ui::SendMessage(hwndParent, win32::WM_GETFONT, 0, 0), 1);
    ui::SetWindowPos(hwnd, win32::HWND_BOTTOM, 0, 0, 0, 0, win32::SWP_NOMOVE | win32::SWP_NOSIZE | win32::SWP_NOACTIVATE);
    return GroupBox(hwnd);
}
RECT GroupBox::ContentBounds(Insets padding) const {
    const auto rc = Bounds();
    const auto size = MeasureText(rc.right - rc.left);
    if (padding.left < 0 || padding.top < 0 || padding.right < 0 || padding.bottom < 0)
        throw std::invalid_argument("Negative group padding");
    const auto left = std::min(rc.right, rc.left + padding.left);
    const auto top = std::min(rc.bottom, rc.top + size.dy + padding.top);
    return {left, top, std::max(left, rc.right - padding.right), std::max(top, rc.bottom - padding.bottom)};
}
RadioGroup::RadioGroup(HWND hwndParent, int idFirst, int idLast) {
    if (idFirst < 0 || idLast < idFirst || idLast - idFirst > 65535) throw std::invalid_argument("Radio ID range");
    for (int id = idFirst; id <= idLast; ++id) {
        RadioButton button(hwndParent, id);
        if (!button.FAlive()) throw std::invalid_argument("Missing radio button");
        rgButton.push_back(button);
    }
}
RadioGroup::RadioGroup(std::vector<RadioButton> rg) : rgButton(std::move(rg)) {
    for (std::size_t i = 0; i < rgButton.size(); ++i) {
        if (!rgButton[i].FAlive()) throw std::invalid_argument("Missing radio button");
        for (std::size_t j = 0; j < i; ++j)
            if (rgButton[i].Hwnd() == rgButton[j].Hwnd()) throw std::invalid_argument("Duplicate radio button");
    }
}
std::optional<int> RadioGroup::Selection() const {
    const auto rg = rgButton;
    for (std::size_t i = 0; i < rg.size(); ++i) if (rg[i].FAlive() && rg[i].FChecked()) return static_cast<int>(i);
    return std::nullopt;
}
void RadioGroup::Select(std::optional<int> i) const {
    const auto rg = rgButton;
    if (i && (*i < 0 || static_cast<std::size_t>(*i) >= rg.size())) throw std::out_of_range("Radio selection");
    for (std::size_t j = 0; j < rg.size(); ++j) if (rg[j].FAlive()) rg[j].Check(i && static_cast<int>(j) == *i);
}
NumberResult NumericEdit::Parse(std::string_view sz, int minimum, int maximum) {
    int value = 0;
    if (maximum < minimum) throw std::invalid_argument("Numeric range");
    if (sz.empty()) return {NumberStatus::empty};
    if (sz == "-" || sz == "+") return {NumberStatus::incomplete};
    if (sz.front() == '+') {
        sz.remove_prefix(1);
        if (sz.front() == '-' || sz.front() == '+') return {NumberStatus::invalid};
    }
    const auto result = std::from_chars(sz.data(), sz.data() + sz.size(), value);
    if (result.ptr != sz.data() + sz.size() || result.ec == std::errc::invalid_argument) return {NumberStatus::invalid};
    if (result.ec == std::errc::result_out_of_range) return {NumberStatus::overflow};
    if (value < minimum || value > maximum) return {NumberStatus::outOfRange, value};
    return {NumberStatus::valid, value};
}
NumberResult NumericEdit::Read(int minimum, int maximum) const { return Parse(Text(), minimum, maximum); }
void NumericEdit::SetValue(int value) const { SetText(std::to_string(value)); }
bool NumericEdit::Step(int delta, int minimum, int maximum) const {
    const auto result = Read(minimum, maximum);
    if (result.status != NumberStatus::valid) return false;
    SetValue(static_cast<int>(std::clamp<std::int64_t>(static_cast<std::int64_t>(result.value) + delta, minimum, maximum)));
    return true;
}
ScrollBar::ScrollBar(HWND hwnd, int axis) : ControlRef(hwnd), axis(axis) {
    if (axis != win32::SB_CTL && axis != win32::SB_HORZ && axis != win32::SB_VERT) throw std::invalid_argument("Scroll axis");
}
void ScrollBar::SetRange(int minimum, int maximum, unsigned page, int position, bool fRedraw) const {
    if (minimum > maximum) throw std::invalid_argument("Scroll range");
    SCROLLINFO si{sizeof(si), win32::SIF_RANGE | win32::SIF_PAGE | win32::SIF_POS, minimum, maximum, page, position, 0};
    win32::SetScrollInfo(HwndRequired(), axis, &si, fRedraw);
}
int ScrollBar::Position() const { return win32::GetScrollPos(HwndRequired(), axis); }
void ScrollBar::SetPosition(int position, bool fRedraw) const { win32::SetScrollPos(HwndRequired(), axis, position, fRedraw); }
int ScrollBar::TrackPosition() const {
    SCROLLINFO si{sizeof(si), win32::SIF_TRACKPOS, 0, 0, 0, 0, 0};
    win32::GetScrollInfo(HwndRequired(), axis, &si); return si.nTrackPos;
}
TabControl TabControl::Create(HWND hwndParent, int id, RECT rc) {
    if (!win32::IsWindow(hwndParent) || rc.right < rc.left || rc.bottom < rc.top) throw std::invalid_argument("Tab parent/extent");
    WNDCLASSA wc{};
    wc.lpfnWndProc = CompatTabProc; wc.lpszClassName = "StarsCppTabControl";
    win32::RegisterClassA(&wc);
    const auto hwnd = ui::CreateWindowEx(0, wc.lpszClassName, "", win32::WS_CHILD | win32::WS_VISIBLE | win32::WS_TABSTOP,
        rc.left, rc.top, rc.right - rc.left, rc.bottom - rc.top, hwndParent,
        reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), nullptr, nullptr);
    if (!hwnd) throw std::runtime_error("Cannot create tab strip");
    return TabControl(hwnd);
}
int TabControl::Count() const { return static_cast<int>(ui::SendMessage(HwndRequired(), win32::TCM_GETITEMCOUNT, 0, 0)); }
int TabControl::Insert(int i, std::string_view text) const {
    if (i < 0 || i > Count()) throw std::out_of_range("Tab index");
    if (!FUtf8Valid(text)) throw std::invalid_argument("Tab text");
    std::string sz(text);
    TCITEMA item{}; item.mask = win32::TCIF_TEXT; item.pszText = sz.data();
    const auto result = ui::SendMessage(HwndRequired(), win32::TCM_INSERTITEMA, i, reinterpret_cast<LPARAM>(&item));
    if (result < 0) throw std::runtime_error("Cannot insert tab");
    return static_cast<int>(result);
}
void TabControl::Remove(int i) const {
    if (i < 0 || i >= Count()) throw std::out_of_range("Tab index");
    if (!ui::SendMessage(HwndRequired(), win32::TCM_DELETEITEM, i, 0)) throw std::runtime_error("Cannot remove tab");
}
void TabControl::Clear() const { ui::SendMessage(HwndRequired(), win32::TCM_DELETEALLITEMS, 0, 0); }
std::optional<int> TabControl::Selection() const {
    const auto i = ui::SendMessage(HwndRequired(), win32::TCM_GETCURSEL, 0, 0);
    return i < 0 ? std::nullopt : std::optional<int>(static_cast<int>(i));
}
bool TabControl::Select(int i) const {
    if (i < 0 || i >= Count()) return false;
    ui::SendMessage(HwndRequired(), win32::TCM_SETCURSEL, i, 0); return true;
}
TabPages::TabPages(TabControl tabs) : tabs(tabs) {
    if (tabs.Count() != 0) throw std::invalid_argument("Tab pages require an empty strip");
}
void TabPages::Add(std::string_view title, ControlRef page) {
    if (!page.FAlive() || win32::GetParent(page.Hwnd()) != win32::GetParent(tabs.Hwnd())) throw std::invalid_argument("Tab page parent");
    for (const auto &existing : rgPage) if (existing.Hwnd() == page.Hwnd()) throw std::invalid_argument("Duplicate tab page");
    rgPage.reserve(rgPage.size() + 1); rgFocus.reserve(rgFocus.size() + 1);
    tabs.Insert(static_cast<int>(rgPage.size()), title);
    rgPage.push_back(page); rgFocus.emplace_back(); Sync();
}
void TabPages::Remove(int i) {
    if (i < 0 || static_cast<std::size_t>(i) >= rgPage.size()) throw std::out_of_range("Tab page");
    const auto page = rgPage[i];
    const auto tab = tabs;
    const auto focus = win32::GetFocus();
    const bool fMoveFocus = page.FAlive() && (focus == page.Hwnd() || win32::IsChild(page.Hwnd(), focus));
    tabs.Remove(i); rgPage.erase(rgPage.begin() + i); rgFocus.erase(rgFocus.begin() + i);
    if (iActive && *iActive == i) iActive.reset();
    else if (iActive && *iActive > i) --*iActive;
    Sync();
    if (fMoveFocus && tab.FAlive()) tab.Focus();
    if (page.FAlive()) page.Show(false);
}
void TabPages::Select(int i) {
    if (!tabs.Select(i)) throw std::out_of_range("Tab page selection");
    Sync();
}
void TabPages::Sync() {
    const auto selected = tabs.Selection();
    const auto old = iActive;
    const auto focus = win32::GetFocus();
    bool fMoveFocus = false;
    if (old && static_cast<std::size_t>(*old) < rgPage.size() && rgPage[*old].FAlive() &&
        (focus == rgPage[*old].Hwnd() || win32::IsChild(rgPage[*old].Hwnd(), focus))) {
        rgFocus[*old] = ControlRef(focus); fMoveFocus = true;
    }
    iActive = selected;
    const auto pages = rgPage;
    const auto focusRefs = rgFocus;
    const auto tab = tabs;
    for (std::size_t i = 0; i < pages.size(); ++i) if (pages[i].FAlive()) pages[i].Show(selected && *selected == static_cast<int>(i));
    if (fMoveFocus && old != selected) {
        if (selected && static_cast<std::size_t>(*selected) < focusRefs.size() && focusRefs[*selected].FAlive() && win32::IsWindowEnabled(focusRefs[*selected].Hwnd()))
            focusRefs[*selected].Focus();
        else if (tab.FAlive()) tab.Focus();
    }
}
void TabPages::Arrange(RECT rcPages) const {
    const auto pages = rgPage;
    for (const auto &page : pages) if (page.FAlive()) page.Arrange(rcPages);
}
}
