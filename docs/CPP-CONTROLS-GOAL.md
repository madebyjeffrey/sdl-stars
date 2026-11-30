# Goal: reusable C++ controls and automatic layout

Status: control APIs and the migrations listed below are implemented. Requested
2026-11-16. Battle Lab tab-page adoption remains with its concurrent owner;
platform/interactive qualification and remaining coverage are tracked explicitly.
This is a delivery record, not an automated schedule.

## Outcome

Developers can compose standard SDL-backed Win32 controls and custom game
controls through the same C++ interface and layout system. Players retain
existing actions, keyboard navigation and game behaviour while migrated dialogs
gain content-aware sizing and arrangement.

The goal is complete when every milestone has working controls, a representative
production migration, focused tests and recorded verification. It does not
require converting every existing screen in this pass.

## Starting point

The [current controls](CPP-CONTROLS.md), declared in
[controls.h](../src/ui/controls.h), provide `Button`, `CheckBox`, `TextEdit`,
`ListBox`, `ComboBox`, `ControlRef`, `EventRouter`, `CustomControl`, and
`FixedLayout`. The technology browser demonstrates a custom game control;
battle-plan and production dialogs demonstrate typed operations and events.

Planning reference: checkout `66ba0a5a` plus ongoing workspace changes. Inspect
current files before implementing each milestone; this is not a clean release.
The existing implementation and its qualification are described in the controls
guide. New work below is planned, not covered by those earlier test results.

## Milestones

### CC-G1 — Labels and containers

- [x] Add `Label` with content measurement, alignment and wrapping support.
- [x] Add `Panel` and `GroupBox` for nested layout and related controls.
- [x] Define child ownership, parent-relative coordinates, padding and group-title
  space. Preserve the existing borrowed-reference lifetime model.
- [x] Distinguish real child-window containers from visual group boxes; make
  notification routing and keyboard navigation work across nested parents.
- [ ] Exercise empty and UTF-8 text, fonts, wrapping, disabled/hidden state,
  nested destruction and event delivery using actual SDL-backed controls.

### CC-G2 — Stack and grid layouts

Depends on CC-G1.

- [x] Add horizontal and vertical `StackLayout`, followed by `GridLayout`.
- [x] Define measurement and arrangement rules for spacing, padding, alignment,
  preferred/minimum/maximum sizes, stretch and hidden children before coding.
- [x] Define constrained-space and overflow handling, rounding and resize
  reentrancy. Reuse the wrapper's logical coordinates and font metrics.
- [x] Support nested layouts containing both standard and custom controls through
  the existing measurement/arrangement interface.
- [x] Migrate one small existing dialog to stack layout, then one aligned form
  to grid layout. Select final consumers after checking concurrent ownership;
  `NewPlanNameDlg` is the initial small-dialog candidate.
- [ ] Verify long text, narrow/large sizes, repeat arrangement, mixed custom and
  standard children, focus/tab order and destruction during resize callbacks.

### CC-G3 — Radio selection

Depends on CC-G1; use CC-G2 for migrated forms where appropriate.

- [x] Add `RadioButton` and `RadioGroup` with typed selected-value operations.
- [x] Define no-selection, invalid selection, disabled-item and programmatic
  change semantics while preserving existing user notification behaviour.
- [x] Migrate a research or race-design radio group, preserving historical IDs,
  keyboard behaviour and the original game-state update paths.
- [ ] Verify exclusivity, keyboard changes, independent groups, initialization,
  cancellation and event delivery without duplicate callbacks.

### CC-G4 — Numeric input

Depends on CC-G1; reuse `TextEdit` and CC-G2.

- [x] Add `NumericEdit` for integer quantities, with explicit range and step.
- [x] Separate partially edited text from a successfully parsed/committed value;
  specify empty, signed, invalid, overflow and out-of-range handling.
- [x] Provide increment/decrement operations and clear validation feedback;
  preserve caller-specific limits and existing accept/cancel behaviour.
- [x] Migrate an existing quantity field, initially considering fleet quantities
  in `shipui.cpp`, after verifying its current parsing and validation rules.
- [ ] Verify typing, paste, bounds, overflow, focus changes, keyboard stepping
  and cancellation without silently introducing new game rules.

### CC-G5 — Scrolling containers

Depends on CC-G2.

- [x] Add `ScrollBar` and `ScrollPanel` with content extent, viewport and position.
- [x] Define clamping, page/line movement, wheel/keyboard input, clipping,
  coordinate translation and focus visibility before migrating consumers.
- [x] Integrate content measurement and resize with layouts; avoid repeated
  scrollbar/layout oscillation when available space changes.
- [x] Migrate one existing scrolling game view, considering the planet pane,
  preserving its existing drawing and interaction behaviour.
- [ ] Verify content growth/shrinkage, empty content, both axes, nested controls,
  clipped hit testing, keyboard focus and safe destruction during scrolling.

### CC-G6 — Tabbed pages

Depends on CC-G2; integrate CC-G5 where pages need scrolling.

- [x] Add `TabControl` with typed page insertion/removal and selection operations.
- [x] Define page ownership, activation, visibility, focus restoration and
  notification order; use the existing SDL tab implementation.
- [x] Support a layout per page, including custom game controls.
- [ ] Identify and migrate a suitable existing tabbed consumer. If no suitable
  consumer exists outside concurrently owned code, record an explicit page-group
  migration decision before changing a screen's navigation.
- [ ] Verify empty tabs, switching, removing the active page, keyboard navigation,
  resizing, nested scrolling and page/control destruction.

## Delivery and completion gates

- [x] Use PascalCase for new control types and the existing C++20 module boundary.
  Keep historical debug-symbol names intact. Avoid a second widget framework.
- [x] Before introducing layout or input semantics, follow the repository's
  [specification workflow](../spec/AGENTS.md): distinguish existing behaviour
  from proposed rules and record canonical models, tests and external boundaries.
- [x] Review current code and coordinate overlapping files before each migration.
  Battle Lab source, resources, tests and build files remain owned by its other
  chat. Provide documented integration points for that chat to adopt controls.
- [x] Preserve game rules, save formats and regression baselines. Any deliberate
  user-visible behaviour change is documented and isolated as required by the
  repository rules; layout migration is not authorization to change gameplay.
- [x] Each control family includes API documentation and meaningful tests of
  behaviour, lifetime, events and layout. Production use is listed below;
  tab-page adoption remains explicitly with the Battle Lab owner.
- [ ] Run the platform SDL Debug build, unit tests, tutorial checkpoints and full
  native regression after each implementation batch, plus focused control/UI
  checks. Run host checks if core code changes. Report existing failures and
  untested platforms accurately; do not weaken checks or silently move baselines.
- [ ] Check actual visual layout and keyboard interaction on migrated screens.
  Automated geometry checks do not establish readability or full accessibility.
- [x] Record progress, exact migrations, verification and unresolved decisions
  here and update the controls guide as each milestone is delivered.

Toolbar wrappers, tree views, a wholesale screen redesign and conversion of all
legacy UI calls are outside this goal. Existing fixed/resource layouts remain
usable while individual screens migrate.

## Implementation record

- CC-G1/CC-G2: `Label`, `Panel`, `GroupBox`, `StackLayout` and `GridLayout` are
  implemented. `NewPlanNameDlg` uses a grid for label/input and nested horizontal
  and vertical stacks for the form/buttons; `RelationsDlg` uses a group frame.
- CC-G3: `RadioButton`/`RadioGroup` are implemented and adopted in Relations and
  Research. Existing command/state update paths remain in their dialogs.
- CC-G4: `NumericEdit` exposes classified parsing, integer formatting, bounded
  stepping and optional arrow-key stepping. `ChangeTransportAmount` uses the
  shared parser through its existing UI service, with its legacy prefix fallback.
- CC-G5: `ScrollBar`/`ScrollPanel` are implemented; `RefitPlanetPane` shares the
  viewport/bar/content fitting and retains game-specific input/tile policy.
- CC-G6: `TabControl` and `TabPages` are implemented, including removal, page
  visibility/layout and focus handling. Existing Battle Lab tabs are the only
  production tab consumer found. Their adoption is handed off through the
  [controls guide](CPP-CONTROLS.md#additional-controls); no unrelated screen's
  navigation was changed merely to introduce tabs.

The original broad verification checkboxes remain open where they ask for more
than the automated evidence obtained. See the guide's expansion qualification
for executed checks, retries, known failures and remaining platform/UI coverage.
The six control families are available now; the entire delivery goal is not
claimed closed while the reserved production adoption and qualification remain.

## Next integration action

The Battle Lab owner can import `stars.controls`, wrap its existing tab strip
with `TabControl`, and connect `TabPages::Sync` to `TCN_SELCHANGE`. Page layouts
and scrolling can then be adopted independently of experiment/tactics changes.

Tracking: this repository plan is saved locally. GitHub issue publication was
not completed because `gh issue list` could not connect to `api.github.com`.
