#ifndef STARS_CONTROLS_H
#define STARS_CONTROLS_H
#include "windows.h"
#include "commctrl.h"
#ifndef STARS_MODULE_INTERFACE
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>
#endif

namespace controls {
struct ControlState;
class CustomControl;
class EventRouter;
class Layout;
struct ControlSize;

// References borrow parent-owned windows. All operations belong on the UI
// thread. A reference stays expired even if a later window reuses its handle.
class ControlRef {
    std::weak_ptr<ControlState> lpState;
protected:
    HWND HwndRequired() const;
public:
    ControlRef() = default;
    explicit ControlRef(HWND hwnd);
    ControlRef(HWND hwndParent, int id);
    HWND Hwnd() const noexcept;
    bool FAlive() const noexcept;
    void Enable(bool fEnable) const;
    void Show(bool fShow) const;
    void Focus() const;
    void Invalidate(bool fErase = true) const;
    RECT Bounds() const;
    void Arrange(RECT rc) const;
    void SetText(std::string_view sz) const;
    std::string Text() const;
    void CopyText(std::span<char> rgch) const;
    void SetCustom(std::shared_ptr<CustomControl> lpCustom) const;
    std::shared_ptr<EventRouter> Events() const;
    ControlSize MeasureText(int dxAvailable, bool fWrap = false) const;
    ControlSize Measure(ControlSize available) const;
};
class Button : public ControlRef {
public:
    using ControlRef::ControlRef;
};
enum class CheckState : std::uint8_t { unchecked, checked, mixed };
class CheckBox : public Button {
public:
    using Button::Button;
    CheckState State() const;
    void SetState(CheckState md) const;
    bool FChecked() const;
    void Check(bool fChecked) const;
};
class TextEdit : public ControlRef {
public:
    using ControlRef::ControlRef;
    void LimitBytes(int cch) const;
    void Select(int ichFirst, int ichLast) const;
};
class ListBox : public ControlRef {
public:
    using ControlRef::ControlRef;
    int Add(std::string_view sz) const;
    void Clear() const;
    int Count() const;
    std::optional<int> Selection() const;
    bool Select(std::optional<int> i) const;
    void ScrollTo(int i) const;
    std::string ItemText(int i) const;
};
class ComboBox : public ControlRef {
public:
    using ControlRef::ControlRef;
    int Add(std::string_view sz) const;
    void Clear() const;
    int Count() const;
    std::optional<int> Selection() const;
    bool Select(std::optional<int> i) const;
    void Remove(int i) const;
    int Insert(int i, std::string_view sz) const;
    std::string ItemText(int i) const;
};

// Route from the original parent procedure. An engaged result (including
// zero) means handled. Notifications retain their synchronous Win32 ordering.
// A router owns its connections; callbacks may destroy the router or window.
class EventRouter {
    struct Binding;
    std::vector<std::shared_ptr<Binding>> rgBinding;
public:
    using CommandHandler = std::function<LRESULT()>;
    using DrawHandler = std::function<void(const DRAWITEMSTRUCT &)>;
    using NotifyHandler = std::function<LRESULT(const NMHDR &)>;
    EventRouter() = default;
    EventRouter(const EventRouter &) = delete;
    EventRouter &operator=(const EventRouter &) = delete;
    void OnCommand(ControlRef control, unsigned code, CommandHandler fn);
    void OnClick(Button control, CommandHandler fn);
    void OnTextChanged(TextEdit control, CommandHandler fn);
    void OnSelectionChanged(ListBox control, CommandHandler fn);
    void OnSelectionChanged(ComboBox control, CommandHandler fn);
    void OnDraw(ControlRef control, DrawHandler fn);
    void OnNotify(ControlRef control, unsigned code, NotifyHandler fn);
    std::optional<LRESULT> Route(UINT msg, WPARAM w, LPARAM l) const;
};
std::optional<LRESULT> RouteEvents(HWND hwndParent, UINT msg, WPARAM w, LPARAM l);

struct ControlSize { int dx = 0; int dy = 0; };
// Existing drawing can move here independently of its window registration.
// The host retains the object through dispatch, including nested destruction.
class CustomControl {
public:
    virtual ~CustomControl() = default;
    virtual void Paint(ControlRef control, HDC hdc, RECT rc) = 0;
    virtual std::optional<LRESULT> Message(ControlRef control, UINT msg, WPARAM w, LPARAM l);
    virtual ControlSize Measure(ControlSize available) const;
};

// Layout uses parent-client coordinates, just like existing MoveWindow calls.
// A zero preferred size delegates to a custom control's measurement or the
// attached window's existing bounds. Labels supply a text measurement callback.
struct LayoutItem {
    ControlRef control;
    ControlSize preferred;
    std::function<ControlSize(ControlSize)> fnMeasure;
    std::shared_ptr<Layout> lpLayout = {};
    ControlSize minimum = {};
    ControlSize maximum = {0x3fffffff, 0x3fffffff};
    int stretch = 0;
    bool fCollapseHidden = false;
    ControlSize Measure(ControlSize available) const;
    void Arrange(RECT rc) const;
};
class Layout {
public:
    virtual ~Layout() = default;
    virtual ControlSize Measure(ControlSize available) const = 0;
    virtual void Arrange(RECT rc) const = 0;
};
struct FixedLayoutItem { LayoutItem item; RECT rc; };
// A migration layout preserves existing rectangles alongside stack/grid layouts.
class FixedLayout : public Layout {
    std::vector<FixedLayoutItem> rgItem;
public:
    explicit FixedLayout(std::vector<FixedLayoutItem> rg);
    ControlSize Measure(ControlSize available) const override;
    void Arrange(RECT rc) const override;
};

enum class Axis { horizontal, vertical };
enum class Alignment { start, center, end, stretch };
struct Insets { int left = 0, top = 0, right = 0, bottom = 0; };
class Label : public ControlRef {
public:
    using ControlRef::ControlRef;
    void SetAlignment(Alignment alignment) const;
    void Wrap(bool fWrap) const;
    ControlSize Measure(ControlSize available) const;
    LayoutItem Item() const;
};
class Panel : public ControlRef {
public:
    using ControlRef::ControlRef;
    static Panel Create(HWND hwndParent, int id, RECT rc);
    // Existing windows remain parent-owned. Child notifications can be forwarded
    // to the original dialog without changing their source handle or ID.
    void SetLayout(std::shared_ptr<Layout> lpLayout) const;
    void Reflow() const;
    void ForwardEvents(bool fForward = true) const;
};
class GroupBox : public Button {
public:
    using Button::Button;
    static GroupBox Create(HWND hwndParent, int id, RECT rc, std::string_view title);
    RECT ContentBounds(Insets padding = {8, 4, 8, 8}) const;
};
class StackLayout : public Layout {
    Axis axis;
    std::vector<LayoutItem> rgItem;
    int gap;
    Insets padding;
    Alignment alignment;
public:
    StackLayout(Axis axis, std::vector<LayoutItem> rg, int gap = 0,
                Insets padding = {}, Alignment alignment = Alignment::stretch);
    ControlSize Measure(ControlSize available) const override;
    void Arrange(RECT rc) const override;
};
struct GridCell { LayoutItem item; int row = 0, column = 0; };
struct GridTrack { int minimum = 0, stretch = 0; };
class GridLayout : public Layout {
    std::vector<GridTrack> rgRow, rgColumn;
    std::vector<GridCell> rgCell;
    int gap;
    Insets padding;
public:
    GridLayout(std::vector<GridTrack> rows, std::vector<GridTrack> columns,
               std::vector<GridCell> cells, int gap = 0, Insets padding = {});
    ControlSize Measure(ControlSize available) const override;
    void Arrange(RECT rc) const override;
};
class RadioButton : public CheckBox {
public:
    using CheckBox::CheckBox;
};
class RadioGroup {
    std::vector<RadioButton> rgButton;
public:
    RadioGroup(HWND hwndParent, int idFirst, int idLast);
    explicit RadioGroup(std::vector<RadioButton> rg);
    std::optional<int> Selection() const;
    void Select(std::optional<int> i) const;
};
enum class NumberStatus { valid, empty, incomplete, invalid, overflow, outOfRange };
struct NumberResult { NumberStatus status; int value = 0; };
class NumericEdit : public TextEdit {
public:
    using TextEdit::TextEdit;
    NumberResult Read(int minimum, int maximum) const;
    void SetValue(int value) const;
    // Returns false for invalid text; leaves it intact for caller feedback.
    bool Step(int delta, int minimum, int maximum) const;
    void EnableArrowSteps(int minimum, int maximum, int step = 1) const;
    static NumberResult Parse(std::string_view sz, int minimum, int maximum);
};
class ScrollBar : public ControlRef {
    int axis = win32::SB_CTL;
public:
    explicit ScrollBar(HWND hwnd, int axis = win32::SB_CTL);
    void SetRange(int minimum, int maximum, unsigned page, int position, bool fRedraw = true) const;
    int Position() const;
    void SetPosition(int position, bool fRedraw = true) const;
    int TrackPosition() const;
};
class ScrollPanel : public Panel {
public:
    using Panel::Panel;
    void SetContent(ControlRef content, bool fHandleInput = true) const;
    void Fit(ControlSize content, POINT position) const;
    void ScrollTo(POINT position) const;
    POINT Position() const;
    void EnsureVisible(RECT rcContent) const;
};
class TabControl : public ControlRef {
public:
    using ControlRef::ControlRef;
    static TabControl Create(HWND hwndParent, int id, RECT rc);
    int Count() const;
    int Insert(int i, std::string_view text) const;
    void Remove(int i) const;
    void Clear() const;
    std::optional<int> Selection() const;
    bool Select(int i) const;
};
// Pages are siblings of the tab strip; their windows stay parent-owned.
class TabPages {
    TabControl tabs;
    std::vector<ControlRef> rgPage;
    std::vector<ControlRef> rgFocus;
    std::optional<int> iActive;
public:
    explicit TabPages(TabControl tabs);
    void Add(std::string_view title, ControlRef page);
    void Remove(int i);
    void Select(int i);
    void Sync();
    void Arrange(RECT rcPages) const;
};
}
#endif
