# Game test scaffolding

The scaffolding covers new-game generation, fixed-seed regression comparisons
against the checked-in native baseline. The SDL tutorial and UI workflow runners
live in `tests/compat`; retired native Win32 scripts live in `tests/reference`.

- [Regression guide](REGRESSION.md): scenarios `noai`, `oneai1`–`oneai6`,
  `smallai4`, and `smallai6`, with checkpoints at turns 0, 1, 10, 25, 50, 80,
  100, and 150.
- [SDL tutorial guide](../../docs/NATIVE-TUTORIAL-RUNNER.md): bounded normal-input
  scenarios, including premature Generate rejection.
- [Archived native tutorial](../reference/win32-tutorial/README.md): original
  AutoHotkey gestures, observer and historical qualification records.
- [Save CLI](../savecli/README.md): the standalone Go/Cobra save comparison and
  AI update commands.
- [Precision experiments](PRECISION.md): source-extracted extended-versus-double
  operand sweeps and whole race-calculator comparisons (`make precision`).

## 16-player endurance campaign

Each campaign starts in 2400 with sixteen named, computer-controlled races. The SDL executable and CLI host play separate copies of the same 128-planet galaxy through year 4400.

| Make target | Conditions and required outcomes |
| --- | --- |
| `test-turn-endurance-allied` | Six strategic AIs, four difficulties, mutual Friend declarations, AI alliances enabled and random events disabled. All 16 players must survive and keep submitting through turn 2,000. |
| `test-turn-endurance-competitive` | Same race designs and strategic AI assignments, with random events enabled and alliances off. Combat and player elimination are expected. |
| `test-turn-endurance-stewardship` | The save CLI assigns the game's housekeeping AI to all 16 seats before the first turn. Every race must retain a colony and submit orders, produce resources from turn 25 onward, and advance its own technology by turn 100. |

Run the three campaigns and a focused replay with `make test-turn-endurance`. The focused target, `make test-turn-endurance-parity`, opens the [turn-169 game](fixtures/endurance-turn169.zip) and generates turn 170 eight times per executable. Each repeat restores the original bytes at the same path. The first SDL and CLI results are compared with each other and each later result is compared against the same executable’s first run. In the observed failure, planet 0 changed hands on some SDL launches and remained with Kestrel on others. The runner retains each repeat’s output when given a work directory. [Issue #106](https://github.com/madebyjeffrey/sdl-stars/issues/106).

For the original 150-turn reproduction, run `endurance.py` with the host, desktop and save CLI paths followed by `--mode replay --replay-from 100 --through 250`. The [turn-100 archive](fixtures/endurance-turn100.zip) retains the Easy Packet Physics campaign that produced the turn-169 fixture. The first observed pair agreed through turn 169. Some later pairs agreed through turn 250.

The campaigns and replay also run under `make test-workflows` and the external-workflow portion of `make test-coverage`. To retain the game files and reports in a new directory:

```sh
make test-turn-endurance ENDURANCE_OUT=dist/scaffold/endurance-run
```

The nightly **Stars Linux campaigns** workflow includes all three 2,000-turn campaigns and the parity check. To run it on demand, select a branch in **Actions → Stars Linux campaigns → Run workflow**. The run uploads its test report and log. See the [campaign guide](../campaigns/README.md#github-actions).

The [universe definition](fixtures/endurance/game.def) uses sixteen checksummed race files. All ten primary traits appear. The six repeated primary traits have different growth rates. The first seat uses a race file because the game's definition reader requires one there. The native race unit case `sixteen distinct computer race designs round-trip for the endurance campaign` checks the advantage points and writes the designs under its working directory's `work/endurance_races`. The allied setup applies the Friend declarations to the opening host and player saves through the native JSON converter and checks the saved stances. The optional `--mode allied --easy-packets` variant changes just the Packet Physics controller's difficulty from Tough to Easy. The stewardship setup uses its Easy opening before assigning the housekeeping controllers.

At 15 checkpoints, the independent save reader compares the universe, host, 16 player turns and 16 AI histories. Each living seat's file must identify the right race, player and year. Its AI history must be marked submitted for the preceding turn. Each living player's public scoreboard must agree after scores open. The two strategic campaigns must expand and advance technologically by turn 100. Eliminations follow the player record: a survivor may own fleets without a colony.

Every checkpoint reopens the preceding save. Turns 1,023–1,025 and 1,999–2,000 are checked individually. After turn 2,000, each executable reopens a copy of the other's family and generates turn 2,001. Each handoff is compared with a same-host continuation from the identical turn-2,000 input. The original turn-2,000 saves remain available.

The runner records each completed checkpoint in `report.json` and saves a replayable host family under `checkpoints/`. A semantic difference records the affected files, preserves the first divergent SDL checkpoint and full comparison in `first-difference.txt`, and lets both games continue. The run returns failure if any checkpoint differs or a survival requirement fails. A missing or unreadable required save stops the affected run and preserves its files.

The [recorded endurance results](../../docs/SDL-STARS-WORKFLOW-TESTING.md#2000-turn-endurance-campaign) include the final colonies and fleets, file comparisons, measured coverage and the two regressions.

## Layout

```text
tests/scaffold/
  regression.py                  Checkpoint generation, comparison, and tracing
  regression_trace.c             Optional native trace wrappers
  fixtures/newgame/tiny/         Single-player game.def and humanoid.r1
  fixtures/regression/           Fixed-seed AI scenario definitions and report

tests/compat/                   SDL wrapper, product workflow and tutorial tests
tests/reference/win32-tutorial/ Retired native harness and gesture references

tests/savecli/                  Standalone save CLI module

dist/                          Generated builds, tools, and run artifacts (ignored)
  stars-save                    Save CLI executable
  scaffold/newgame/run/         Recreated by the default smoke-test run
  scaffold/tutorial/            Retained tutorial results by timestamp
```

Keep fixture inputs in `fixtures/`. The Makefile's regression runs in
`dist/scaffold/regression/native`. The original game's checkpoints in
`fixtures/regression/original/` are frozen: the DOSBox setup that made them
is no longer kept (see [REGRESSION.md](REGRESSION.md)).

## Regression and tutorial commands

Run from the repository root:

```sh
make compile
make regression
make regression-quick
make tutorial
make tutorial-reject
```

`make regression` builds the fixed-seed SDL release client and
`dist/stars-save`, deletes and restages `dist/scaffold/regression/native`,
runs every scenario in the native baseline through turn 150, and compares the
run with `fixtures/regression/native/`. Any difference exits nonzero; the
report is `dist/scaffold/regression/comparison.json`. `SCENARIOS="noai
smallai4"` and `THROUGH=10` limit the run, and `make regression-quick` is
smallai4 through turn 10. After a full run that moves the baseline on
purpose, `make regression-export` replaces the baseline with it.

The tutorial targets run the bounded SDL checkpoints registered by CTest.
The SDL runner guide describes exact coverage and retained results.

## New-game workflow checks

The SDL CTest suite runs `run_newgame.py` through `stars-compat-client-startup`.
It checks the actual title screen, Basic/Advanced creation and picker cancellation,
including Unicode output paths. See [gameplay qualification](../../docs/GAMEPLAY-QUALIFICATION.md).
The previous Wine-only `newgame.sh` is archived with the native tutorial harness.
