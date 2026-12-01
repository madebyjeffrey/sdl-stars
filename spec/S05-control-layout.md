# S05 companion: C++ controls and layout

Status: implementation contracts for the requested controls goal; runtime
qualification is recorded in [the guide](../docs/CPP-CONTROLS.md).
Inspected base: `66ba0a5a` plus the controls working-tree implementation.
This companion specializes [S05-US01, S05-US03 and S05-US04](S05-sdl-desktop-implementation.md#user-stories).
It does not introduce game rules or persistent records.

## Purpose, workflow and interface

A UI developer attaches borrowed C++ references to parent-owned windows,
configures layout/input policy, then lets the existing dialog deliver events.
A player retains the dialog's existing commands and accept/cancel paths.
Labels measure current UTF-8 text with the actual font. A panel reflows on size
changes; nested layouts arrange children in parent-client logical coordinates.
A group box is a visual frame whose content rectangle is in its parent's
coordinates, not an implicit reparenting operation.

Layouts include hidden children unless explicitly marked for collapse. A caller
supplies preferred/minimum/maximum dimensions, stretch weights, spacing and
padding. Stack layout shrinks towards minima, preserves overflow below minima,
and allocates excess to weighted children up to maxima. Remainder pixels go
in child order. Grid columns are measured first; rows are measured at the
allocated column widths. Grid cells occupy one row/column; spans are not exposed.
A scroll viewport can reveal overflow and clamps its offset after content changes.

A numeric edit leaves empty, partial, malformed, overflow and out-of-range text
intact. The caller decides when to show feedback or reject commit; stepping
requires valid text. Existing cargo parsing retains its historical prefix
fallback. Radio selection is index-based, accepts an explicit empty selection,
and programmatic selection does not synthesize user events. Disabled radio
buttons may be selected programmatically, as in the underlying controls.

Tabs remain the existing keyboard-operated strip. `TabPages` coordinates borrowed
sibling page windows. The owner calls `Sync` from its selection notification and
`Arrange` on resize. Removing a page hides it but does not destroy it. Empty
strips have no selection. Per-page layouts belong to `Panel`; scrolling pages
use `ScrollPanel`. Battle Lab integration belongs to its concurrent owner.

## Acceptance and traceability

| ID / owning story | Contract | Canonical rule or external boundary | Implementation and evidence |
| --- | --- | --- | --- |
| <a id="s05-ctl-ac01"></a>S05-CTL-AC01 / S05-US03 | Label wrapping follows current text/font; group titles leave content space. | Font metrics, text shaping and rendering are external SDL obligations; no claim of a complete font model. | `ControlRef::MeasureText`, `Label`, `GroupBox`; real-control metric tests. |
| <a id="s05-ctl-ac02"></a>S05-CTL-AC02 / S05-US03 | Stack/grid sizing respects bounds, explicit overflow and deterministic allocation. | [Measured, Occupied, Origin, Included, ShrinkShare, GrowShare, CrossOrigin](dafny/S05-control-layout.dfy). Saturation uses `Extent`; allocator iteration and C++ refinement remain test obligations. | `StackLayout`, `GridLayout`, `LayoutItem`; minimum/maximum, weighted growth, hidden and grid tests. |
| <a id="s05-ctl-ac03"></a>S05-CTL-AC03 / S05-US01 | Radio selection is exclusive; numeric stepping clamps valid values and preserves invalid text. | [RadioChecks, Step](dafny/S05-control-layout.dfy). Decimal lexical parsing, status classification and byte/overflow handling are C++ `from_chars` boundary obligations. | `RadioGroup`, `NumericEdit`; valid/partial/invalid/overflow tests and production migrations. |
| <a id="s05-ctl-ac04"></a>S05-CTL-AC04 / S05-US01 | Scroll position stays within content bounds; bar fitting starts from the full viewport. | [ScrollPosition, NextBars, FitBars](dafny/S05-control-layout.dfy). Native bar metrics, clipping, hit testing and input delivery remain wrapper obligations. | `ScrollPanel`, planet pane; growth/shrinkage, translation and keyboard tests. |
| <a id="s05-ctl-ac05"></a>S05-CTL-AC05 / S05-US01 | Removing tabs preserves a valid selection or emptiness; page visibility follows the selection. | [RemovedSelection](dafny/S05-control-layout.dfy). Focus eligibility and event notification order are wrapper obligations. | `TabControl`, `TabPages`, `CompatTabProc`; removal, pages and keyboard tests. |
| <a id="s05-ctl-ac06"></a>S05-CTL-AC06 / S05-US04 | Nested routing preserves source identity; resize/destruction cannot retain dead controls. | Existing [desktop lifetime owner](S05-sdl-desktop-implementation.md); real callback/lifetime qualification required, not a mathematical HWND model. | `ControlProc`, `Panel`, weak `ControlRef`; forwarding and teardown tests. |

## Interaction, quality and boundaries

The existing dialog owns command IDs, default/cancel actions, tab order and
validation messages. Layout never deliberately changes focus or z-order.
ScrollPanel offers wheel/key handling and explicit `EnsureVisible`; callers
must request reveal for focused descendants if their window class does not
forward focus notifications. Numeric increment/decrement is an explicit API
operation; `EnableArrowSteps` optionally enables up/down keys. Callers retain
commit/cancel and feedback policy.

State is UI-thread-only and ephemeral. No save-file or game-record changes are
in scope. Measured extents use logical pixels and integer allocation; text
continues to use the existing UTF-8 service. Invalid constraints/indices throw
standard exceptions through the existing callback error boundary. Allocations
can fail; controls do not promise transactions across native callbacks.

Automated tests do not establish accessibility conformance, readable layout at
every supported scale, or interactive desktop qualification. Those are open
platform/UI review obligations. Performance budgets have not been agreed;
layout uses finite passes over its children/tracks, with no timer-driven retry.
The canonical model proves the listed arithmetic properties, not C++ refinement
or the entire window-system lifecycle. Record executed proof and runtime results
in the guide; a named test here is not a passing-run claim.
