# M14 companion: programmable Battle Lab

Status: implemented under the [Battle Lab goal](../docs/BATTLE-LAB-GOAL.md);
verification is recorded there. Inspected the 2026-11-16 working tree (concurrent changes).
The parent [M14 specification](M14-battle-planning-and-review.md) remains the
owner of battle planning and review. M19 owns combat resolution. These additions
are confined to the workbench and do not change ordinary game battle plans.

## Actors, workflows and scope

The player authors reusable programs, copies them to fleets/designs, compares
variants, inspects recorded decisions and refines behaviours. Existing race,
technology, budget and replay limits remain prerequisites for a battle.

The five goal milestones supply the workflow inventory: library CRUD and
assignment; paired execution, stop/resume, report save/open/export and replay;
trace inspection and rewind; compound editing; and state-machine editing.
Cancel discards an editor draft. Explicit library Save/Delete operations are
immediate and independent of subsequent editor cancellation. Failed publication
preserves the previous file and in-memory library. Reports own input copies.

## Canonical rules and adapter boundaries

[M14-battle-lab-semantics.dfy](M14-battle-lab-semantics.dfy) is authoritative for the
new logical semantics. Runtime implementation and evidence are separate.

| Rule group | Canonical definitions | Runtime adapter / evidence |
| --- | --- | --- |
| Inheritance, explicit empty override, cancellation | EffectiveProgram, Commit | battlelab.cpp and editor; contract/UI tests |
| Program and expression bounds | ValidExpr, ValidRule, ValidProgram | CheckLabProgram; parser limits and name syntax are lexical adapter obligations |
| Boolean operators and missing enemy | Eval, Signal | FLabCondition; truth-table/boundary tests |
| Priority, state guard, one action per round | Match, First | StepLabProgram; ordered evaluation tests |
| State initialization and timer reset | Init, Elapsed, Transition | Per-group state in RunLabExperiment; isolation/transition tests |
| Irreversible withdrawal | EffectiveTactic | Optional controller in FDoCoolBattle |
| Paired schedule and completed sample count | Schedule, Seed, PairPrefix, Pairs | RunNextLabComparison; stop/resume and individual-run tests |
| Comparison sign and compatibility | Difference, Compatible | Summary and replay/resume guards; report round-trip tests |
| Highlight only the displayed round | TraceRule | VCR inspector; step/rewind UI checks |

The model is not a proof of C++ refinement. Native combat, RNG consumption,
resource costs and geometry remain production-engine boundaries. Dialog focus,
keyboard/mouse behaviour, persistence durability, UTF-8, JSON shape and rendering
are external obligations verified by integration tests, not mathematical claims.
Saved report values are validated for shape, bounds and schedule consistency;
a loaded report is not treated as cryptographically authenticated combat evidence.

## Language decisions

One immutable expression tree is shared by all views. NOT binds more tightly
than AND, then OR; parentheses override precedence. Canonical text adds grouping.
Each rule permits 64 expression nodes and depth eight; a program permits 32
rules, 16 states and 8192 canonical UTF-8 bytes. States have unique ASCII names
of 1–24 lowercase letters, digits or hyphens, starting with a letter.

Observations are sampled after shield regeneration and before movement. Enemy
range is production DzFromBrcBrc distance to the nearest active group permitted
by this player's attack mask, independent of preferred target category. No enemy
is represented by -1; every direct range comparison then returns false. NOT
still negates that false result. Weapon reach is the greatest native weapon
range, zero for an unarmed group. Enemy-in-range is one only when a hostile group
exists and positive weapon reach covers that distance; it is not a hit prediction.
These are visible tactical board observations, not access to hidden game state.

States are declared before rules; the first declaration is initial. A rule can
apply in any state or name one state. Rules are evaluated in written priority
order; the first match supplies orders and optionally performs one transition.
There is no same-round transition chaining. The action belongs to the matched
rule. Entry round resets on every explicit transition, including a self-transition.
State-rounds is displayed/evaluated before the transition, clamped to 0–15; it is
zero in round one and one in the round after an explicit transition. With no
states it measures elapsed battle rounds. No match retains state and orders.
Withdrawal remains irreversible even if later rules request another tactic.

Each group owns its state for one battle. Every individual or batch trial starts
fresh. Replaying reads captured observations and programs; rewinding does not
run the controller backwards. Missing traces are explicitly identified.

## Interaction and completion evidence

These Observed acceptance criteria belong to the parent M14 stories. Tests are
in [battlelab.cpp](../tests/compat/battlelab.cpp) and the workbench smoke harness
in [battlelabmain.cpp](../src/ui/battlelabmain.cpp).

| Criterion / story | Given / When / Then | Rule and evidence |
| --- | --- | --- |
| <a id="m14-lab-ac01"></a>**M14-LAB-AC01** / [M14-US05](M14-battle-planning-and-review.md#m14-us05) | Given a saved program, when loaded, edited or deleted, then existing fleet/report copies retain their original values. An empty override remains distinct from inheritance. | EffectiveProgram, Commit; TestComparisons, GoalProgramTimer, TestProgramsAndBatches |
| <a id="m14-lab-ac02"></a>**M14-LAB-AC02** / [M14-US05](M14-battle-planning-and-review.md#m14-us05) | Given invalid text, a name collision or failed publication, when editing/saving, then reject invalid input, confirm replacement and retain the prior published library on failure. | Commit; JSON/native-file adapter; LibrarySmokeTest and storage contract checks |
| <a id="m14-lab-ac03"></a>**M14-LAB-AC03** / [M14-US06](M14-battle-planning-and-review.md#m14-us06) | Given an interrupted pair, when reopened/resumed, then complete B using the same input and seed; exclude unpaired A from differences. A/A results match. | Schedule, Seed, PairPrefix, Pairs, Difference; TestComparisons, GoalComparisonTimer |
| <a id="m14-lab-ac04"></a>**M14-LAB-AC04** / [M14-US06](M14-battle-planning-and-review.md#m14-us06) | Given a saved report, when opening/exporting, then retain its snapshots and results; a changed engine blocks replay/resume but allows inspection. | Compatible; TestComparisons and comparison UI guards |
| <a id="m14-lab-ac05"></a>**M14-LAB-AC05** / [M14-US07](M14-battle-planning-and-review.md#m14-us07) | Given replay and a selected group, when stepping/seeking/rewinding, then highlight only the rule for that round, explain no match/withdrawal and retain captured programs after edits. Inactive groups remain selectable. | TraceRule, EffectiveTactic; ReplayTimer, TestCompoundStatePrograms |
| <a id="m14-lab-ac06"></a>**M14-LAB-AC06** / [M14-US08](M14-battle-planning-and-review.md#m14-us08) | Given grouped Boolean expressions, when switching views or saving, then retain one expression tree and its precedence. Reject excessive depth, invalid ranges and undeclared states. | ValidExpr, ValidProgram, Eval; TestCompoundStatePrograms, GoalProgramTimer |
| <a id="m14-lab-ac07"></a>**M14-LAB-AC07** / [M14-US08](M14-battle-planning-and-review.md#m14-us08) | Given competing guarded transitions, when evaluating a round, then execute at most the first match and reset its timer only on an explicit transition. New groups/trials initialize independently. | First, Init, Elapsed, Transition; TestCompoundStatePrograms |

<a id="m14-lab-ir01"></a>
**M14-LAB-IR01 — Editing and recovery (Observed / Open qualification).**
All controls participate in dialog tab navigation. Errors stay visible and drafts
remain editable; graphical rows scroll, and expression text supports full-width
editing. The initial workbench is 1210×870; tactics is approximately 810×770 and
comparison 930×690 at the default font. Replay adds a 360-pixel inspector.
Software-rendered captures and smoke tests cover these sizes and nested modal
ownership. Native desktop, assistive technology, IME, large text and smaller
display qualification remain Open with S05. No accessibility certification is claimed.

<a id="m14-lab-qr01"></a>
**M14-LAB-QR01 — Bounded work and compatibility (Observed / Open performance).**
Programs and schedules obey ValidProgram/Schedule; validation rejects inputs
before running. Evaluation is deterministic and bounded; stop occurs between
individual synchronous battles. Maximum-workload latency is unmeasured and no
numeric response-time guarantee is asserted. Old schema 1/2 libraries migrate
to schema 3; native combat and game-file layouts must match existing regressions.

The user-facing controls must preserve keyboard/tab access, visible errors,
scrolling, centered dialogs and cancellation. Complex conditions have an editable
expression field in both graphical views; state declarations and rule transitions
also remain editable there. Program comments/formatting are canonicalized.

A/B compares one explicit fleet or design assignment. Fleet comparisons preserve
existing design overrides and report their count. Completed A/B pairs alone enter
paired statistics; a lone completed A is retained for resume/replay. Start new
replaces the current report; Stop returns after the current individual battle.
Reports retain program/setup snapshots, seed schedule, results and engine identity.
Different builds can inspect/export reports but cannot resume or reproduce them.

The focused model passes Dafny 4.11.0 verification (40 verified, zero errors).
Full collection verification/audit and runtime results are recorded in the goal.
