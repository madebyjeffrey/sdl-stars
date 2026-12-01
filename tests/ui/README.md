# Driving the SDL desktop

Run `make test-ui` from the repository root. It builds the platform Debug preset and runs the scripted journeys below, the registered headless desktop workflows, the Battle Lab smoke suite, the UI resource inventory, and the tutorial checkpoints enabled in that build. CTest reports each result and returns a failure status if a check fails.

`make test-workflows` also runs the host CLI workflows and compares six alternate universes through 40 or 200 turns, including a 16-seat league in both executables. It also runs the [allied, competitive and stewardship 2,000-turn campaigns](../scaffold/README.md#16-player-endurance-campaign) with 16 distinct computer-controlled races. Independent groups continue after a failure. The [workflow coverage report](../../docs/SDL-STARS-WORKFLOW-TESTING.md) includes measured coverage, known failures and reproduction commands.

To run only the Python-driven journeys after building, use the appropriate build directory:

```sh
ctest --test-dir dist/macos-sdl-debug -L ui-harness --output-on-failure
```

To watch a single run and keep its evidence:

```sh
python3 tests/ui/scenarios.py dist/macos-sdl-debug/bin/stars-sdl game --headed --artifacts dist/ui-runs
python3 tests/ui/scenarios.py dist/macos-sdl-debug/bin/stars-battle-lab battlelab --headed --artifacts dist/ui-runs
```

Use `sdl-debug` on Linux and `windows-sdl-debug` with the corresponding `.exe` on Windows. Omit `--headed` for offscreen software rendering. Headed mode inherits SDL display settings, so clear any existing `SDL_VIDEODRIVER=dummy` override to see the windows.

## Included journeys

| Case | Executable | What the scenario checks |
| --- | --- | --- |
| library | stars-sdl | Switch host and player views, cancel the race import picker, visit all six race wizard pages, save and reopen the design, exit from the title screen. |
| host | stars-sdl | Open a protected player turn from a copied fixture, verify password redaction, cancel, open the host for year 2401 and cancel a nested host password change. |
| game | stars-sdl | Create a tiny game through all three wizard pages, inspect production, select a planet using scanner data, navigate nested menus, use Find, browse technology, design ships, set research, inspect battle plans, race, score, About and the planet report. Save, advance a year, return to the library and resume that year. |
| multiplayer | stars-sdl | Use the custom-drawn roster and its popup to create two human players, enter host mode, open the first player's turn, persist a diplomatic choice across dialog visits and submit an orders file. |
| exchange | stars-sdl and stars-host | Create a host and two isolated players. Send a fleet order, a production order and a private UTF-8 message. Export, import, generate and reopen both returned turns. Verify identity, year, fleet movement, ship count and the message in the recipient's file. |
| waypoint_fixed, waypoint_moving | stars-sdl and stars-host | Use the waypoint diamond to choose a fixed rendezvous or a particular allied fleet at the same point. Verify the submitted target and follow both players' positions after the ally moves. |
| campaign_salvage_pickup | stars-sdl and stars-host | Select a wreck beneath a scout, apply QuikLoad, then compare actual delivered minerals against an idle wreck after one year of decay. |
| campaign_battle_plan_orders, campaign_battle_plan_keyboard | stars-sdl and stars-host | Assign a custom plan, host it, then delete it. Verify mouse, End and Down selections survive hosting and Escape cancels (#108). |
| campaign_convoy, campaign_allied_supplies | stars-sdl and stars-host | Two human clients submit competing fleet orders. Check the split escort that the freighter follows after a partial load, and the cargo the host can deliver into a partly occupied allied hold. |
| campaign_minefield_orders | stars-sdl and stars-host | Lay two fields with the Space Demolition starter ships and order one to detonate. Compare the host and player returns with an unarmed control. |
| campaign_missed_turn | stars-sdl and stars-host | Host across one absent human seat, import the on-time and missed players' turns, then reopen each at the new year (#107). |
| campaign_archive, turn_recovery, race_versions | stars-sdl | Continue an exported campaign on a fresh installation, recover a conflicting earlier year, and play two revisions of a custom race across installations. |
| orders_export_recovery | stars-sdl and stars-host | Decline a conflict after the exporter corrects the file extension. Verify the existing saves and exports, retry, reopen the game and confirm fleet movement in both returned saves. |
| exchange_inbox | stars-sdl and stars-host | Repeat the exchange and navigate the recipient's inbox until the delivered message is visible. The test has its own CTest result. |
| map_reports | stars-sdl | Change through nine zoom levels and verify stable planet coordinates. Open and close four report types in the same year. |
| save_formats | stars-sdl | Select each of the three save representations, edit a research choice, save, leave, and resume. Check the disk representation and the reopened choice. |
| battlelab | stars-battle-lab | Select a fleet cell, enter UTF-8 text, save an experiment, open generation, tactics, batch and comparison dialogs, run a battle, inspect decisions and operate the replay controls. |
| battlelab_pairs | stars-battle-lab | Reject an invalid trial count, stop and save a partial comparison, reopen and resume it. Verify all 20 seed pairs, equal outcomes under identical programs, the unchanged partial report, text export and both replays. |
| exchange_second_year, exchange_stale_year, exchange_auto_host | stars-sdl and stars-host | Play into the second year with two isolated seats, duplicate and late delivery, a stale seat file and both conditional CLI and automatic SDL hosting. |
| routed_construction | stars-sdl and stars-host | Route newly built ships from one colony to another destination, then clear the colony route. Verify the delivered order, host message and the original fleet’s next-year movement. |
| interrupted_construction | stars-sdl and stars-host | Queue 25 more ships of a verified design. Generate year two and reconcile completed ships with the outstanding batch. Cancel removal, accept removal, save, reopen and verify that year three produces no more of that design. |
| construction, route | stars-sdl and stars-host | Produce a newly named ship and check its hull, slots, count and homeworld in the returned turn. Separately drag and cancel or remove an overlapping waypoint and verify the saved route. |
| retire_design | stars-sdl and stars-host | Build a custom ship, queue another, decline deletion and then confirm it. After saving, reopening and hosting, check that the design, its ships and its orders are gone and the original design's ships survive. |
| transport_presets | stars-sdl and stars-host | Select all ten waypoint tasks, apply the built-in cargo presets, and verify a stored transport template through restore and cancellation. |
| tutorial_assisted, race_design | stars-sdl | Reach the tutorial's completion dialog using assisted turns. Edit all race-wizard trait groups, habitat, production and technology controls, save and reopen. |
| campaign_planets, fleets, contacts, battles, replay | stars-sdl and stars-host | Sort populated reports, change columns, verify membership and selection, and play each of nine identified battles from an existing turn. |
| campaign_designer, technology, research | stars-sdl and stars-host | Explore own and enemy ship and starbase catalogs, reject an incomplete design, compare available technology and persist research policy. |
| campaign_colony, survey, scanner, middle_ruler, layout | stars-sdl and stars-host | Inspect colony and mineral detail, find planets and fleets by name, prefix or number, recover from a failed search, switch map layers and layouts, drag splitters and measure with two mouse gestures. |
| campaign_transfer, reorganize, scores, score_chart | stars-sdl and stars-host | Transfer minerals between a fleet and colony with cancel and save/reopen checks. Split, cancel, merge, rename and reopen a real fleet. Cycle score views and select a timeline chart. |
| campaign_exchange_cargo | stars-sdl and stars-host | Transfer colonists one way and fuel back between two fleets. Check cancellation, conservation of all five cargo fields and saved balances after reopening. |
| campaign_exchange_ships | stars-sdl and stars-host | Exchange two different ship designs between fleets in the same orbit. Check all sixteen design counts on cancellation, acceptance and reopening. |

These are workflow assertions. The resource inventory separately checks the compiled dialog templates and controls. Scenario coverage for rare game states requires staging suitable turns. OS-owned pickers, actual device input and visual release testing are covered in the [manual testing strategy](../../docs/MANUAL-UI-TESTING.md).

## Write a scenario

The driver uses the Python standard library. For a script next to `harness.py`, the following checks a completed battle through the normal Battle Lab window:

```python
from harness import launch

with launch("dist/macos-sdl-debug/bin/stars-battle-lab") as app:
    lab = app.wait(text="Stars! Battle Lab", **{"class": "StarsBattleLab"})
    app.wait(parent=lab, text="Replay last battle", enabled=False)
    app.click(app.button("Run battle", lab))
    app.click(app.button("Replay last battle", lab))
    replay = app.wait(dialog=True, text="Battle VCR")
    app.click(app.button(">>|", replay))
    app.screenshot(replay, "replay-end.bmp")
```

* `wait` retries until one visible window matches. Add `parent` for an immediate child, `controlId="1046"` for a resource control, or `controlKindName="listbox"` for a type. IDs are strings in the inspector JSON. Ambiguous matches fail. A wizard page recreated with the same caption gets a fresh logical ID. Locate its controls again after navigation.
* `snapshot()` returns the hierarchy. `state(control)` reads a button's check state or a list/combo's row count and selected index. `items(control)` reads the displayed list or combo labels. `view(name)` reads game-side state, including report row IDs, fleet routes, research and replay position. `scanner()` returns the active player's game, turn, zoom and visible-world data, including object IDs and projected client coordinates. Filter objects using `onScreen` and `filtered` before clicking them. `gone(window)` waits for dismissal or destruction. `until(predicate, description)` waits for asynchronous effects such as a submitted orders file appearing.
* `click(window)` uses the control center. Supply client-local `x, y` for custom controls, `count=2` for a double-click, or `button=3` for a right-click. `drag(window, start, end)`, `wheel(window, x, y, dx, dy)`, `gesture(window, start, end, button=1)` for nested game drag loops, and individual `pointer` down/move/up events support capture, scrolling and custom gestures.
* `press(window, "F5")` uses an SDL scancode name. A top-level window sends the key through its focused control. Use `fill(edit, text)` to replace a single-line field, or click to focus before `type_text` to insert at the caret. Use `press(..., ctrl=True)` for a shortcut or `with app.hold(frame, "Left Shift"):` around a modified pointer gesture. `menu(frame, "&View", "&Zoom", "50%")` follows the measured menu items and sends pointer input through each popup. Captions include mnemonic ampersands and omit shortcut suffixes.
* `close(window)` requests a top-level window close through SDL, including any resulting prompts. `resize(window, width, height)` requests an SDL window size in logical pixels. Wait for the expected hierarchy or state after either action.
* Each launch has unique settings, game and race libraries, working directory and driver files. Supply `prepare(work)` to stage fixtures under that directory and `args=(... ,)` for ordinary client flags. Use `app.expect_exit()` after an action that should close the application. Otherwise the context manager requests a clean message-loop exit when the assertions finish.

The test-build option `--ui-harness` starts a UI-thread timer in the actual executable. The Python controller exchanges numbered requests and atomic responses in the session directory. The timer keeps serving requests in nested SDL dialogs and popup menus. Automation uses the SDL-backed file chooser. A missing response or unexpected exit fails the calling step. Ordinary launches do not start the driver.

Failures retain the client log, action trace, last available window hierarchy and available top-level screenshots in the printed run directory. `--artifacts` also keeps successful sessions. The trace omits typed text and the hierarchy redacts password edits. Fixtures and screenshot files remain part of the disposable run.
