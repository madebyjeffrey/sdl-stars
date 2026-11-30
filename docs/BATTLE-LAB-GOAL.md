# Goal: build, compare and explain programmable fleet tactics

Status: all five milestones implemented and runtime checks pass; final closure
is blocked by collection-wide formal verification outside Battle Lab.
Requested and implemented 2026-11-16. This file records delivery and evidence.

## Outcome

A player can save reusable tactics, compare alternatives fairly, inspect why
ships acted as they did, and develop compound and stateful behaviours through
equivalent text, ladder and function-block editors.

The goal is complete when all five milestones and their verification gates are
complete. Deliver them in order, keeping each increment usable independently.

## Starting point

The [current workbench](BATTLE-LAB.md) provides fleet generation, a design/setup
library, seeded batches, replay, fleet programs with design overrides, ordered
single-condition rules and separate decision traces. Three editors share one
program model. Existing programs and saved libraries must remain usable.

Planning reference: checkout `66ba0a5a` plus ongoing workspace changes. Inspect
the current source before implementation; this reference is not a clean release
or a substitute for a fresh review.

## Milestones

### BL-G1 — Named program library

- [x] Save, open, rename, duplicate and delete named tactics independently of ships.
- [x] Assign a saved program to a fleet or selected design, preserving the distinction
  between inheritance, an explicit empty override and a populated override.
- [x] Make assignment copy the program initially: editing/deleting a library entry
  must not silently alter fleets or previously recorded experiments.
- [x] Provide collision handling, cancellation and failed-save recovery consistent
  with the existing library. Read earlier library versions without losing data.
- [x] Verify round trips, invalid input, inheritance, independent copies and save failure.

### BL-G2 — Paired A/B experiments and saved reports

Depends on BL-G1.

- [x] Choose baseline A and candidate B programs and an explicit assignment scope
  (selected fleet or selected design). Show which design overrides remain effective.
- [x] Hold ships, players, teams, technology, opponents and seed schedule constant;
  run both variants for every seed from owned input snapshots.
- [x] Report per-seed and aggregate differences in survivors and resource losses,
  including sample count, spread and the direction of improvement for each measure.
  Do not equate survival or withdrawal with victory.
- [x] Preserve completed pairs when stopped; label incomplete pairs and exclude
  them from paired summaries. Restart/resume behaviour must be explicit.
- [x] Save and reopen comparison reports with complete inputs, both programs,
  completed results, seed schedule and engine/build identity. Offer a readable export.
- [x] Replay either member of a pair from its snapshot. Detect build mismatches
  rather than promising identical results across engine revisions.
- [x] Verify A-versus-A equality, identical initial seeds, individual-run agreement,
  snapshot isolation, interrupted runs and report round trips.

Matching seeds pair the initial random streams; different tactics may consume
random numbers differently. Reports must not claim identical random events.

### BL-G3 — Decisions alongside replay

Depends on BL-G1 and BL-G2.

- [x] Show the selected group's program beside replay, highlighting the evaluated
  rule and observed values for the displayed round.
- [x] Explain inheritance/override, no match, retained orders and irreversible
  withdrawal. Use the program captured for that run.
- [x] Keep highlighting synchronized during stepping, playback, seeking, rewind
  and switching groups, including destroyed or withdrawn groups.
- [x] Work for ordinary runs and both A/B variants; gracefully show no trace for
  older recordings that lack decision data.
- [x] Verify trace/replay alignment and that later library or design edits cannot
  change the explanation of an earlier run.

### BL-G4 — Compound conditions and useful combat observations

Depends on BL-G3.

- [x] Add AND, OR and NOT with explicit grouping and one shared expression model.
- [x] Add useful bounded observations, starting with enemy range and weapon reach.
  Define units, target selection, absent-enemy behaviour and observation timing
  before implementing them; expose only information legitimately available to ships.
- [x] Make all three views edit and display the same expressions. Reject unsupported
  constructs instead of silently changing their meaning on a view switch.
- [x] Bound nesting and evaluation work; retain clear validation and error locations.
- [x] Verify operator precedence, grouping, boundaries, missing observations,
  backward compatibility and cross-view semantic equivalence.

### BL-G5 — Persistent tactical state and transitions

Depends on BL-G4.

- [x] Add named states, explicit guarded transitions and bounded round timers,
  supporting behaviours such as approach → engage → withdraw.
- [x] Define initialization, transition priority, action timing and timer reset rules
  before implementation. State belongs to each combat group within one trial;
  sharing a program must not share mutable state between groups or trials.
- [x] Represent states and transitions in text, ladder and function-block views
  through the shared model, preserving deterministic execution.
- [x] Explain state changes and timer values alongside replay and preserve them
  in the recorded experiment's explanation data.
- [x] Verify initialization/reset, simultaneous matching transitions, timer boundaries,
  rewind, repeated runs and isolation across ships, players and batch trials.

## Delivery and completion gates

- [ ] Each milestone has implementation, focused tests, documentation and a recorded
  verification result. Track blockers and partial completion here without marking
  planned behaviour as implemented.
- [x] Before adding language semantics or report contracts, follow the repository's
  [specification workflow](../spec/AGENTS.md): define authoritative rules and identify
  test/model coverage and external boundaries. Resolve open semantics explicitly.
- [x] Use the existing C++20 modules and the new [C++ controls](CPP-CONTROLS.md)
  where appropriate. Coordinate ownership with concurrent UI work; preserve others'
  changes and use separate build directories when needed.
- [x] Keep ordinary game combat and game-file layouts unchanged. These programs
  remain workbench features unless a separate integration is requested.
- [x] Build with strict warnings, run relevant desktop/host units and UI checks,
  tutorial checkpoints and the required full native/host regressions. Record actual
  results and distinguish automated captures from native desktop verification.
- [x] Exercise keyboard navigation, focus, scrolling, dialog placement, cancellation
  and readable errors. Keep common workflows simple as language power grows.
- [x] Update the usage guide, changelog and roadmap for each delivered increment.

Freely wired graphs, unrestricted scripting, new movement physics, cross-ship
messaging, automatic tactic optimization and normal-game integration are outside
this goal. Equivalent editing of compound expressions and explicit state machines
is included; arbitrary graph equivalence is a separate design problem.

## Delivery evidence (2026-11-16)

The [usage guide](BATTLE-LAB.md) explains all controls, schema migration and the
bounded language. [M14's companion](../spec/M14-battle-lab.md) maps the workflows
to stable acceptance criteria, canonical semantics and external obligations.

| Milestone | Implementation | Focused evidence |
| --- | --- | --- |
| BL-G1 | Named copies in schema 3, independent assignment, rename/delete/collision handling | Program/library contract checks; GoalProgramTimer CRUD, view switching and copy isolation; versions 1/2 migration |
| BL-G2 | Explicit fleet/design A/B assignment, owned inputs, stop/resume, saved reports/export and build guard | TestComparisons; GoalComparisonTimer interruption, reopen/resume, A/A, save/export and both nested replays |
| BL-G3 | Optional VCR inspector, captured program and round decisions, selectable inactive groups | ReplayTimer checks selection/step/end/rewind alignment; result snapshot isolation |
| BL-G4 | Shared bounded expression tree, AND/OR/NOT, range/reach observations | TestCompoundStatePrograms precedence/grouping/absence/bounds/round trips; graphical/text edit equivalence |
| BL-G5 | Per-group state, one guarded transition per round, entry timers | TestCompoundStatePrograms initialization, priority, no chaining, self-transition reset, bounded timers and repeated runs |

Runtime verification:

- Strict macOS SDL Debug build succeeds, including the normal
  `dist/macos-sdl-debug/bin/stars-battle-lab` executable.
- 33 selected desktop checks pass: 19 game units, tutorial, workbench,
  resources, controls, popup/list/combo/edit and compiler policy checks. The
  additional module-import policy check also passes (34 unique selected checks).
- The normal build passes the workbench contract/UI, complete resource inventory
  and module-import checks. Resource inventory is 42 dialogs and 427 controls.
- All 37 host checks pass. Full native Release and host Debug regressions each
  match 519 checkpoints, with zero differences/errors or skipped inputs. Native
  reports 29 existing unused-storage warnings; host reports 35. Baselines unchanged.
- Software/dummy-backend captures were inspected for compound/state editing,
  comparison results and the populated VCR inspector. Native macOS interaction,
  Windows/Linux desktops, assistive technology and smaller displays remain
  unqualified; these are platform qualification limits, not claims of verification.

The focused Battle Lab model passes Dafny 4.11.0: 40 verified, zero errors;
audit reports zero findings. Collection links/IDs pass: 3,209 links/includes
and 804 requirements. A separate audit of every collection file printed
`Dafny auditor completed with 0 findings`; its process did not exit afterward
and was interrupted, so this is not a clean process-exit check. The
collection-wide verification gate remains open: with Dafny 4.11.0
and Z3 4.12.1, `python3 tests/spec/verify.py --time-limit 120 --progress Symbol`
finishes with **13,266 verified, nine errors and three timeouts**. All failures
are outside the new Battle Lab model:

| Existing model | Failing obligation |
| --- | --- |
| S02-layout / LayoutVectors | ReadPlacement literal witness, line 110 |
| S02-profile-io / Execute | Recursive-call precondition, line 103 |
| M08-terraform-selection / Vectors | Signed Score witness, line 242 |
| S02-profile / ParsingVectors | Parse literal witness, line 119 |
| M01-import-publication / Vectors | Four status/map obligations, lines 209–211 |
| M19-construction-buildability / MetadataVectors | Pow2 constants, line 99 |
| S05-control-layout / ShrinkShare | Timeout (concurrent controls work) |
| M19-native-growth / Vectors | CarryGrowth witness timeout, line 129 |
| M09-host-production / PackedRoundTrip | Packed-field arithmetic timeout, line 181 |

Earlier attempts with the system Z3 5.4.1 timed out in other existing models,
including Catalog, even with a 180-second limit. Temporary-copy proof-hint
experiments resolved some obligations but did not establish a clean collection
run. No unrelated specification was changed, no assertion was removed, and no
proof was replaced with an assumption. These failures require a separate
collection proof repair before the final completion gate can be checked.

Verification used isolated Debug, Release and host build directories to avoid
interfering with concurrent work. Disk exhaustion interrupted a build and the
last host scenario; only this task's generated build outputs were cleaned, and
the host run resumed from its last captured checkpoint before the full comparison.
An unrelated concurrent controls integration needed `.data()` when passing the
compressed Relations title to GroupBox; that narrow build fix was retained.
No source, saved user library, baseline or other chat's work was reset.

