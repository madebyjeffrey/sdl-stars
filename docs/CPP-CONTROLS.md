# C++ desktop controls

`stars.controls` supplies parent-owned control references, typed operations,
notification routing, custom drawing and a layout seam. Its implementation is
`stars_controls`, linked by `stars_ui`. It imports the wrapper and encoding
facilities without depending on game records. The host remains independent.

New control-layer types use PascalCase: `Button`, `CheckBox`, `TextEdit`,
`ComboBox`, `ListBox`, `ControlRef`, `CustomControl` and `EventRouter`.

The [controls and layout goal](CPP-CONTROLS-GOAL.md) tracks the next additions,
production migrations and verification gates.

```cpp
#include <string>
import stars.controls;

controls::TextEdit name(hwnd, IDC_EDIT1);
name.LimitBytes(31);
name.SetText("Étoile");
std::string szName = name.Text();
```

## Lifetime and errors

All operations run on the UI thread. `ControlRef(hwnd)` attaches to an existing
window; `ControlRef(hwndParent, id)` attaches to an existing resource child.
Neither owns or destroys the window. Missing children produce empty references;
operations on empty/expired references throw `std::logic_error`. `FAlive()` and
`Hwnd()` allow callers to check optional controls. A reference never rebinds to
a new window with the same ID or recycled handle.

The wrapper owns one opaque C++ binding independently of `GWLP_USERDATA` and
dialog data. The control adapter subclasses the current procedure once and
forwards unhandled messages. Existing subclasses must continue forwarding and
must not replace the adapter without chaining it. The subclass stays installed
until window destruction; dropping a temporary reference does not uninstall it.
The binding releases custom state and event handlers on normal destruction and
silent process exit. Active dispatch retains the state it needs while a handler
destroys its window or router. Game/session references captured by custom
controls must outlive their windows, as with the existing window procedures.

The `StarsCompatControlBinding` slot is reserved for this adapter. Other wrapper
consumers must not store unrelated objects there. C++ references are weak; no
global control registry retains dead windows or game state.

Operations that can invoke callbacks use the existing `ui::` error-delivery
calls. Validation errors use standard C++ exceptions; game errors retain the
existing `StarsError` capture/rethrow rules. Win32 callbacks do not gain a
second exception mechanism.

## Standard controls

`Button`, `CheckBox`, `TextEdit`, `ComboBox` and `ListBox` attach to matching
existing controls. They preserve the underlying styles, focus/tab behaviour,
font, sorting and notification ordering. `ListBox` currently supports single
selection and string items; owner drawing requires `LBS_HASSTRINGS`. Combo
string operations similarly require string storage. Multi-selection and
data-only owner-drawn items need separate typed operations before migration.

Text setters accept UTF-8 string views, reject malformed text/embedded NUL, and
borrow input only for the call. `Text()` returns owned text without a fixed
256-byte buffer; `CopyText(span)` writes a complete UTF-8 prefix. `LimitBytes`
retains the edit control's positive byte-limit contract (including its existing
distinction between typing and programmatic text replacement).

`Selection()` returns `std::optional<int>`; `Select(std::nullopt)` clears it.
Selection returns success/failure instead of exposing `LB_ERR`/`CB_ERR`, and
preserves the control's clearing behaviour when a saved index is absent from a
filtered list. Item-text reads reject invalid indices. Setters
retain the underlying control's notification semantics: selecting an item in
code does not synthesize a user-selection event.

## Events and custom drawing

A parent can own an event router through `ControlRef(hwnd).Events()`. Register
`OnClick`, `OnTextChanged`, `OnSelectionChanged`, `OnDraw` or `OnNotify` handlers.
`OnCommand` remains an escape hatch for other existing notification codes.
Connections belong to the router. Register once during initialization, and
route from the original parent procedure:

```cpp
if (const auto result = controls::RouteEvents(hwnd, message, wParam, lParam))
    return *result;
```

An engaged optional is handled, including a zero result. A dialog's handlers
must still follow its dialog-procedure result conventions; notifications that
use `DWLP_MSGRESULT` must set it as usual. Raw menu/accelerator commands without
a source window fall through. Original handlers can continue accepting legacy
synthetic commands. Each source/code pair should have one handler; the first
registered match handles the notification. Draw/notify payloads are borrowed
only for the synchronous callback and must not be retained.

`CustomControl` supplies `Paint`, `Message` and `Measure`. Attach an instance
with `SetCustom(std::make_shared<...>())`. It can attach to an existing game
window class or a standard static child. The host scopes BeginPaint/EndPaint
and retains the custom object through painting and nested destruction. Return
`std::nullopt` from `Message` to continue the original window procedure. Creation
and destruction stay with that original procedure. Pointer, keyboard, focus,
capture and cursor messages can migrate independently through `Message`.

## Layout migration

`LayoutItem` separates a preferred/content-measured size from `Arrange(rect)`;
`Layout` provides the same two operations for a collection. Coordinates are
parent-client coordinates, in the wrapper's existing logical pixels. Layout
does not activate windows or alter tab/z order. Hidden controls remain part of
a fixed layout unless the caller omits them.

`FixedLayout` preserves existing relative rectangles. `StackLayout` arranges
horizontal or vertical rows with padding, gaps, cross-axis alignment and stretch
weights. `GridLayout` measures columns, then measures rows at their allocated
column widths. Cells occupy one row/column; spanning is not currently exposed.
Both support nested layouts, minimum/maximum sizes and deterministic allocation.
Children shrink towards their explicit minima; below that extent they overflow
for an owning viewport to clip/scroll. Hidden children reserve space unless
`fCollapseHidden` is set. Maximum-limited children leave unused space when no
other child can grow. Remainder pixels are allocated in child order.

`LayoutItem` uses an explicit measurement callback, a nested layout, an explicit
preferred size, or (when that size is zero) the control's custom `Measure`/
current window size. `Label::Item()` supplies font-aware text measurement.
Layouts snapshot their children and options before invoking callbacks.
`Panel::SetLayout` keeps the layout with its window and reflows on `WM_SIZE`;
recursive resize notifications do not reenter the same arrangement.
The existing wrapper's logical pixel/font scaling remains authoritative.

```cpp
const auto panel = controls::Panel::Create(parent, idPanel, rcPanel);
controls::LayoutItem input{controls::TextEdit(editWindow), {140, 22}, {}};
input.minimum = {60, 22};
input.stretch = 1;
panel.SetLayout(std::make_shared<controls::StackLayout>(
    controls::Axis::horizontal,
    std::vector<controls::LayoutItem>{controls::Label(labelWindow).Item(), input},
    8, controls::Insets{8, 8, 8, 8}));
```

The example's label/edit windows must already be children of `panel`; attaching
references or layouts never reparents a window. Nested layout objects without a
window arrange items in the same parent coordinate system.

## Additional controls

- `Label`: current-font measurement, left/center/right alignment and wrapping.
  Empty/long/UTF-8 text goes through the existing renderer and text service.
- `Panel`: borrowed container reference, optional parent-owned layout, and
  explicit `ForwardEvents`. `Create` makes a child container with forwarding
  enabled. Command/draw/notify forwarding retains the original source ID/handle.
  `WS_EX_CONTROLPARENT` lets dialog Tab navigation visit nested descendants;
  disabled/hidden containers are skipped. Existing custom container procedures
  should opt into forwarding only if they do not already handle those events.
- `GroupBox`: visual frame and title; `ContentBounds` returns an inset rectangle
  in its parent's coordinates. Children remain siblings, as in resource dialogs.
- `RadioButton` / `RadioGroup`: exclusive programmatic selection, optional empty
  selection and index validation. Groups preserve native user-input behaviour.
- `NumericEdit`: `Read`/`Parse` distinguish valid, empty, incomplete, invalid,
  overflow and out-of-range input. `SetValue` formats an integer; `Step` clamps
  valid values without changing invalid text. `EnableArrowSteps` opts into
  up/down stepping. Callers own validation messages and commit/cancel policy;
  no new range is imposed on gameplay. Cargo entry reuses `Parse` through its
  existing UI service and retains its historical decimal-prefix fallback.
- `ScrollBar`: typed range/page/position operations for native bars or scrollbar
  controls. `ScrollPanel` owns only borrowed content references: attach a direct
  child with `SetContent`, call `Fit` with its measured content extent, then use
  `ScrollTo` or `EnsureVisible`. Fitting starts from the full viewport so both
  bars can disappear; content is clipped by the owning child window. Automatic
  input handles line/page/thumb, arrows, home/end and wheel movement. Passing
  `false` to `SetContent` leaves input to an existing game procedure. Resize
  automatically refits in automatic-input mode. Focused descendants can be
  revealed with `EnsureVisible` using content coordinates.
- `TabControl`: attaches to an existing wrapper tab class or creates one with
  `Create`. Insert/remove/clear/count/selection retain native notification rules;
  programmatic changes remain silent. The wrapper retains its historical
  index-based selection on insertion. `TabPages` starts with an empty strip,
  accepts distinct sibling page windows, hides inactive pages and remembers
  eligible focus. Call `Sync` on `TCN_SELCHANGE` and `Arrange` when the page area
  changes. Pages are never destroyed by removing a tab. Changing pages while
  focus is on the strip keeps it there for arrow-key navigation. Attach a
  `Panel` layout or `ScrollPanel` to each page as needed. Do not mutate the
  underlying strip independently after handing it to `TabPages`.

Window creation and styles remain SDL-backed; there is no separate native Win32
backend. The new style setters support static text formatting, clipping flags
and control-parent traversal, not arbitrary native frame-style mutation.

## Migrated consumers and shared-work handoff

- `RelationsDlg`, `NewPlanNameDlg` and `BattlePlansDlg`: typed list, combo,
  checkbox, text and enabled-state operations; original command entry points.
  Relations now uses `GroupBox` and `RadioGroup`. The name dialog uses `Label`,
  `Panel` and nested grid/stack layouts.
- `ResearchDlg`: typed radio-group initialization.
- `ChangeTransportAmount`: shared numeric parsing, retaining the original
  UI-service boundary, prefix fallback and range/feedback behaviour.
- `RefitPlanetPane`: delegates viewport/bar fitting and content positioning to
  `ScrollPanel`; game-specific wheel increments and tile state remain local.
- `ProductionDlg`: the two existing owner-drawn production lists use parent-owned
  event connections and the existing production renderer.
- `BrowserWndProc`: the technology-browser custom control delegates painting and
  interaction to `TechnologyBrowserControl`, preserving the original registered procedure.

Battle Lab remains owned by the concurrent chat, per the user's coordination
instruction. This change does not edit its source, resources, tests or CMake
file. Its target already receives `stars_controls` through `stars_desktop`.
To adopt it, import `stars.controls`, replace local text/list/combo helpers,
route notifications from the original procedures, and attach a `CustomControl`
to fleet cells during creation. Keep `LABUI` alive through child destruction.
There is no requirement to change experiment data or tactic behaviour.
`TabControl` and `TabPages` are ready for its existing tab strip. No other
production tab consumer exists in this checkout; the control tests exercise
pages without changing another screen's navigation solely to introduce tabs.

## Verification

`cpp_controls_contract` exercises real SDL-backed controls: UTF-8 reads and
limits, selection, three-state checks, source-aware event routing, owner drawing,
notify results, geometry, nested destruction, custom paint failures, silent
shutdown and runtime restart. Existing battle, production, browser, client and
tutorial tests cover migrated workflows. Native regression baselines must
remain unchanged. Windows and Linux execution require their own runs.

The dedicated `cpp_game_controls_contract` opens the actual technology browser,
paints it, advances to another component and closes it through the original
command handler. It also commits a UTF-8 name through `NewPlanNameDlg` and
checks that both controls' borrowed references expire on destruction.

### macOS verification, 2026-11-16

- Full `macos-sdl-debug` build passed, including standalone header probes,
  with no compiler warnings from the changed files.
- Both new control tests passed. All 19 desktop unit tests, the SDL tutorial
  checkpoint, compiler/module policy checks and the selected witnesses passed.
- The non-leak compatibility/client/build/witness/control selection passed
  123 of 127 tests. Four existing failures remain: new-game import, game export,
  managed-game deletion and host-library workflows. A separate source snapshot
  with this control migration removed reproduced all four failures. New-game
  import encounters the existing `save-transactions` directory in a file-only
  fixture assertion; export/deletion fail filesystem snapshots; the host
  workflow fails during its turn-file update. They were not changed here.
- The resource-combo dialog-count failure from the first run is resolved by
  the concurrent resource-inventory update; it passes in the final run.
- Full native regression: 519 matches (29 with existing warnings), zero
  differences/errors, zero skipped reference inputs. Baselines are unchanged.
- The existing host build's module-import manifest passes with controls
  excluded. No core changes were made; host runtime tests were not rerun.

Logs are in `dist/controls-validation/`: `build.log`, `tests.log`,
`regression.log`, and `comparison-without-controls.log`. The machine-readable
regression report is `dist/scaffold/regression/controls-comparison.json`.
The comparison checkout and builds are test artifacts, not changes to the
active source tree. Windows/Linux and interactive visual qualification remain
separate from these macOS automated results.

The PascalCase naming follow-up passed the full Debug build, 24 targeted
unit/control/tutorial/policy checks and all 519 native regression comparisons
without baseline changes. Its logs use the `names-` prefix in the same directory.


### Controls/layout expansion qualification

- The dedicated `dist/controls-expanded-build` uses the `macos-sdl-debug`
  preset. Its full build passes with no compiler warnings in the changed files.
- All 25 final focused checks pass: 19 desktop units, both controls contracts,
  the SDL tutorial checkpoint, compiler/module policy and transport-presets
  witness. The control contract includes destruction of a parent during a
  child's layout resize. The game contract checks the real name dialog's
  resizing, UTF-8 commit, nested dialog Tab traversal and Relations group frame.
- The 135-test non-leak/non-Battle-Lab selection initially passed 124 tests.
  Seven failures were caused by exhausted disk space; all seven pass on isolated
  retries after removing completed comparison artifacts and failed help-test
  exports. Across that run and its retries, 131 tests pass. The four remaining
  library workflow failures are the same previously isolated failures listed
  above. Resource inventory checks pass after the concurrent inventory update.
- The full native regression matches 519 files (29 existing warnings), with no
  differences/errors or skipped inputs. A disk-pressure run was interrupted and
  discarded; the qualified run starts from fresh generated scenarios. No
  baseline was exported or edited.
- The new [control/layout model](../spec/dafny/S05-control-layout.dfy) verifies
  19 obligations with Dafny 4.11.0 and audits with zero findings. It proves its
  arithmetic/selection contracts, not complete C++ refinement or rendering.
- The collection-wide proof attempt was stopped after timeouts in unchanged
  `M09Editor.Catalog`, `M08TerraformSelection.Vectors` and
  `M04Race.NormalizationWidthVectors`; each also times out in an isolated retry
  with a 120-second limit. No proof assumptions or contracts were weakened.
  This is not a passing full-collection verification. A separate audit of the
  complete current collection reports zero findings; link/ID checks also pass.
- A rendered capture of the resized name dialog was reviewed. This is an
  automated software-renderer capture, not full interactive desktop or
  accessibility qualification. Windows/Linux execution remains outstanding.

Expansion logs and the reviewed capture are retained under
`dist/controls-validation/expanded/`. The goal record distinguishes implemented
controls from reserved Battle Lab adoption and broader qualification work.
