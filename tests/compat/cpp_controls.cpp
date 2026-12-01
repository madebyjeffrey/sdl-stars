#include <array>
#include <cstdio>
#include <functional>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>
import stars.controls;
import stars.errors;

namespace {
void Check(bool f, const char *psz) { if (!f) throw std::runtime_error(psz); }
template<class E, class F> void Reject(F fn) {
    try { fn(); } catch (const E &) { return; }
    throw std::runtime_error("Expected rejection");
}
std::unique_ptr<controls::EventRouter> lpRouter;
int cLegacy = 0;
LRESULT Owner(HWND hwnd, UINT msg, WPARAM w, LPARAM l) {
    if (lpRouter) {
        const auto result = lpRouter->Route(msg, w, l);
        if (result) return *result;
    }
    if (msg == win32::WM_COMMAND) ++cLegacy;
    return win32::DefWindowProcA(hwnd, msg, w, l);
}
HWND Child(HWND hwndParent, const char *pszClass, int id, DWORD style = 0) {
    const auto hwnd = ui::CreateWindowEx(0, pszClass, "", win32::WS_CHILD | win32::WS_VISIBLE | style,
        0, 0, 120, 80, hwndParent, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), nullptr, nullptr);
    Check(hwnd != nullptr, "Create child");
    return hwnd;
}
struct CloseOnSize : controls::CustomControl {
    void Paint(controls::ControlRef, HDC, RECT) override {}
    std::optional<LRESULT> Message(controls::ControlRef control, UINT msg, WPARAM, LPARAM) override {
        if (msg != win32::WM_SIZE) return std::nullopt;
        ui::DestroyWindow(win32::GetParent(control.Hwnd()));
        return 0;
    }
};
struct PaintControl : controls::CustomControl {
    int &cPaint;
    bool &fDestroyed;
    bool fClose = false, fThrow = false;
    PaintControl(int &c, bool &f) : cPaint(c), fDestroyed(f) {}
    ~PaintControl() override { fDestroyed = true; }
    controls::ControlSize Measure(controls::ControlSize) const override { return {75, 35}; }
    void Paint(controls::ControlRef control, HDC hdc, RECT rc) override {
        Check(hdc != nullptr && rc.right == 120, "Custom paint context");
        ++cPaint;
        if (fClose) {
            ui::DestroyWindow(control.Hwnd());
            Check(!fDestroyed && !control.FAlive(), "Retained during paint destruction");
        }
        if (fThrow) StarsThrowError(starsErrorFile, 923);
    }
    std::optional<LRESULT> Message(controls::ControlRef, UINT msg, WPARAM, LPARAM) override {
        if (msg == win32::WM_GETDLGCODE) return win32::DLGC_WANTARROWS;
        if (msg == win32::WM_KEYDOWN) return 73;
        return std::nullopt;
    }
};
}

int main() {
    try {
        WNDCLASSA wc{};
        wc.lpfnWndProc = Owner; wc.lpszClassName = "CppControlOwner";
        Check(win32::RegisterClassA(&wc) != 0, "Register owner");
        const auto hwnd = ui::CreateWindowEx(0, wc.lpszClassName, "Controls", win32::WS_OVERLAPPEDWINDOW | win32::WS_VISIBLE,
            0, 0, 640, 480, nullptr, nullptr, nullptr, nullptr);
        Check(hwnd != nullptr, "Create owner");
        const auto hwndEdit = Child(hwnd, "EDIT", 1);
        win32::SetWindowLongPtrA(hwndEdit, win32::GWLP_USERDATA, 123);
        controls::TextEdit edit(hwnd, 1);
        Check(win32::GetWindowLongPtrA(hwndEdit, win32::GWLP_USERDATA) == 123, "Preserve user data");
        edit.SetText(std::string(900, 'a') + "é");
        Check(edit.Text().size() == 902, "Unbounded text read");
        std::array<char, 4> rgch{};
        edit.SetText("éé"); edit.CopyText(rgch);
        Check(std::string(rgch.data()) == "é", "Complete UTF-8 prefix");
        Reject<std::invalid_argument>([&] { edit.SetText(std::string_view("a\0b", 3)); });
        Reject<std::invalid_argument>([&] { edit.SetText("\xff"); });
        Reject<std::invalid_argument>([&] { edit.LimitBytes(0); });
        edit.SetText(""); edit.LimitBytes(3);
        ui::SendMessage(hwndEdit, win32::WM_CHAR, 'a', 0);
        ui::SendMessage(hwndEdit, win32::WM_CHAR, 'b', 0);
        ui::SendMessage(hwndEdit, win32::WM_CHAR, 'c', 0);
        ui::SendMessage(hwndEdit, win32::WM_CHAR, 'd', 0);
        Check(edit.Text() == "abc", "Input byte limit");
        edit.Select(0, -1);
        edit.Focus(); Check(win32::GetFocus() == hwndEdit, "Focus");
        edit.Enable(false); Check(!win32::IsWindowEnabled(hwndEdit), "Disable"); edit.Enable(true);
        edit.Show(false); Check(!win32::IsWindowVisible(hwndEdit), "Hide"); edit.Show(true);
        const auto hwndCheck = Child(hwnd, "BUTTON", 2, win32::BS_AUTO3STATE);
        controls::CheckBox check(hwndCheck);
        check.Check(true); Check(check.FChecked(), "Check box");
        check.SetState(controls::CheckState::mixed); Check(check.State() == controls::CheckState::mixed, "Three states");
        const auto hwndList = Child(hwnd, "LISTBOX", 3, win32::LBS_NOTIFY | win32::LBS_OWNERDRAWFIXED | win32::LBS_HASSTRINGS);
        controls::ListBox list(hwndList);
        Check(!list.Selection(), "Empty selection");
        Check(list.Add("alpha") == 0 && list.Add("étoile") == 1, "List append");
        list.Select(1); Check(list.Selection() == 1 && list.ItemText(1) == "étoile", "List selection and text");
        list.ScrollTo(0); list.Select(std::nullopt); Check(!list.Selection(), "Clear selection");
        Check(!list.Select(50), "Invalid selection reports failure");
        Reject<std::out_of_range>([&] { list.ItemText(-1); });
        const auto hwndCombo = Child(hwnd, "COMBOBOX", 4, win32::CBS_DROPDOWNLIST);
        controls::ComboBox combo(hwndCombo);
        combo.Add("one"); combo.Add("three"); combo.Insert(1, "two");
        Check(combo.Count() == 3 && combo.ItemText(1) == "two", "Combo insert");
        combo.Remove(0); combo.Select(1); Check(combo.Selection() == 1 && combo.ItemText(1) == "three", "Combo remove");
        combo.Select(std::nullopt); Check(!combo.Selection(), "Combo no selection");

        lpRouter = std::make_unique<controls::EventRouter>();
        int cChanged = 0, cDraw = 0, cEdited = 0, cClicked = 0;
        lpRouter->OnTextChanged(edit, [&] { ++cEdited; return 0; });
        lpRouter->OnClick(check, [&] { ++cClicked; return 0; });
        edit.SetText(""); edit.Focus();
        ui::SendMessage(hwndEdit, win32::WM_CHAR, 'z', 0);
        Check(cEdited > 0 && edit.Text() == "z", "Typed edit event");
        check.Focus();
        ui::SendMessage(hwndCheck, win32::WM_KEYDOWN, win32::VK_SPACE, 0);
        ui::SendMessage(hwndCheck, win32::WM_KEYUP, win32::VK_SPACE, 0);
        Check(cClicked == 1, "Keyboard button activation");
        lpRouter->OnSelectionChanged(combo, [&] { ++cChanged; return 0; });
        combo.Select(0); Check(cChanged == 0, "Programmatic selection stays silent");
        const auto cBefore = cLegacy;
        ui::SendMessage(hwnd, win32::WM_COMMAND, win32::MAKEWPARAM(4, win32::CBN_SELCHANGE), reinterpret_cast<LPARAM>(hwndCombo));
        Check(cChanged == 1 && cLegacy == cBefore, "Handled zero result");
        ui::SendMessage(hwnd, win32::WM_COMMAND, win32::MAKEWPARAM(4, win32::CBN_SELCHANGE), 0);
        ui::SendMessage(hwnd, win32::WM_COMMAND, win32::MAKEWPARAM(9, win32::CBN_SELCHANGE), reinterpret_cast<LPARAM>(hwndCombo));
        Check(cChanged == 1 && cLegacy == cBefore + 2, "Menu and mismatched source fall through");
        lpRouter->OnDraw(list, [&](const DRAWITEMSTRUCT &draw) { Check(draw.hwndItem == hwndList, "Drawing source"); ++cDraw; });
        list.Invalidate(); ui::UpdateWindow(hwndList);
        Check(cDraw > 0, "Real owner draw");
        lpRouter->OnNotify(combo, 876, [](const NMHDR &) { return 42; });
        NMHDR header{hwndCombo, 4, 876};
        Check(ui::SendMessage(hwnd, win32::WM_NOTIFY, 4, reinterpret_cast<LPARAM>(&header)) == 42, "Notify result");

        controls::FixedLayout layout({{{edit, {120, 20}, {}}, {10, 15, 130, 35}},
                                      {{combo, {140, 25}, {}}, {10, 45, 150, 70}}});
        const auto size = layout.Measure({1000, 1000});
        Check(size.dx == 150 && size.dy == 70, "Layout measurement");
        edit.Focus();
        layout.Arrange({5, 7, 300, 200});
        const auto rc = edit.Bounds();
        Check(rc.left == 15 && rc.top == 22 && rc.right == 135 && rc.bottom == 42, "Parent-relative arrangement");
        Check(win32::GetFocus() == hwndEdit, "Layout preserves focus");
        Reject<std::invalid_argument>([&] { edit.Arrange({5, 0, 4, 20}); });

        for (int i = 0; i != 2; ++i) {
            int cPaint = 0;
            bool fDestroyed = false;
            const auto hwndCustom = Child(hwnd, "STATIC", 10 + i);
            controls::ControlRef custom(hwndCustom);
            auto lpPaint = std::make_shared<PaintControl>(cPaint, fDestroyed);
            lpPaint->fClose = true; lpPaint->fThrow = i == 1;
            custom.SetCustom(lpPaint); lpPaint.reset();
            Check(ui::SendMessage(hwndCustom, win32::WM_GETDLGCODE, 0, 0) == win32::DLGC_WANTARROWS, "Custom input");
            Check(ui::SendMessage(hwndCustom, win32::WM_KEYDOWN, win32::VK_RETURN, 0) == 73, "Custom key");
            custom.Invalidate();
            try { ui::UpdateWindow(hwndCustom); Check(i == 0, "Paint error rethrow"); }
            catch (const StarsError &error) { Check(i == 1 && error.ids == 923, "Paint error value"); }
            Check(cPaint == 1 && fDestroyed && !custom.FAlive() && !FStarsErrorPending(), "Custom cleanup");
        }

        {
            const controls::Label label(Child(hwnd, "STATIC", 30));
            label.SetText("A long label with several words to wrap and é");
            const auto wide = label.Measure({500, 200});
            const auto narrow = label.Measure({70, 200});
            Check(narrow.dy > wide.dy && narrow.dx <= 100, "Label wraps using real font metrics");
            label.SetAlignment(controls::Alignment::center); label.Wrap(false);
            Check((win32::GetWindowLongPtrA(label.Hwnd(), win32::GWL_STYLE) & 0x1f) == win32::SS_CENTER, "Label alignment style");
            Check(label.Measure({70, 200}).dy == wide.dy, "Single line label");
            label.Wrap(true);
            {
                int cPaint = 0;
                bool fDestroyed = false;
                const controls::ControlRef game(Child(hwnd, "STATIC", 50));
                game.SetCustom(std::make_shared<PaintControl>(cPaint, fDestroyed));
                const controls::StackLayout mixed(controls::Axis::horizontal, {{game, {}, {}}, label.Item()}, 6);
                Check(mixed.Measure({500, 200}).dx >= 81, "Custom and text measurements compose");
                mixed.Arrange({0, 0, 500, 60});
                Check(game.Bounds().right == 75, "Custom preferred width participates in layout");
                ui::DestroyWindow(game.Hwnd());
                Check(fDestroyed, "Measured custom control releases state");
            }
            const controls::GroupBox group(Child(hwnd, "BUTTON", 31, win32::BS_GROUPBOX));
            group.SetText("Group"); group.Arrange({10, 10, 210, 110});
            Check(group.ContentBounds().top > 10 && group.ContentBounds().left > 10, "Group title inset");

            controls::LayoutItem first{edit, {40, 20}, {}}, second{combo, {40, 20}, {}};
            first.minimum = {20, 10}; first.maximum = {60, 25}; first.stretch = 1;
            second.minimum = {20, 10}; second.stretch = 1;
            controls::StackLayout row(controls::Axis::horizontal, {first, second}, 10);
            row.Arrange({0, 0, 200, 30});
            Check(edit.Bounds().right == 60 && combo.Bounds().left == 70 && combo.Bounds().right == 200, "Weighted stretch respects maximum");
            row.Arrange({0, 0, 30, 30});
            Check(edit.Bounds().right == 20 && combo.Bounds().left == 30 && combo.Bounds().right == 50, "Minimum overflow is explicit");
            second.fCollapseHidden = true; combo.Show(false);
            controls::StackLayout collapsed(controls::Axis::horizontal, {first, second}, 10);
            Check(collapsed.Measure({200, 30}).dx == 40, "Hidden child collapses without gap");
            combo.Show(true);
            const auto grid = std::make_shared<controls::GridLayout>(
                std::vector<controls::GridTrack>{{20, 1}, {20, 1}}, std::vector<controls::GridTrack>{{20, 0}, {20, 1}},
                std::vector<controls::GridCell>{{first, 0, 0}, {second, 1, 1}}, 5);
            grid->Arrange({10, 10, 215, 115});
            Check(edit.Bounds().left == 10 && combo.Bounds().right == 215 && combo.Bounds().top == 65, "Grid track placement");
            Reject<std::out_of_range>([&] { controls::GridLayout bad({{0, 0}}, {{0, 0}}, {{first, 2, 0}}); });
            first.minimum = {50, 0}; first.maximum = {40, 20};
            Reject<std::invalid_argument>([&] { first.Measure({100, 100}); });
            const controls::Panel panel(Child(hwnd, "STATIC", 32));
            const controls::TextEdit inner(Child(panel.Hwnd(), "EDIT", 33));
            panel.ForwardEvents();
            lpRouter->OnTextChanged(inner, [&] { ++cEdited; return 0; });
            const auto editsBefore = cEdited;
            inner.Focus(); ui::SendMessage(inner.Hwnd(), win32::WM_CHAR, 'q', 0);
            Check(cEdited == editsBefore + 1, "Nested panel forwards original source");
            controls::LayoutItem fill{inner, {30, 20}, {}}; fill.stretch = 1;
            panel.SetLayout(std::make_shared<controls::StackLayout>(controls::Axis::vertical, std::vector<controls::LayoutItem>{fill}));
            panel.Arrange({0, 0, 180, 140});
            Check(inner.Bounds().right == 180 && inner.Bounds().bottom == 140, "Panel reflows on resize");

            const controls::RadioButton radioA(Child(hwnd, "BUTTON", 34, win32::BS_AUTORADIOBUTTON | win32::WS_GROUP));
            const controls::RadioButton radioB(Child(hwnd, "BUTTON", 35, win32::BS_AUTORADIOBUTTON));
            const controls::RadioGroup radios(hwnd, 34, 35);
            radios.Select(1); Check(radios.Selection() == 1 && !radioA.FChecked(), "Radio exclusivity");
            radios.Select(std::nullopt); Check(!radios.Selection(), "Radio clear");
            Reject<std::out_of_range>([&] { radios.Select(2); });
            radioB.Focus();
            ui::SendMessage(radioB.Hwnd(), win32::WM_KEYDOWN, win32::VK_SPACE, 0);
            ui::SendMessage(radioB.Hwnd(), win32::WM_KEYUP, win32::VK_SPACE, 0);
            Check(radios.Selection() == 1 && !radioA.FChecked(), "Radio keyboard selection");
            const controls::NumericEdit number(Child(hwnd, "EDIT", 36));
            number.SetValue(99); Check(number.Step(5, 0, 100) && number.Text() == "100", "Numeric step clamps");
            number.EnableArrowSteps(0, 100, 5);
            ui::SendMessage(number.Hwnd(), win32::WM_KEYDOWN, win32::VK_DOWN, 0);
            Check(number.Text() == "95", "Numeric keyboard step");
            number.SetText("-"); Check(number.Read(0, 100).status == controls::NumberStatus::incomplete && !number.Step(1, 0, 100), "Partial text preserved");
            number.SetText("99x"); Check(number.Read(0, 100).status == controls::NumberStatus::invalid, "Numeric suffix rejected");
            number.SetText("999999999999999"); Check(number.Read(0, 100).status == controls::NumberStatus::overflow, "Numeric overflow");
            number.SetText("101"); Check(number.Read(0, 100).status == controls::NumberStatus::outOfRange, "Numeric range");
            number.SetText("+42"); Check(number.Read(0, 100).value == 42, "Numeric plus sign");
            number.SetText(""); Check(number.Read(0, 100).status == controls::NumberStatus::empty, "Numeric empty");

            const controls::ScrollPanel viewport(Child(hwnd, "STATIC", 37, win32::WS_CLIPCHILDREN));
            const controls::ControlRef content(Child(viewport.Hwnd(), "STATIC", 38));
            viewport.Arrange({0, 0, 200, 150}); viewport.SetContent(content);
            viewport.Fit({500, 400}, {10000, 10000});
            RECT client{}; win32::GetClientRect(viewport.Hwnd(), &client);
            Check(viewport.Position().x == 500 - client.right && viewport.Position().y == 400 - client.bottom, "Scroll clamps to viewport");
            Check(content.Bounds().left == -viewport.Position().x, "Scroll content translation");
            viewport.EnsureVisible({0, 0, 10, 10}); Check(viewport.Position().x == 0 && viewport.Position().y == 0, "Ensure visible");
            ui::SendMessage(viewport.Hwnd(), win32::WM_KEYDOWN, win32::VK_NEXT, 0);
            Check(viewport.Position().y > 0, "Scroll keyboard paging");
            viewport.Fit({10, 10}, {999, 999});
            Check(viewport.Position().x == 0 && viewport.Position().y == 0 && content.Bounds().right == 200, "Content shrink removes both bars");

            const auto tabs = controls::TabControl::Create(hwnd, 39, {0, 0, 300, 26});
            controls::TabPages pages(tabs);
            const controls::Panel pageA(Child(hwnd, "STATIC", 40)), pageB(Child(hwnd, "STATIC", 41));
            const controls::TextEdit pageEdit(Child(pageA.Hwnd(), "EDIT", 42));
            pages.Add("One", pageA); pages.Add("Deux é", pageB);
            Check(tabs.Count() == 2 && tabs.Selection() == 0, "Tab insertion");
            pageEdit.Focus(); pages.Select(1);
            Check(!(win32::GetWindowLongPtrA(pageA.Hwnd(), win32::GWL_STYLE) & win32::WS_VISIBLE) && win32::GetFocus() == tabs.Hwnd(), "Switch hides page and retains usable focus");
            pages.Select(0); pageEdit.Focus(); pages.Select(1); pages.Select(0);
            Check(win32::GetFocus() == tabs.Hwnd() || win32::GetFocus() == pageEdit.Hwnd(), "Tab focus remains on active page or strip");
            pages.Arrange({10, 50, 400, 300}); Check(pageB.Bounds().right == 400, "Hidden page resize");
            pages.Select(0); pageEdit.Focus();
            pages.Remove(0); Check(win32::GetFocus() == tabs.Hwnd(), "Removed page releases focus"); Check(tabs.Count() == 1 && tabs.Selection() == 0, "Remove selected page");
            pages.Remove(0); Check(tabs.Count() == 0 && !tabs.Selection(), "Remove last page");
            Check(!tabs.Select(0), "Empty tab selection rejected");
            tabs.Insert(0, "A"); tabs.Insert(1, "B"); tabs.Select(0);
            tabs.Focus(); ui::SendMessage(tabs.Hwnd(), win32::WM_KEYDOWN, win32::VK_RIGHT, 0);
            Check(tabs.Selection() == 1, "Native tab keyboard navigation"); tabs.Clear();
        }

        {
            const auto panel = controls::Panel::Create(hwnd, 60, {0, 0, 200, 100});
            const controls::ControlRef custom(Child(panel.Hwnd(), "STATIC", 61));
            const controls::TextEdit sibling(Child(panel.Hwnd(), "EDIT", 62));
            custom.SetCustom(std::make_shared<CloseOnSize>());
            panel.SetLayout(std::make_shared<controls::StackLayout>(controls::Axis::horizontal,
                std::vector<controls::LayoutItem>{{custom, {35, 20}, {}}, {sibling, {35, 20}, {}}}));
            Check(!panel.FAlive() && !custom.FAlive() && !sibling.FAlive(), "Layout survives parent destruction during child resize");
        }

        lpRouter = std::make_unique<controls::EventRouter>();
        lpRouter->OnClick(check, [&] {
            lpRouter.reset();
            ui::DestroyWindow(hwnd);
            Check(!edit.FAlive() && !list.FAlive() && !check.FAlive(), "Parent teardown expires references");
            return 99;
        });
        Check(ui::SendMessage(hwnd, win32::WM_COMMAND, win32::MAKEWPARAM(2, win32::BN_CLICKED), reinterpret_cast<LPARAM>(hwndCheck)) == 99,
              "Callback retains binding through router and window destruction");
        Reject<std::logic_error>([&] { edit.Text(); });
        Reject<std::logic_error>([&] { list.Add("dead"); });
        Check(!controls::ControlRef{}.FAlive(), "Empty reference");
        const auto hwndSilent = ui::CreateWindowEx(0, wc.lpszClassName, "Silent teardown", win32::WS_OVERLAPPEDWINDOW,
            0, 0, 200, 150, nullptr, nullptr, nullptr, nullptr);
        controls::ControlRef silent(Child(hwndSilent, "STATIC", 20));
        int cSilentPaint = 0;
        bool fSilentDestroyed = false;
        silent.SetCustom(std::make_shared<PaintControl>(cSilentPaint, fSilentDestroyed));
        const auto weakEvents = std::weak_ptr<controls::EventRouter>(silent.Events());
        StarsCompatProcessExit();
        Check(!silent.FAlive() && fSilentDestroyed && weakEvents.expired() && cSilentPaint == 0, "Silent shutdown releases all bindings");
        Check(win32::RegisterClassA(&wc) != 0, "Restart runtime");
        const auto hwndRestart = ui::CreateWindowEx(0, wc.lpszClassName, "Restart", win32::WS_OVERLAPPEDWINDOW,
            0, 0, 200, 150, nullptr, nullptr, nullptr, nullptr);
        Check(hwndRestart != nullptr && !silent.FAlive(), "Expired reference cannot alias restarted windows");
        StarsCompatShutdown();
        std::puts("C++ controls: UTF-8, selection, events, custom painting, layout and reentrant lifetime passed");
        return 0;
    } catch (const std::exception &error) {
        std::fprintf(stderr, "%s\n", error.what());
        return 1;
    }
}
