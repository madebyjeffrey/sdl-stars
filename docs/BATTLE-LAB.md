# Stars! Battle Lab

`stars-battle-lab` is a separate SDL desktop executable for composing fleets for up to
16 players, reusing saved designs and comparing battles without creating a game. It uses
the same C++20 modules, SDL Win32 controls, ship catalog, combat engine and VCR
as the desktop client.

## Build and launch

On macOS:

```sh
cmake --preset macos-sdl-debug
cmake --build --preset macos-sdl-debug --target stars-battle-lab
./dist/macos-sdl-debug/bin/stars-battle-lab
```

Use `windows-sdl-debug` or `sdl-debug` on Windows or Linux. The executable is
built beside `stars-sdl` (with `.exe` on Windows). The standalone macOS app
bundle does not include the lab yet.

## Using the workbench

1. Start with the two supplied destroyer fleets and press **Run battle**.
   Results list survivors for each design. **Replay last battle** opens the
   existing VCR, including playback, stepping and rewind.
2. Select a player in the roster. **+ Player** adds an empty fleet; **Remove**
   below the roster removes that player. Set a name, race preset, technology
   limits and resource budget. Zero means unlimited resources. Players on the
   same numbered team are allies; independent players oppose every other player.
   Press **Apply settings** after changing restrictions or orders.
3. Each grid cell represents a group of identical ships. Click an empty cell
   or **+ Add ships** to choose a new hull or copy a design from the library.
   New designs open the game's ship designer, with its component palette,
   drag-and-drop and image selection. The palette respects the player's race
   and technology. Engines must fill their slots before accepting the design.
   Cell positions are organizational; they do not set battle deployment.
4. Click an occupied cell to inspect its design and ship count. Double-click,
   or use **Edit in ship designer…**, to edit it. **OK** retains the group's
   ship count; **Cancel** discards the designer's changes. New groups default
   to ten ships. **Duplicate** copies a group; **Remove** below the grid removes
   it. Arrow keys navigate cells; Enter or Space edits or opens the add menu.
5. **Save design** stores an independent copy in the design library. Select a
   saved design and use **Add copy** to reuse it for any player. Existing fleet
   copies are unaffected by replacement or deletion of the library entry.
   Designs unavailable under the receiving player's restrictions are retained
   as drafts and reported by validation; they must be corrected before running.
6. Name the battle and use **Save battle**. The top library chooser and
   **Open battle** restore all players, teams, restrictions, designs, counts,
   orders, programs and the seed schedule. **New** starts another two-player example.
   **Delete** beside either chooser removes that saved entry. Name collisions
   require confirmation, except saving the currently open battle. Leaving
   unsaved edits offers Save, Discard or Cancel.
7. Choose a seed and run again. The same setup and seed produce the same replay
   in the same build. Switching players, applying settings and running commit
   pending name/count edits. Installing components requires **Install**.

In the ship designer, right-click and hold either a component's icon or its
name to show the game's part-information panel (cost, technology requirements
and type-specific statistics). Releasing closes the panel. Hit testing follows
partially scrolled rows; blank space does not show the previous selection.
Selection and focus repaint inside the list's recessed border, preserving its
3D appearance.

The workbench's slot list remains available for quick edits: select a slot,
choose a component and quantity, then press **Install**, or use **Clear slot**.
The visual designer validates hulls, components and names before accepting a
design. Whole-fleet budgets and battle-size limits are checked on **Run battle**;
they do not prevent saving an individual design while other ships are incomplete.

Lowering technology or changing race retains existing designs and reports any
newly unavailable hull or component. Invalid input prevents a run and retains
the previous result. Replay contains a snapshot of the designs and races from
its run; later editing or deletion does not change it.

## Library files

The workbench stores `Battle Lab/library.json` alongside the game's managed
library folders. It uses `STARS_LIBRARY_DIR`, then `STARS_SETTINGS_DIR`, then
SDL's standard `Stars!` preference directory. Save confirmation displays the
path. No game needs to be loaded.

The file uses a separate versioned `stars-battle-lab` JSON schema (version 3),
sharing the game's `SAVEVALUE` JSON parser/writer and native file services.
It contains named `designs` and `battles` collections. Designs store hull and
component catalog IDs, image variants, slot quantities and ship counts. Battles
own full copies of their player and design data, rather than library references.
Version 2 adds canonical program text, trial count and seed step. A design's
`program: null` inherits the receiving fleet's program; an empty string explicitly
uses ordinary orders. Version 1 libraries remain readable and receive empty fleet
programs, inherited design programs, one trial and seed step one. The next save
writes version 3, which older workbench builds cannot read. Version 2 also remains
readable. Version 3 adds independent named `programs` and saved `comparisons`;
reports contain complete inputs, both programs, completed trials and an engine
fingerprint. That fingerprint includes source/catalog content, compiler/platform
and build configuration; changed builds can inspect reports but cannot resume or
replay them. It is a compatibility check, not an authentication signature.
Incomplete setups can be saved, including one player, empty fleets and missing
engines; running performs the stricter battle validation.

Writes validate first, stage in the same directory, sync and replace the file.
A workbench holds a library lock; another instance can inspect saved entries
but cannot overwrite them. Invalid or unreadable libraries disable writes.
Changes made externally since opening are detected before saving; reopen the
workbench to load them. The smoke test uses a temporary library, never the real
one. Libraries allow 256 named designs, 64 battles, 256 named programs and 64
comparison reports, with a 32 MiB file limit.
Unknown schema versions, fields, duplicate names and malformed values are
rejected. Setup names allow 1–64 UTF-8 bytes; player/design names allow 1–31.

## Generate a fleet

Select a player, set their race, technology and resource budget, then press
**Generate…** beside the fleet grid. The preview opens centred over the
workbench, including after moving it. The preview offers:

- **Size:** skirmish (up to 10 ships), task force (30), or fleet (100).
- **Combat style:** balanced, beam weapons, torpedoes/missiles, durable, or fast raiders.
- **Hull mix:** mixed, light (bare hull up to 60 kt), or heavy (over 60 kt).
- **Economy equipment:** prefer value over raw power.

The generator creates up to three armed designs using available hulls and
components, with all engine slots filled. It uses the game's part restrictions,
AI equipment preferences and actual resource costs. Ship counts are upper
bounds: the budget and whole battle's ship/replay capacity may reduce them.
An explanation accompanies a reduced fleet or an impossible selection.

Changing an option updates the preview. **New variation** changes the local
seed; the same settings and seed reproduce the same fleet. Opening the dialog
starts from the battle seed. **Use fleet** replaces only the selected player's
fleet. **Cancel** leaves it intact; neither action modifies saved library entries
or the previous replay. Accepted designs can be edited and saved through the
usual design/battle library actions.

These are starting designs, not an optimizer: styles guide equipment selection,
without guaranteeing a winning fleet or maximum movement speed. A balanced
preview may contain only beams when no missile group fits. Heavy hulls and
missiles may be unavailable at low technology. Try mixed/light hulls, beams,
economy equipment or a larger budget when a selection cannot produce ships.

## Repeatable experiments

**Batch…** opens a runner for 1–100 trials. Set the first seed in the main window,
then choose a positive seed step. Trial `i` uses `first seed + i × step`, starting
at zero; the entire schedule must fit 0–2147483647. **Run batch** snapshots the
current players, restrictions, designs, ordinary orders and programs. It restarts
from the first seed each time. The seed schedule is saved with the battle.

The list shows survivors for each player in every completed trial. The summary
reports the minimum, maximum and mean survivors and mean resource cost lost.
Withdrawn ships count as survivors; these figures are not win rates. Resource
loss uses the actual design cost at the player's technology, excluding minerals.
**Stop** stops between battles and retains completed trials. A battle itself runs
synchronously; stop does not interrupt its combat round.

Select a completed row and press **Replay trial** to reproduce it from the input
snapshot, even after changing the workbench setup. The replay also becomes the
main window's last replay and supplies its **Decisions…** trace. Closing and
reopening Batch retains its last report for this session; **Run batch** starts a
new report from the current workbench. These single-program batch reports are
session-only; use **Compare…** for persistent paired reports.
Reproducibility is within the same engine build; saved inputs do not pin an engine
version or guarantee identical results after combat changes.

## Programmable tactics and equivalent views

Use **Fleet program…** for the selected player or **Design program…** for the
selected ship group. Designs inherit their fleet program unless **Inherit fleet
program** is unchecked. An explicit empty design program uses ordinary orders.
Copying/saving a design preserves its override; editing its hull or components
also preserves it. Generated designs inherit the fleet program.

Choose **Ladder**, **Function blocks** or **Text** in the editor. All three edit
one ordered rule model: they do not maintain separate programs or independently
compiled behaviours. Select a visual row to edit its condition, threshold,
movement tactic and primary/fallback target; **Update** applies those fields.
The **Expression** field edits complete Boolean expressions in either graphical
view. Choosing a simple condition/threshold replaces that field with one atom.
**States (first is initial)** accepts space-separated names; **Set states** validates
them. **In state** and **Transition to** edit the selected rule's state guard and
optional transition. Graphical boxes summarize the same expression and transition;
long expressions remain available in the horizontally scrolling Expression field.
**Add**, **Remove**, **Up** and **Down** change the rule sequence. **Load example**
provides a starting point. **Use program** accepts the draft; **Cancel** discards
it. Invalid text prevents acceptance or switching views, retaining the draft and
showing an error. Text formatting and comments are canonicalized when changing
views or saving.

A complete example:

```text
when ships-percent <= 50 then disengage target armed fallback any
when round >= 6 then maximize-damage target armed fallback any
when always then maximize-ratio target armed fallback any
```

Each active ship group evaluates its rules once at the start of a round, after
shield regeneration and before movement. The first matching rule supplies native
battle orders. No match retains the group's current orders. Withdrawal cannot be
cancelled or its countdown reset. Ordinary combat targeting still selects the
specific enemy; programs select target categories and movement tactics.

| Condition | Value |
| --- | --- |
| `always` | Unconditional; later rules covered by the same state guard are rejected |
| `round` | 1–16 |
| `ships-percent` | Own group ships remaining / starting count, rounded down |
| `shields-percent` | Own group's current shield points / initial shield points, rounded down; zero for an unshielded group |
| `enemy-range` | Nearest active hostile group, in board squares (maximum of horizontal/vertical distance); no enemy makes direct comparisons false |
| `weapon-reach` | Greatest installed native weapon range, in squares; zero when unarmed |
| `enemy-in-range` | 0 or 1; whether a hostile group exists within positive weapon reach, independent of preferred target category |
| `state-rounds` | Rounds elapsed since state entry, clamped to 0–15; zero initially |

Numeric conditions accept `<=` and `>=`; percentages are clamped to 0–100.
Programs can contain at most 32 rules and 8192 bytes of text. Blank lines and
`#` comments are accepted. Tactics are `disengage`, `disengage-if-challenged`,
`minimize-damage`, `maximize-net-damage`, `maximize-ratio` and `maximize-damage`.
Targets are `none`, `any`, `starbase`, `armed`, `bombers-freighters`, `unarmed`,
`fuel-transports` and `freighters` (starbases are not yet available in lab setups).

**Decisions…** shows the last run's round, player/design, observed percentages,
matched rule, program source and resulting orders, including existing withdrawal.
It reads the result snapshot, so later design edits do not relabel old decisions.

These are equivalent views of a deliberately restricted rule language, not full
PLC ladder logic or a freely wired function-block graph. There are no arbitrary
loops, general variables or cross-ship messages. Programs apply only in the workbench;
normal games continue to use their existing battle plans.

## Named program library

The bottom of either program editor offers **Save copy**, **Load copy**, **Rename
saved** and **Delete saved**. Save under another name to duplicate a program.
Replacing an existing name asks for confirmation; duplicate rename targets are
rejected. Loading changes the editor draft; **Use program** assigns that copy to
the fleet/design. Library edits never change previously assigned programs or reports.
An explicit library save/delete takes effect immediately even if the editor is
subsequently cancelled. Failed saves preserve the prior library.

## Compare two programs

Select the player/design and choose **Compare…**. Pick baseline A, candidate B
and either **Selected fleet** or **Selected design**. Fleet assignment leaves
existing design overrides effective; their count is displayed. Design assignment
replaces that design's override. Opponents and all other inputs stay fixed.

**Start new** captures current inputs and replaces the session's current report.
Each seed runs A then B. **Stop** retains completed battles, including an A whose
B is pending; **Resume** continues the captured schedule. Only complete pairs
enter aggregate differences. Reports give min/max/mean differences and individual
survivor/resource-loss results. Differences are B minus A: more survivors and
fewer resources lost are better, but neither means victory. Matching initial seeds
do not imply identical later random events because tactics can change RNG consumption.

**Save report** stores the snapshot and completed trials in the JSON library.
**Open report** restores it; closing the dialog also retains it during this session.
Select a seed and use **Replay A/B** to reproduce that member. Changed engine
fingerprints block resume/replay and show a warning, while saved results remain
readable. **Export text** writes `library.json.comparison.txt` beside the library
and asks before replacing an existing export. **Delete report** removes only the
saved entry, retaining the report currently being inspected.

## Compound conditions and tactical states

Use `and`, `or`, `not` and parentheses. Precedence is NOT, then AND, then OR;
canonical text makes grouping explicit. Each condition permits at most 64 nodes
and eight levels. Range, reach and state-round thresholds allow 0–15.

```text
state approach
state engage
state withdraw
in approach when enemy-in-range >= 1 then maximize-damage target armed fallback any goto engage
in engage when state-rounds >= 2 and shields-percent <= 25 then disengage target any fallback any goto withdraw
in withdraw when always then disengage target any fallback any
```

Declare up to 16 states before the rules. Names use 1–24 lowercase ASCII letters,
digits or hyphens and start with a letter. The first state is initial. Omitting
`in` permits a rule in any state. Only the first matching rule runs each round;
its action applies immediately and `goto` changes the state for the next round.
Transitions do not chain. Every explicit transition, including a self-transition,
resets the entry round. The timer is zero at entry and one the following round.
Without states, `state-rounds` counts elapsed battle rounds. No match keeps state
and orders. Each ship group and each trial starts with fresh state.

Enemy observations include only active hostile groups allowed by the native
attack mask. Range uses the same board geometry as combat; being in reach is not
a prediction of firing, target preference or a hit. `not enemy-range <= 3` is true
when no enemy exists because the inner direct comparison is false.

## Decisions beside replay

Replay now includes a program inspector. Follow the board selection or pin any
captured group, including one that has withdrawn or been destroyed. The inspector
shows the displayed round's start-of-round observations, inheritance/override,
state and elapsed rounds, matched rule and effective action. No match and
irreversible withdrawal are explained. Seeking/rewinding changes the explanation
without evaluating the program again. Missing decisions clear the highlight.
The program is captured with the run, so later edits cannot rewrite its explanation.

Delivery and verification are tracked in the [delivery goal](BATTLE-LAB-GOAL.md).

## Current limits

- There is no import from existing games or race-design files yet. Replays
  and last-run results are session-only; saved battles reproduce their inputs.
- Two to sixteen players, each with one fleet, fight in deep space, with empty cargo, full health and
  ordinary battle plans with optional programmable fleet/design overrides. Survivors include ships that disengaged;
  they do not imply a victory. No starbases, planetary defenses, initial
  damage or custom races yet.
- Technology and race restrictions come from the production catalog. Budgets
  count the production ship resource cost at the selected technology;
  mineral budgets are not implemented.
- There are at most 16 designs per fleet, 1–1000 ships per design and 4000 ships
  overall. A conservative size check also rejects combinations of designs and
  weapon slots or torpedo/missile launch counts that could overflow the
  existing fixed-size replay recorder.
  Consequently some configurations below the design-count limit are rejected.
- The initial window is 1210 × 870.

## Implementation and verification

`stars.battlelab` exports the experiment, design, validation and result types.
`stars_battlelab` implements them using production catalog queries,
`UpdateShdefCost` and `FDoCoolBattle`. It creates a fresh `APPSESSION` per run,
seeds both random streams and returns owned replay bytes and design snapshots.
It has no SDL dependency; host-linked contract tests use the same library.
The executable links it with `stars_desktop` and supplies the editor window.
The visual editor adapts the existing `SlotDlg`, including its component palette,
drag-and-drop and drawing code. It temporarily lends the owner's callback session
scratch design state, then restores that state on close. Acceptance copies the
draft back to the experiment without writing game orders. Hull image variants
are retained in the experiment, simulation result and VCR.
The component list receives initial keyboard focus. Movement labels use UTF-8
fractions shared with the VCR. Cocoa modal sessions preserve the original
window level while keeping the owner disabled; native ordering relative to
the macOS screenshot preview still requires interactive confirmation.
Wheel/touch scrolling now uses partial pixel offsets and a text-sized scroll
distance for the large component tiles. The drag preview starts at the actual
scrolled item rectangle. The smoke test drags from that partially scrolled
palette at both 1x and simulated Retina 2x. The state snapshot moves file-stream
ownership aside while the editor borrows the game's arrays, then restores it.
The optional controller hook supplies restricted observations and orders without
exposing mutable game state. The normal game passes no controller; the lab's
empty programs leave native orders unchanged. No game-file records change.

Run the additional workbench checks after building the executable and tests:

```sh
cmake --build --preset macos-sdl-debug --target stars-battle-lab stars-test-battlelab
ctest --test-dir dist/macos-sdl-debug -L battlelab --output-on-failure
```

`battlelab_contract` covers repeatability, mixed designs, race presets,
disengagement, invalid parts/counts/orders, budget and replay-size limits, UTF-8
names and isolation between runs. It also covers 3/16-player battles, allied
attack masks, library round trips, draft preservation, schema rejection and
failed-save preservation. Generation checks cover all six races, five combat styles
and three technology levels, deterministic variations, budgets, hull filters and
remaining battle capacity. Program checks cover parser/formatter equivalence,
validation, rule priority and boundaries, design inheritance/override, irreversible
withdrawal, baseline-identical ordinary orders, changed tactical outcomes,
decision-trace determinism and version-1 migration. Batch checks compare each
trial with an individual run and cover seed overflow and resource-loss summaries.
`battlelab_ui` uses the SDL dummy driver to
exercise grid selection and keyboard navigation, both add-menu entry points,
player/team changes, generation preview/variation/accept/cancel and invalid budgets,
all three program views, invalid-text draft retention, inheritance and designer
round trips, batch stop/restart and nested trial replay,
library save/open/delete/copy, external-change protection,
unsaved-edit cancellation, rendered cell labels and the actual VCR with
three players. It also covers editing, installation/removal and validation. Designer checks cover adding, editing, cancel/window-close,
initial component-list focus and formatting all ten movement labels,
SDL mouse drag-and-drop (including previews above the palette and open hull
area at 1x/2x and their removal after release), painted
component scrollbars in the first submitted frame at 1x and simulated Retina 2x,
invalid engines/components, image selection and
restoration of the replay and orders state. It seeks to the end and compares
displayed survivors with the
simulation, then re-runs after replay to check isolation. This does not qualify
interactive macOS, Windows or Linux desktop input.

Drag checks wait for mouse capture before queuing motion and wait for presented
frames at each sampled position, with a bounded timeout. This avoids treating
movement queued in the source list's coordinates as dialog coordinates, and
does not assume a fixed rendering delay on the native desktop.

Movement/focus verification: the normal Debug executable passes the extended
workbench smoke test. The independent Debug build passes all 27 selected
desktop unit, UI, tutorial, workbench and module-policy checks. Native Release
regression matches all 519 checkpoints
(25 existing unused-storage warnings, no differences or skipped inputs).
The native Cocoa popup/designer test also asserts that the open designer has
the normal window level; this assertion is skipped by the dummy driver and
has not been executed on a native desktop in this environment.

Drag-layer verification: the normal Debug executable and an independent Debug
build pass the extended smoke test. All 27 selected desktop checks (18 unit,
tutorial, designer/popup/paint, workbench and module policy checks) and all 34
host tests pass. Native Release and host Debug regression each match 519
checkpoints with no differences or skipped inputs; they report 25 and 35
unused-storage warnings respectively. No baselines changed. Native macOS
interactive drag appearance has not been visually rechecked in this environment.

For a native first-frame diagnosis, run `stars-battle-lab --smoke-test` from a
desktop terminal without the dummy video driver. It prints scrollbar pixel
checks before any delayed test callback. `STARS_LAB_FIRST_DESIGNER_BMP` optionally
saves that composed frame as a BMP; each designer opening replaces the file.
Initial display now invalidates and paints the full visible control tree. The
paint-batching regression covers a nested list scrollbar whose paint request
was validated during hidden initialization: it displayed black before the fix
and now paints before showing the window. Native macOS visual confirmation of
the reported case remains outstanding.

First-paint fix verification: the pixel regression fails with the previous
initial-show path and passes with full-tree invalidation. SDL Debug, 18 desktop
unit tests, the tutorial checkpoint and 15 focused UI/build checks pass. Native
regression matches all 519 checkpoints (25 existing unused-storage warnings,
no differences or skipped inputs). Two additional macOS `leaks --atExit` checks
(`win32_sdl_leaks_modal` and `win32_sdl_leaks_paint_batch`) time out because the
tool cannot acquire task ports in the execution environment; their underlying
behavioral tests pass. These leak checks are not qualified by this run.

Verified on macOS on 2026-11-16: SDL Debug builds without new warnings; both
workbench tests, the existing game designer/popup workflows, all three
compiler/module policy checks, 18 desktop unit tests, 34 host tests and the
tutorial checkpoint pass. Native and host regression each
report 519 matches, 25 existing unused-storage warnings, zero differences/errors
and no skipped reference inputs. No baseline files changed. The workbench and
VCR were also rendered and inspected using the SDL software/dummy backend;
interactive desktop launch remains unverified in this environment.

Fleet-grid/library verification (2026-11-16): the normal macOS Debug executable
passes the extended software-rendered smoke test, including 3-player replay,
library copy/save/open/delete, external-change rejection and drawn cell labels.
Multiplayer/storage contracts and compiler/module policy checks pass. Native
Release and host Debug combat regression each match all 519 checkpoints, with
25 and 35 existing unused-storage warnings respectively and no skipped inputs.
The parallel JSON/CBOR game-save tests pass after rebuilding their updates.
One separate catalog check still differs in `acSTR`/`aSTRCmpr`: the shared tree
adds `idsSaveFormat` to `text/strings.txt`, but its frozen catalog hashes have
not been updated. No combat baseline or catalog hash was changed by this work.
Native desktop interaction has not been rechecked.

Component selection/info verification (2026-11-16): the new immediate-paint
pixel test reproduces the lost bevel before the clipping fix and passes after
it. All 31 selected desktop unit, workbench, popup/list, tutorial and module
checks pass. The normal Debug workbench also passes the extended smoke test:
actual component popups open from icons and labels on partially scrolled rows,
match the clicked part, close on release and ignore blank space. Existing drag
checks still pass at 1x and simulated Retina 2x. Component popup rendering was
inspected at 1x; the dummy backend cannot create native Cocoa tooltip windows
under the simulated Retina driver. Full native Release regression matches 519
checkpoints (25 existing unused-storage warnings, no differences/errors or
skipped inputs). No baseline changed.

Programmable experiments verification (2026-11-16): the normal macOS Debug
workbench builds and passes its expanded smoke test. All 32 selected desktop
unit, workbench, multiline-edit, resource, popup/list/combo, tutorial and module
checks pass (the combo inventory expectation was updated for the new dialogs).
All 37 host checks pass; the final seed-step bound also passes the host contract.
Both full regressions match all 519 checkpoints with no differences/errors or
skipped inputs: native Release has 29 unused-storage warnings and host has 37.
No baseline changed. Ladder, block, text and batch rendering were inspected
using dummy-driver captures; native desktop interaction has not been rechecked.
The multiline-edit test was observed failing with a pending invalid region
before the paint fix and passing afterward.

Five-increment goal verification (2026-11-16): named program CRUD and independent
assignment, paired reports, replay inspection, compound expressions and tactical
states are implemented. The 34 unique selected desktop checks include 19 game
units and the tutorial checkpoint; all pass. All 37 host checks pass. Native and
host full regression each match 519 checkpoints, with 29 and 35 existing
unused-storage warnings respectively, zero differences/errors and no skipped
inputs. The normal Debug build passes the new workbench smoke/contract tests,
42-dialog/427-control resource inventory and module-import check. Compound/state,
comparison and populated inspector captures were inspected with the software
backend. Native desktop qualification remains separate. Formal collection status
and detailed evidence are recorded in [the goal](BATTLE-LAB-GOAL.md).
