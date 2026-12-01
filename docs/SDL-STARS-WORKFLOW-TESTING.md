# SDL-Stars workflow tests and coverage

The two-player exchange now covers late submissions, duplicate delivery, automatic generation, a second year, and verification in both players’ reopened turns. A separate journey follows a newly named ship design from the designer to a colony queue and then into the fleet that received the finished ship. The [original audit](SDL-STARS-COVERAGE.md) describes the starting point.

## November 29 campaign recheck

The initial recheck on macOS arm64 passed 117 of the 125 existing labelled campaigns. Ship-design retirement and orbital bombing brought that to 119 of 127. All 48 existing Python-driven desktop campaigns passed, including the inbox, stale submission, score chart, middle-button ruler, missed-turn and keyboard battle-plan journeys. Both native regression runs matched 519 of 519 saves, with 31 unused-storage warnings each. The Debug build, 20 SDL unit tests and both native tutorial checkpoints passed.

The coverage below merges passing campaign profiles against the test-disabled SDL, CLI host and Battle Lab executables built with Homebrew LLVM 23.1.6. Shared source counts once. The total includes the labelled tests, both native regressions, the six alternate worlds, binary, JSON and CBOR gameplay, and the three principal endurance worlds through turn 250. All 513 decoded comparisons across the six alternate worlds agreed through their scheduled endpoints, including turn 200 for the 16-player league. The longer November 22–23 profiles were built from different sources and compiler inputs, so their counters stay with the historical results.

| Area | Lines | Branch outcomes | Additional lines / outcomes for 80% |
| --- | ---: | ---: | ---: |
| Desktop UI | 27,166 / 37,148 (73.13%) | 12,251 / 21,456 (57.10%) | 2,553 / 4,914 |
| Turn generation | 4,834 / 5,171 (93.48%) | 2,810 / 3,226 (87.10%) | 0 / 0 |
| Other game logic | 28,149 / 34,471 (81.66%) | 16,007 / 22,040 (72.63%) | 0 / 1,625 |
| All mapped product code | 71,074 / 92,076 (77.19%) | 38,791 / 61,890 (62.68%) | |

`SatisfyOrders` reached 873 of 894 lines and 598 of 636 outcomes. The desktop game's largest branch gaps were `libraryui.cpp` (1,389), `mdi.cpp` (775) and `tutor.cpp` (603). Nine existing library and session checks outside the campaign label passed and added 142 outcomes in `libraryui.cpp` when combined with the campaign profiles. The two standalone Battle Lab journeys also passed.

| New case | Saved-turn evidence |
| --- | --- |
| `ui_harness_retire_design` | Build a copied design, queue a second ship and decline deletion. The design, built fleet and queued order survive. Confirm deletion, save, reopen and generate the next turn. The host and player files agree that the design, ship and queued order are gone, while the original design's ships survive. Adds 75 lines and 35 branch outcomes. |
| `host_cli_turn_orbital_bombing` | Contrast a friendly orbit with conventional, defended, smart and retro bombing, plus the loss of a colony. Reconcile the paired player notices with population, installations and environment in the host and colony owner's returns. Adds 23 lines and 21 branch outcomes. |

The eight failing contracts reproduced last week's observations. They cover fleet-ID ordering in a long convoy (#112), shipyard capacity notices (#111), new minefield notices (#114), three-way landing casualties (#119), draft orders treated as submitted (#115), the final minefield slot (#121), deferred battle orders without a notice (#123), and dispatch cargo quantity depending on fleet ID (#124). The failed cases contribute zero coverage. [Turn-generation evidence](SDL-STARS-TURN-GENERATION.md)

The allied, competitive, stewardship and Easy Packet Physics worlds matched all 34 save files at each fresh checkpoint through turn 250. The frozen turn-169 replay also matched across eight launches per executable. Last week's full endurance profiles contain the turns through 2,000 and the turn-2,001 handoffs. The last 1,500 years added only 269 lines and 263 branch outcomes across the three main games. Their simulation-only union reached 34.38% of product lines and 27.64% of branch outcomes. [Full endurance results](#2000-turn-endurance-campaign)

### Tutorial and library follow-up

The Stargate cycle completes tutorial pages 51–54 through normal input and stops at page 55 in 2421. It verifies the in-session Hide and Help recall on page 53, the Stargate 100/250 installed at Stove Top, and the two original freighters carrying 210 kT of colonists each toward Wallaby and Oxygen. Page 54 adds a third repeat route with the `DropCol` transport preset. [Native tutorial runner](NATIVE-TUTORIAL-RUNNER.md)

The orders-export recovery campaign declines a conflict after the exporter corrects the suffix to `.x1`, compares the managed save and external files byte for byte, then retries explicitly. It decodes the new draft waypoint and compares the actual fleet movement in the host and player saves after reopening the managed game and generating a year. [Desktop harness](../tests/ui/README.md)

Using the same product mappings, the Stargate cycle adds 182 lines and 140 branch outcomes. Orders-export recovery adds four lines and ten outcomes. Campaign coverage reaches **71,260 / 92,076 lines (77.39%)** and **38,941 / 61,890 branch outcomes (62.92%)**. Desktop UI reaches 27,325 / 37,148 lines (73.56%) and 12,352 / 21,456 branch outcomes (57.57%).

The macOS Debug run passed **121 of 129 labelled campaigns**, including both additions. The same eight host contracts failed. The three native tutorial cases and 20 SDL unit tests passed. The Release native regression matched all 519 reference files with 29 unused-storage warnings.

The turn-generation follow-up exercises Alternate Reality mining at an inhabited planet with an ordinary race and an idle fleet as controls. It verifies the mining orders, mineral balance and refusal notice. [November 29 turn-generation follow-up](SDL-STARS-TURN-GENERATION.md#november-29-turn-generation-follow-up)

## Passing coverage

The [turn-generation audit](SDL-STARS-TURN-GENERATION.md) has the latest host outcomes, failures and coverage. The [three-area campaign audit](#player-and-host-campaigns-against-an-80-target) records the preceding UI, core and turn-generation measurement. The figures below are from the earlier full-suite run.

Passing tests increased SDL-Stars from **80.55% to 87.35% line coverage** and **69.25% to 75.48% branch coverage**. That adds 6,253 lines and 3,846 branch outcomes. The 90% / 80% gate still fails. It needs another **2,434 lines and 2,791 branch outcomes** on this build.

| Scope | Lines | Branch outcomes |
| --- | ---: | ---: |
| All native products | 80,324 / 91,953 (87.35%) | 46,590 / 61,726 (75.48%) |
| Desktop executable only | 77,841 / 89,312 (87.16%) | 44,740 / 59,316 (75.43%) |
| Game core | 35,694 / 39,584 (90.17%) | 20,708 / 25,180 (82.24%) |
| Game UI and workbench | 30,430 / 37,152 (81.91%) | 14,617 / 21,448 (68.15%) |
| SDL Win32 wrapper | 11,573 / 12,471 (92.80%) | 9,748 / 13,224 (73.71%) |
| Platform and persistence | 2,460 / 2,551 (96.43%) | 1,431 / 1,770 (80.85%) |
| Host entry and UI stubs | 167 / 195 (85.64%) | 86 / 104 (82.69%) |

Functions reached 3,331 / 3,601 (92.50%). Regions reached 64,372 / 75,716 (85.02%).

The [per-file results](SDL-STARS-WORKFLOW-COVERAGE.json) record the denominators, covered counts, test results, issues and hashes. The platform was macOS arm64 using Homebrew LLVM 23.1.5. The union counts shared code once across the SDL game, CLI host and Battle Lab. Both audits used the same three test-disabled binaries and the same 222 mapped source files. All product and source hashes were checked again.

A fresh run of the full Make target reached **80,020 / 91,953 (87.02%) lines** and **46,408 / 61,726 (75.18%) branch outcomes** by itself. The cumulative totals above also include earlier passing runs on the same products and individually rerun contracts. The full run started before the newest tests were registered. Separate passing runs include fleet-to-fleet cargo, interrupted and automatically routed production, score victory, split-fleet pursuit, the Tiny homeworld checks, colony information popups, Mystery Trader meetings, campaign messages and detached AI histories. The CTest counts below include the full verification runs and the separately registered routed-construction case.

## What the workflows exercise

| Player or host action | Evidence checked at the boundary | Result |
| --- | --- | --- |
| Two humans start a game, issue orders and hand a turn back and forth | Separate directories for both players and host. A assigns a waypoint and composes a private message. B queues a scout and changes a colony setting. Both save and submit, export and deliver byte-identical orders. Host has only A's orders after the first import. Generate once, deliver the next turns, retire the old orders, reopen the correct game, player and year, and verify the actual effects. | Pass. Reading B's inbox is an independent failure below. |
| Import or reopen an existing managed game | Independently runnable cases cover first-turn selection, duplicate names, revisions, library roots, uppercase file extensions, latest-player selection, title-screen and external-file startup, later turns, duplicates, conflicts, backup preservation, and failures publishing or restoring an update. | Positive and update/conflict cases pass. Two New Game failure paths and four switch/retry variants fail. |
| Play through the tutorial | The long observer checks 513 actions through page 50 across 18 generated years. Checkpoints cover scouting, colonization, cargo, split/merge, fleet orders, queue templates, research, terraforming, combat replay and reports. It also tries to generate with an unfinished task. | The manual-action observer passes through page 50. An independent SDL run tests Panic → cancel, redo, recall and Complete Turn, verifies each year, reaches page 80 and exits the tutorial in 2437. The assisted run does not demonstrate every manual action on pages 51–80. |
| Inspect the galaxy and change a saved game setting | Visit all nine map zooms while preserving planet world coordinates, then open planet, fleet, other-fleet and battle reports without changing year. In a separate run set distinct research choices in JSON, CBOR and binary, save, return to the library and resume the same game, seat and year. Check the on-disk representation and reopened selection each time. | Pass. |
| Operate the command-line host | Create a game using a BOM-prefixed INI, override its format during generation, convert the result, export ordinary and per-player reports and check whether validation exposes names according to settings. Reject invalid input and command-line options. Compare forced and conditional hosting of multiple games with individual runs. | Configuration, reports, rejections and forced batch pass. Conditional batch advances an ineligible game. |
| Generate turns under alternative rules | Six seeds vary map geometry and seven switches. Five worlds have seven players. A full 16-seat league has one human, 15 AI seats with mixed skill levels and all victory rules enabled. Decode the intended initial settings, clone each world, then run three worlds through turn 40 and the contested, frontier and league campaigns through turns 1, 40, 80, 120, 160 and 200. Compare the complete save families and independently check the game ID, latest turn, all player seats and AI histories. | 513 / 513 decoded comparisons match. The receipt records unused-storage warnings per checkpoint. |
| Compare Battle Lab tactics and recover a partial experiment | Reject zero pairs. Use the same fleet program for A and B as a control, stop partway through 20 pairs, save, reopen and resume. Verify seed spacing of seven, identical survivors and resource losses for every pair, and preservation of the original partial report. Export a readable summary and replay both variants through the VCR. | Pass. The existing battle, decisions and replay smoke journeys also pass. |
| Continue a multiplayer campaign | In year two the conditional host waits after one player submits twice, advances after the other submits and stays at that year on retry. Both players reopen the new turn. An independent SDL auto-host polls for the late file and delivers the expected first-year results. | Current submissions and auto-host pass. Substituting stale orders is tracked in #100. |
| Create a design and build it | Cancel a copied design, copy again and name it in UTF-8, identify the design in the colony's production list by name, queue it, save/reopen, generate and decode the returned turn. | One new design ID has the original hull and installed components, one ship built and one present in a fleet at the ordering homeworld. |
| Set routes and reorganize fleets | Add two waypoints, drag the last onto its predecessor, decline and accept removal, restore and reopen the route. In a late-game turn split an isolated multi-ship fleet, cancel a merge, recombine all ships, rename the fleet in UTF-8, save and reopen. In a separate run, transfer one ship of each of two different designs between two orbiting fleets, cancel, repeat, save and reopen. Check all 16 design counts on both sides. In another populated turn, exchange ironium and boranium with the colony, cancel, commit, then reopen the save. | Cargo is conserved on both sides and both saved amounts agree. Exact route, initial fleet ID, single restored fleet and saved name agree. |
| Use a populated galaxy map and reports | In a private copy of the checked-in smallai6 turn 80, expose one AI observer as a playable seat. Sort planet, fleet, other-fleet and battle reports both ways and toggle columns. Play and rewind each of nine battles and match its identity to the decoded record. Cycle map layers, layouts and draggable splitters. Inspect colony and survey details. Find a planet by full name and unique prefix, locate a fleet by name and three numeric forms, and correct an unsuccessful search. Cycle every object at a shared location, pick the planet, four named fleets and the minefield from its popup, and distinguish fleet and minefield details. | Report membership, lexical planet order, battle identities, splitter movement and map-state checks pass. Middle-button measurement and score chart selection fail separately. |
| Choose technology, research and designs | Traverse component categories with and without availability filtering, cycle ship and starbase catalogs including observed enemy designs, reject saving an engineless hull, move research allocation to both limits, change fields, save and resume. | Technologies wrap in category order. Available parts are a subset of the full catalog. Projected spending follows the allocation, and the selected field, 99% budget and next-field choice survive reopening. |
| Generate legal races, galaxies and battles | Sweep 256 deterministic race seeds, check playable points, traits, and environment ranges. Edit all wizard traits and cost fields. Reject 25 malformed definitions and create games spanning five galaxy sizes and 1–16 seats. Create a ten-human-seat game from ten saved race designs, one per primary trait. Verify the six starting technology levels, homeworld and extra colonies for each seat, host the year, and reopen all ten returned turns. Run independently generated Battle Lab opponents twice. | Race designs agree on regeneration. Each valid game has the specified rules, participants and distinct homeworlds. Generated fights reproduce the replay and per-design survivor counts. |
| Execute transport and stargate orders | Seed a fresh game for each of 16 transport cases, save, generate and reload. Check ten cargo actions including exact, percentage, wait, dunnage and reserve limits. In the SDL client, exercise all ten waypoint tasks, apply the four cargo presets and store, restore or cancel a custom template. Exercise short and long gate crossings and overloads using fixed expected damage/refusal cases and actual fleets. Gift fleets between two human seats in both directions, and test refusals by AI, a hostile player, and when colonists are aboard. | The recipient gets exactly three ships of equivalent design and the original cargo on acceptance. The original fleet and cargo remain with the donor on refusal. Cargo quantities after hosting and the gate results agree with the expected boundary cases. |
| Export the tasks assigned to real fleets | Put six distinct transport orders into a player turn, convert to binary and back, verify each order and quantity, export the extended fleet report and identify each row by fleet number. Check the reported waypoint and ETA for waits, colonization, patrol and the three mineral presets in unit tests. | Ordinary load, unload, dunnage, reserve and fuel quantities pass. The exact-load, percentage and fuel-wait regressions below fail after the saved values round-trip correctly. |
| Preserve established behavior across platforms' shared game code | The full native regression checks nine fixed-seed scenarios through turn 150 against the checked-in native baseline, separately through the SDL and command-line executables. These comparisons complement the new desktop-versus-host comparisons, whose executables share simulation code. | SDL 519 / 519 and host 519 / 519 match. Each reports 29 unused-storage warnings, zero differences/errors and zero skipped reference inputs. |

Sixteen portable SDL wrapper contracts now run on macOS, including window state, capture, dialog navigation, the compatibility file picker, scrolling, timers and drawing. All sixteen passed with dummy video.

A fleet-to-fleet Cargo dialog journey transfers colonists to a second fleet and fuel back to the first. It compares both fleet IDs and all five cargo fields against the turn file, checks cancellation, then accepts, saves and reopens. The colony dashboard journey also checks nine information popups against the player turn and the planetary component catalog, including the homeworld’s three minerals, installations, research resources, scanner and defenses.

A second ten-player game uses a Tiny galaxy. Each race purchases higher starting technology for three expensive fields, stacks both propulsion traits, and chooses low starting population. Checks cover all five leftover-point selections, installations (including the Alternate Reality exception), starting technology, a single homeworld per player and all ten returned turns.

A separate construction journey sets a colony route, builds a ship and verifies its two saved waypoints and the host’s routing message. It clears the colony route, hosts again and observes the existing ship moving toward its original destination. A production test orders 25 additional ships of the newly built design. After generation it reconciles completed hulls with the outstanding quantity, cancels and then accepts removal, and verifies the next returned year adds no hulls. A pursuit test checks all five qualifying target classes after a split, then adds an escort and repeats. Disabling automatic tracking preserves the original target.

The score-victory host test follows tied human players and a clear score leader across the victory year. It checks both seats’ rankings and winner flags, the human player’s announcement, a deferred declaration and continued play.

Twelve Mystery Trader encounters use real freighter capacity and test offers one kiloton below and exactly at the threshold, repeat visits, diminishing technology awards, new parts and a fully fueled rescue fleet. Player-message tests check named winners, packet losses and a UTF-8 enemy starbase design. Detached AI histories for all six seats round-trip byte for byte. The five histories with AI payloads require a layout hint when detached and produce the same JSON as conversion beside the original host.

The message-filter unit contract sets and clears each member of 16 groups, including singular and plural production events, cargo transfers, bombing and battle results. It checks the whole saved filter mask after each toggle so unrelated preferences must survive.

The workflows run alongside unit, component, ABI/layout, wire-format, UTF-8, generated-data, resource, ownership, fault-injection, model-witness and regression checks. The earlier baseline also includes serial binary/JSON/CBOR round trips over 519 files and structured-format gameplay. OS-owned pickers, display quality, high-DPI behavior, accessibility and physical input still require the [manual UI testing strategy](MANUAL-UI-TESTING.md).

## Failures with reproducible evidence

In the earlier full-suite run, the macOS desktop passed **207 of 222 CTests** and the host-only build passed **42 of 47**. The 15 desktop failures cover eleven distinct issues. All five host failures also appear on the desktop. Each case below keeps its ordinary failure status.

| Failure | Expected and observed | Reproduce after building |
| --- | --- | --- |
| [#94](https://github.com/madebyjeffrey/sdl-stars/issues/94) Conditional batch hosting advances a game with outstanding orders | Neither game has player-one orders. Run each with `-t -g1` and both host files stay byte-identical at turn 0. Run the same pair with `-t -b games.txt` and the host exits 1 (turn generated). The first stays at turn 0 and the second reaches turn 1. Reproduced with the test-disabled host. The forced-batch control advances both exactly once. | `ctest -R '^host_cli_.*batch$' --output-on-failure` |
| [#95](https://github.com/madebyjeffrey/sdl-stars/issues/95) A player cannot retry a failed Save or Submit during a switch | Block the orders or history destination. The error identifies the correct file and the session preserves the player, planet storage, dirty flag, pending research and unsubmitted intent. Remove the obstruction and retry immediately. All four combinations raise the same write error again and fail to return to the library. | `ctest -R 'newgame_switch_' --output-on-failure` |
| [#96](https://github.com/madebyjeffrey/sdl-stars/issues/96) Failed New Game consumes the requested name | Fail the universe or host write. A previously playable game remains intact and reopens. The failed name retains a transaction directory and lock. A fresh wizard retry with that title chooses **failed-game (Revision 2)**, although the original game was never created. | `ctest -R 'newgame_create_fail_' --output-on-failure` |
| [#97](https://github.com/madebyjeffrey/sdl-stars/issues/97) Reading a delivered private message stalls the SDL client | The returned turn decodes to exactly one message with the expected sender, recipient and full text. In the recipient's message pane, clicking Next stops the UI driver from receiving a snapshot. A fresh client opening a saved copy of that same recipient turn reproduced the timeout at 30 seconds. The observation establishes a responsiveness failure on this path. The underlying call responsible is undetermined. | `ctest -R '^ui_harness_exchange(_inbox)?$' --output-on-failure` |
| [#98](https://github.com/madebyjeffrey/sdl-stars/issues/98) Clearing a report under a dotted parent leaves the file behind | Create the expected `.chk` for an extensionless game basename and call `ClearFile`. Both the SDL and host unit executables leave the report on disk when the parent contains a dot. The test now supplies that directory name explicitly. | `ctest -R '^(sdl_)?test_util$' --output-on-failure` |
| [#99](https://github.com/madebyjeffrey/sdl-stars/issues/99) Progress Timeline chart selection | On macOS the selector opens its popup. Pointer and keyboard input cannot select another chart. Cycling all three outer score views succeeds. | `ctest -R '^ui_harness_campaign_score' --output-on-failure` |
| [#100](https://github.com/madebyjeffrey/sdl-stars/issues/100) Conditional host accepts a stale submission | With both year-two orders current, the host advances exactly once. With only A's orders it waits. Replacing B's orders with the previous year's file also advances it. | `ctest -R '^ui_harness_exchange_(second_year|stale_year)$' --output-on-failure` |
| [#101](https://github.com/madebyjeffrey/sdl-stars/issues/101) Middle-button map measurement keeps input captured | After middle down, movement and middle up between two planets, F5 gets no UI reply. The same measurement using Shift+right releases normally and Research opens. The measuring loop only recognizes right-button release. | `ctest -R '^ui_harness_campaign_(middle_ruler|scanner)$' --output-on-failure` |
| [#102](https://github.com/madebyjeffrey/sdl-stars/issues/102) Exact-load quantities disappear from fleet reports | The source turn contains Load Exactly 42 kT of ironium and 16 mg of fuel. Both Task cells in the exported report contain a dash. Unload Exactly and other quantity-bearing tasks render correctly. Reproduced in the test-disabled host. | `ctest -R '^host_cli_report_(orders|exact_load)$' --output-on-failure` |
| [#103](https://github.com/madebyjeffrey/sdl-stars/issues/103) Two percentage task labels contain an extra percent sign | Two binary orders decode with quantities 42 and 75. The report prints `Fill Up to % 42%` and `Wait for % 75%`. Each label should contain a single percent sign after the number. | `ctest -R '^host_cli_report_(orders|percent)$' --output-on-failure` |
| [#104](https://github.com/madebyjeffrey/sdl-stars/issues/104) A fleet waiting for fuel appears to be patrolling | Give two fleets the same follow-on patrol and a current Wait for 60% order, one for ironium and one for fuel. Both report a delayed destination and no ETA. Only the fuel fleet reports the future patrol as its current task. | `ctest -R '^host_cli_report_fuel_wait$' --output-on-failure` |

Run these CTest commands from the relevant build directory or add `--test-dir dist/macos-sdl-debug`. Each expected failure remains an ordinary failing test. [Host cases](../tests/scaffold/host_workflows.py) · [Two-player exchange](../tests/ui/exchange.py) · [Player-switch harness](../tests/compat/win32_client_startup.cpp) · [Library cases](../tests/compat/run_newgame.py) · [Report cleanup](../tests/unit/test_util.cpp)

## 2,000-turn endurance campaign

The [endurance workflows](../tests/scaffold/README.md#16-player-endurance-campaign) pair a 128-planet galaxy with 16 distinct computer race designs covering all ten primary racial traits. Allied strategic play checks survival and dated submissions. Competitive play permits elimination. Economic stewardship requires each race to retain a colony, produce resources and advance its technology. Each test compares all 34 native game files at fifteen checkpoints. Each executable then hosts turn 2,001 from a copy of each final save.

Measured on macOS arm64 with the Release products. Counts in this table describe turn 2,000. The last two columns count semantically matching save files.

| Campaign | Living players | Players holding colonies | Colonies | Fleets | 15 checkpoints | Both turn-2,001 controls |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Economic stewardship | 16 | 16 | 18 | 50 | 510/510 | 68/68 |
| Allied strategic play | 16 | 4 | 106 | 589 | 510/510 | 68/68 |
| Competitive play | 1 | 1 | 62 | 168 | 510/510 | 68/68 |

At turn 2,000, the sixteen stewardship empires each produced between 948 and 3,434 annual resources. The test reads production from the public scoreboard in each player's return. Four fully researched empires spent zero on research that year while still producing resources.

The additional Easy Packet Physics campaign also ran through 2,000 after its first discrepancy. Both hosts still listed 16 living players. CLI ended with 95 colonies and 562 fleets. SDL ended with 105 colonies and 576 fleets. The final save comparison matched 1/34 files. See the [race rosters, checkpoint results, repeatability measurements and binary hashes](SDL-STARS-ENDURANCE-RESULTS.json).

The instrumented run increased cumulative coverage to **80,453/91,953 (87.49%) lines** and **46,754/61,726 (75.74%) branch outcomes**. It added 129 lines and 164 outcomes to the passing profile above. The instrumented portions were the three 100-turn openings, the competitive game through turn 500, and the turn-2,001 handoffs for each campaign. The 90%/80% gates still need 2,305 lines and 2,627 branch outcomes.

Two focused regressions grew out of these campaigns.

- Cybertron accepted an enemy colony as an offensive packet target and continued to accept it after both players declared each other Friend. This fails the [diplomacy unit test](../tests/unit/test_ai_packet_diplomacy.cpp) on SDL and the command-line host. [Issue #105](https://github.com/madebyjeffrey/sdl-stars/issues/105).
- The frozen turn-169 game gives different owners to planet 0 on repeated SDL launches. In eight runs from identical files at the same path, CLI gave it to Esker eight times. SDL gave it to Esker once and Kestrel seven times. The first CLI/SDL pair agreed on all 34 files. Only 17 matched on the seven subsequent SDL comparisons against its first run. [Issue #106](https://github.com/madebyjeffrey/sdl-stars/issues/106).

### Campaign-only coverage

Each percentage uses the same 91,953 SDL-Stars source lines and 61,726 branch outcomes as the full-suite audit. The table counts native game creation and all 2,000 turns on both SDL and CLI. The combined row counts overlapping execution once.

| Campaign | Lines | Branch outcomes |
| --- | ---: | ---: |
| Competitive | 30,894 (33.60%) | 16,422 (26.60%) |
| Allied strategic | 27,332 (29.72%) | 14,667 (23.76%) |
| Economic stewardship | 16,230 (17.65%) | 7,657 (12.40%) |
| Three campaigns combined | 31,612 (34.38%) | 17,060 (27.64%) |

Turns 501 through 2,000 added 269 distinct lines and 263 branch outcomes to the three games’ first 500 turns. Within the game core, the completed simulations reached 26,690 of 39,584 lines (67.43%) and 14,939 of 25,180 branch outcomes (59.33%).

Campaign setup and native save inspection brought the total to 32,727 lines (35.59%) and 17,672 branch outcomes (28.63%). Both turn-2,001 handoffs exercised paths the workflows had already reached.

The separate Easy Packet Physics diagnostic reached 26,789 (29.13%) lines and 14,227 (23.05%) branch outcomes. It passed all 15 checkpoint comparisons in this instrumented run. All four simulations together reached 31,618 (34.38%) lines and 17,092 (27.69%) branch outcomes. The [measurements](SDL-STARS-ENDURANCE-RESULTS.json) include the diagnostic and each campaign’s core and whole-product counts at all three scopes.

### Player and host campaigns against an 80% target

Before the [turn-generation expansion](SDL-STARS-TURN-GENERATION.md), 52 of 58 player and host CTest campaigns passed on macOS arm64. The figures include those runs and 13 previously validated external gameplay groups on the same binaries. The external groups cover the three 16-player, 2,000-turn games, six alternate universes, native regressions on both hosts, and JSON and CBOR games. The campaigns include native setup and save inspection. Each failed case contributes zero counters.

| Game area | Previous lines / branches | Current lines | Current branch outcomes | Added lines / outcomes | More lines / outcomes for 80% |
| --- | ---: | ---: | ---: | ---: | ---: |
| UI | 71.22% / 55.52% | 27,027 / 37,152 (72.75%) | 12,167 / 21,448 (56.73%) | 566 / 259 | 2,695 / 4,992 |
| Turn generation | 82.76% / 74.56% | 4,326 / 5,158 (83.87%) | 2,427 / 3,200 (75.84%) | 57 / 41 | 0 / 133 |
| Other game logic | 80.78% / 71.88% | 27,910 / 34,426 (81.07%) | 15,857 / 21,980 (72.14%) | 99 / 58 | 0 / 1,727 |

UI includes the standalone Battle Lab entry point, which accounts for 1,454 lines and 1,322 outcomes outside these campaigns. Without that entry point, UI reached 75.71% lines and 60.45% branches. Turn generation covers `turn.cpp`, `turn2.cpp` and `turn3.cpp`. Other game logic covers the rest of `src/core/`, including AI, combat and persistence. The three long simulations alone reached 3.37% / 1.41% in UI, 73.13% / 64.31% in turn generation and 66.57% / 58.60% in other game logic.

Across the whole product, passing campaigns covered **70,137 / 91,953 lines (76.27%)** and **38,140 / 61,726 branch outcomes (61.79%)**. Rerunning the previous 49 cases with the same external profiles covered 69,408 lines and 37,770 outcomes. The new passing cases therefore added **729 distinct lines and 370 outcomes**. The three game areas reproduced the prior baseline exactly. The whole-product baseline varied by 45 lines and 19 outcomes in the compatibility layer's font and edit controls. Filtering to matching LLVM function names and counter layouts reproduced all 222 per-file measurements.

| New campaign | What the test verifies |
| --- | --- |
| Two fleets share a waypoint | Two human players submit orders from the same year. In separate cases the freighter targets the coordinates or a specific allied ship. The submitted target ID and warp, the host and the players' returned positions distinguish the ship that stays from the one that moves. |
| Recover a wreck selected on the map | A freighter chooses salvage beneath a stationary scout using the destination diamond and applies QuikLoad. The submitted order names the wreck. The host and the private turn show exactly the three minerals a matched idle wreck retained after a year of decay. |
| Partial and complete salvage | Starting beside a freshly scrapped colony ship, recover selected mineral quantities or all available cargo. Check salvage from the hull as well as the manifest, annual decay on the remainder and the private cargo record. |
| Remote mining and collection | At an uncolonized planet the freighter can target either the mining ship or the planet to collect ore. Both transfers match an idle freighter's combined surface and cargo balance. After the miner leaves, the freighter cannot load that surface stock. |
| Competing colony landings | Two colony ships land unequal or equal populations, or one arrives empty. Check which world and ships survive. Two follow-ups attempt to colonize the settled world and then land passengers by transport, producing a successful invasion or a successful defense. |
| Orbital terraforming | A Claim Adjuster improves another player's world while friendly. After relations change, a defending starbase prevents degradation. Without the base the environment worsens, then improves after friendly relations resume. Check the owner's environment and the visitor's ship in their private files. |
| Assign and delete a custom battle plan | Copy a plan, set its targets, tactic, opponent and cargo rule, and assign it to a freighter. The host and owner receive the plan. The other empire's turn excludes it. Next year, cancel deletion, then accept and verify the fleet receives the preceding plan. |
| Assign a fleet plan by keyboard | **Fails.** Starting from the same turn, clicking Chicken gives the fleet that plan in the UI, host and returned player file. End and Return on the focused list close it with Default in all three. Reproduce with `ctest -R ui_harness_campaign_battle_plan_keyboard --output-on-failure`. [Issue #108](https://github.com/madebyjeffrey/sdl-stars/issues/108) |

Eight of these nine new CTest cases passed in both ordinary Debug and the instrumented build. The five earlier failures also reproduced under coverage. The [measurement record](SDL-STARS-ENDURANCE-RESULTS.json) lists all 58 outcomes, issue numbers, binary hashes, the 13 external groups and earlier measurements.

#### Earlier campaign additions

The preceding expansion added 1,489 product lines and 925 outcomes over its own same-run baseline.

| Earlier campaign | What the test verifies |
| --- | --- |
| Freighter waits while its escort splits | The first player saves and reopens a partial-load order, then submits a route targeting an allied scout. The ally splits the escort and moves the original. The host and both returned turns agree that the freighter waited and that the detached ship remained at the rendezvous. Releasing the wait next year sends the freighter to that ship with its minerals intact. An idle control accounts for the exact minerals removed from the colony. |
| Allied fleets compete for hold space | A player offers 10 kT of ironium. With 0, 4 or 10 kT of boranium already in the ally's hold, the host delivers 10, 6 or 0 kT. Both players' records and the host agree. Simultaneous orders into the same hold also conserve both minerals. |
| Recover a conflicting turn | After changing research and duplicating a played game, the player imports an older year and exercises Cancel, Import as Separate Copy and Replace. The replacement backup preserves the newer turn and orders. Reopening each copy restores its own year and research budget. |
| Move a campaign to a fresh installation | Rename a played game, cancel an export, export a ZIP and import under a different name. The archive preserves all four game and order files byte for byte. The fresh client resumes the saved research budget and advances another year. |
| Exchange a revised race | Cancel and retry saving a changed energy research cost as a new version. Play a game with the original, export the revision and import it elsewhere. Both games show their own traits and habitable ranges before and after generation. |
| Cross a minefield | Nine seeded host cases compare clear space, friendly passage, safe speed, standard and heavy fields, and four directions of travel through a speed trap. A stopped scout continues its existing route after the field owner grants passage. The host and player files agree on location or loss. |
| Lay and detonate a minefield | A Space Demolition player uses the two starting minelayers to lay standard and speed-trap fields. From that same year, one client orders the standard field to detonate and a control stands down. The ordinary scout is lost only in the detonation. Both minelayers survive, the armed field shrinks further and the speed-trap field matches the control. |
| Rejoin after a missed deadline | **Fails.** One of two human players submits. The host writes one year to the on-time player and both years to the absent player. The on-time client imports successfully. The absent player's library rejects the native combined turn and retains the old year. Reproduce with `ctest -R ui_harness_campaign_missed_turn --output-on-failure`. [Issue #107](https://github.com/madebyjeffrey/sdl-stars/issues/107) |

The other known failures are delivered-message navigation (#97), the score chart selector (#99), acceptance of stale orders (#100), the middle-button map ruler (#101), and missed-turn import (#107).

Earlier additions covered taking over two human seats at turn 169, playing a custom race, a three-year freight cycle, a fleet gift first refused and then accepted, and a loaded Interstellar Traveler using its starting gates.

#### Remaining gaps

The destination picker and speed controls reduced missed outcomes in `ClickInShipOrders` from 166 to 104 of 180. Order replay (`FRunLogRecord`) still misses 171 of 452 outcomes, and transport resolution (`SatisfyOrders`) misses 222 of 622. A high-value remaining campaign is optimal-fuel loading for a multi-leg route. The block that resolves optimal fuel in `SatisfyOrders` received zero visits to its body. Compare sufficient supply, insufficient supply and a route that exceeds the tank capacity, then check departure, remaining fuel and the player's message.

Combining the new profiles with the previously qualified full suite on the same binaries gives **81,035 / 91,953 lines (88.13%)** and **47,107 / 61,726 branch outcomes (76.32%)**. The 90% line and 80% branch targets need 1,723 more lines and 2,274 more outcomes. The non-campaign tests retain their earlier measurements.

Run `make test-player-campaigns` for the labelled CTest group. With the instrumented builds described below, `make test-campaign-coverage COVERAGE_OUT=dist/campaign-coverage` also runs the external gameplay groups. Use a fresh output directory. The coverage command writes the line and branch counts for each area to `coverage.json` and fails if any area misses either 80% target or a scenario fails. The full-suite target remains 90% lines and 80% branches.

## Running the arrangement

- `make test-workflows` builds the platform SDL Debug preset and runs the UI, host CLI, six alternate-universe groups and three 2,000-turn campaigns. It continues independent groups after a failure and returns nonzero if any fail. `make test-ui`, `make test-host-workflows`, or `make test-turn-dense` run smaller subsets.
- `make test-unit` and `make test-host` exercise the broader registered suites. `make regression` and `make regression-host` compare both implementations to the native baseline. Use `make tutorial` for the configured tutorial verification.
- The [passing-profile runner](../tests/scaffold/coverage.py) accepts separate instrumented CTest builds, the test-disabled product binaries, and passing non-CTest profiles. An individual failing, skipped or timed-out CTest contributes no counters. A run containing only failures still records the exact zero coverage and its test results. Each test has a log, profile directory and JUnit result. A group with failures still writes its coverage report and returns nonzero.

The following commands configure the three builds used on macOS. The desktop and host test builds collect counters. The third build supplies the shipped executable mappings and runs the external game and format comparisons.

```sh
flags='-fprofile-instr-generate -fcoverage-mapping'
cmake --preset macos-sdl-debug -B dist/coverage-sdl -DCMAKE_CXX_FLAGS="$flags" -DCMAKE_OBJCXX_FLAGS="$flags"
cmake --preset macos-host-debug -B dist/coverage-host -DCMAKE_CXX_FLAGS="$flags"
cmake --preset macos-sdl-ide -B dist/coverage-product -DCMAKE_CXX_FLAGS="$flags" -DCMAKE_OBJCXX_FLAGS="$flags"
cmake --build dist/coverage-sdl
cmake --build dist/coverage-host
cmake --build dist/coverage-product --target stars-sdl stars-host stars-battle-lab
make save-cli
```

With these builds, run `make test-coverage COVERAGE_ARGS="--exclude-label leaks"` with the matching LLVM tools on PATH. The target enforces 90% lines and 80% branches and runs the two test builds and external workflows in parallel. Set `COVERAGE_OUT` to a fresh directory for each run. The equivalent direct invocation follows. `dist/coverage-run` must be a fresh output directory.

```sh
python3 tests/scaffold/coverage.py \
  --test-build dist/coverage-sdl --test-build dist/coverage-host \
  --workflow-cli dist/stars-save \
  --exclude-label '^leaks$' \
  --product dist/coverage-product/bin/stars-sdl \
  --product dist/coverage-product/bin/stars-host \
  --product dist/coverage-product/bin/stars-battle-lab \
  --min-lines 90 --min-branches 80 \
  --out dist/coverage-run
```

Use the compiler's matching LLVM tools on PATH or pass `--llvm-bin`. Use a fresh output directory and build the independent save decoder with `make save-cli`. With `--workflow-cli` the runner also generates and compares both full baseline runs, the six seeded SDL/CLI comparisons, the three 16-player endurance campaigns, the frozen same-host and cross-host replays, 519 serial binary/JSON/CBOR round trips and structured-format gameplay through turn 10. Each external group writes its own log. A failed group contributes zero counters and the others continue. The runner writes exact coverage counts and returns a failure status when a gate is missed.

The recorded run combined those passing profiles with earlier passing suites on hash-identical products. Independent passing utility cases ran in an isolated directory alongside the red report-cleanup test. The empty-profile product mapping fixes the denominators. LLVM warned about function-data mismatches between test-enabled and test-disabled builds. Filtering by matching function name, hash and counter layout produced the same counts in all 222 files. Third-party code, generated tables and other projects are outside the measurement.

## Remaining paths to the targets

The earlier full-suite run missed 11,629 lines and 15,136 outcomes in the product union. The largest branch gaps are shown below. Multiple missed branches can belong to one source line.

| Source | Missed lines | Missed branch outcomes |
| --- | ---: | ---: |
| [src/ui/libraryui.cpp](../src/ui/libraryui.cpp) | 298 | 934 |
| [src/ui/mdi.cpp](../src/ui/mdi.cpp) | 815 | 646 |
| [src/ui/tutor.cpp](../src/ui/tutor.cpp) | 851 | 603 |
| [src/ui/scan.cpp](../src/ui/scan.cpp) | 433 | 484 |
| [src/ui/shipui.cpp](../src/ui/shipui.cpp) | 553 | 463 |
| [compat/win32/src/paint.cpp](../compat/win32/src/paint.cpp) | 65 | 409 |
| [src/ui/battlelabmain.cpp](../src/ui/battlelabmain.cpp) | 116 | 388 |
| [compat/win32/src/window.cpp](../compat/win32/src/window.cpp) | 108 | 362 |

The following functions connect the remaining branch gaps to player and host workflows. Counts apply to the named function in its source file. A scenario can exercise several of these functions.

| Function | Missed / mapped branch outcomes | Workflow to extend |
| --- | ---: | --- |
| `FTutorTaskDone` | 293 / 1,244 | Manual tutorial actions, incorrect attempts and resumption after page 50. |
| `SatisfyOrders` | 224 / 622 | Transport waits, competing fleets, partial cargo and occupied destinations. |
| `CommandHandler` | 192 / 460 | Frame commands under player, tutorial and read-only game states. |
| `ClickInShipOrders` | 163 / 180 | Editable order tiles with gated, patrol, minefield and transfer destinations. |
| `FExportLibraryOrders` | 64 / 124 | Cancel or retry export with a partial destination, an existing copy or a conflicting turn. |
| `FRunLogRecord` | 124 / 452 | Order replay when fleets, designs or destinations change before hosting. |

| Priority | Open workflow | Evidence still needed |
| --- | --- | --- |
| 1 | Reopen the delivered private message, recover a failed player switch, reject stale or missing submissions, and recover a failed game creation. | The existing ordinary failing tests turn green. Confirm each returned turn, retry and on-disk family against its control. |
| 2 | Play the remaining tutorial tasks manually, including leaving and resuming midway. | Each required player action, refusal on incorrect action, restored position, and final completion. The assisted workflow demonstrates year progression and completion. |
| 3 | Exercise intercepted cargo, pursuit through an actual gate, minefields and mass-driver orders. | Observe conserved cargo, ship counts, damage, destination, owner and the resulting records in the next turn. |
| 4 | Extend dialogs and rendering across installed backends, including native picker acceptance/cancellation, chart choices, popup input, display scaling and interrupted publication. | Verify focus recovery, selected object, reconstructed save family and measured results separately on macOS, Linux and Windows. |

The macOS UI runs used SDL dummy video and software rendering. The 28 leak-tool entries were excluded because of the task-port restriction recorded in the original audit. Installed pickers, accessibility, physical input and display quality remain separate manual checks. The table identifies representative uncovered flows. It does not infer full path coverage from branch totals.
