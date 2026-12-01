# SDL-Stars turn-generation coverage

## Campaign coverage goal

Reach **100% line coverage and 100% branch-outcome coverage** in `src/core/turn.cpp`, `src/core/turn2.cpp`, and `src/core/turn3.cpp` using passing player and host campaigns. Extend existing scenarios first and add campaigns for gaps that need a different setup. Each case should check a result that matters to a player or host, such as a returned turn, notice, or saved game state.

- Compare like-for-like test scopes using the latest table. The earlier **94.18% lines and 88.44% branch outcomes** measurement used an older build and included external game workflows.
- Rebuild the instrumented tests and product together for each comparison. Run `make test-turn-coverage` with a fresh output directory and record the raw totals and remaining lines and branch outcomes. Unit tests can support the investigation. Only passing campaign profiles count toward the goal.
- Leave an outcome uncovered only when evidence shows that it is unreachable under the supported game and save contracts, requires a failure that cannot be induced reliably through a campaign, or is a tooling artifact. Record the source location, evidence, and reason for each exception. Keep exceptions in the raw totals and report their impact separately.
- File a [GitHub issue](https://github.com/madebyjeffrey/sdl-stars/issues) for every newly confirmed bug, or link the existing issue for the same defect. Include a deterministic reproduction, expected and actual results, and evidence from the campaign. Track the issue alongside the scenario that exposes it.

All campaigns must pass. The goal also requires both coverage targets, with a documented exception for each remaining gap. The raw coverage check continues to report any shortfall.

## Latest campaign measurement

| Passing test scope | Before lines | After lines | Before branch outcomes | After branch outcomes |
| --- | ---: | ---: | ---: | ---: |
| 164 labelled campaigns | 4,913 / 5,233 (93.88%) | **4,933 / 5,247 (94.02%)** | 2,942 / 3,286 (89.53%) | **2,954 / 3,288 (89.84%)** |
| Campaigns and external gameplay | 5,082 / 5,233 (97.11%) | **5,102 / 5,247 (97.24%)** | 3,102 / 3,286 (94.40%) | **3,111 / 3,288 (94.62%)** |

The [outcome inventory](SDL-STARS-UNTOUCHED-OUTCOMES.csv) now records a result for each of the 50 remaining campaign designs.

| Disposition of the 50 outcomes | Lines | Branch outcomes |
| --- | ---: | ---: |
| Reached by passing campaigns | 6 | 7 |
| Unreachable under supported game and save rules | 15 | 17 |
| Reachable through a reproduced fuel bug | 2 | 3 |

The raw 100% check leaves 145 lines and 177 branch outcomes uncovered. The inventory keeps the unreachable outcomes and fault-injection cases in those totals. All 14 net new mapped lines and both net new branch outcomes were covered.

| Campaign evidence | Result |
| --- | --- |
| `production_queue_boundaries` and `shipyard_notices` | Invalid categories, reserved items, and a slot beyond the design table leave the next valid defense with the same budget as an ordinary queue. A partially paid ship and an unavailable Ultra Station are canceled without drawing this year's materials. |
| `engine_hazards` | A mobile design saved with zero slots regains the catalog slot list and a Quick Jump 5. Two hosted legs match the engine-only control, including persisted slots and fuel. |
| `terraform_queue` and `orbital_terraform` | Eligible steps reach climate values 1 and 99. An endpoint equal to the current climate is discarded so another axis can improve. A retained endpoint guarantees that one step stays within the legal range. |
| `fuel_policy` | An unsafe tender's reactor loss leaves a surviving scout free to complete its one-light-year leg. A surviving freighter publishes 302 mg after both the one-year and the longer route. |
| `pursuit_boundaries` | A target's stargate jump freezes an allied pursuer at the departure point. A normal warp leg keeps tracking the moving target. This restores an outcome previously supplied by external play. |

| Tracked defect | Result | Issue |
| --- | --- | --- |
| Canceled ship or starbase charges construction minerals | Fixed locally | [#150](https://github.com/madebyjeffrey/sdl-stars/issues/150) |
| A zero-slot mobile design skips engine repair | Fixed locally | [#158](https://github.com/madebyjeffrey/sdl-stars/issues/158) |
| Terraforming scores a zero-distance endpoint | Fixed locally | [#159](https://github.com/madebyjeffrey/sdl-stars/issues/159) |
| A reactor accident leaves the pre-loss fuel budget active | Fixed locally | [#161](https://github.com/madebyjeffrey/sdl-stars/issues/161) |
| Reserved production entries can spend materials or block construction | Fixed locally | [#162](https://github.com/madebyjeffrey/sdl-stars/issues/162) |
| Large-fleet range rounding permits a leg the tank cannot afford | Open. One branch outcome. | [#160](https://github.com/madebyjeffrey/sdl-stars/issues/160) |
| Losing a tender to mines can refill the survivor's tank | Open. Two lines and one branch outcome. | [#164](https://github.com/madebyjeffrey/sdl-stars/issues/164) |
| Acceleration casualties can leave a free leg marked unaffordable | Open. One branch outcome. | [#165](https://github.com/madebyjeffrey/sdl-stars/issues/165) |
| A mine collision can drop a surviving freighter's cargo as salvage | Open. Found while reproducing the mine fuel case. | [#163](https://github.com/madebyjeffrey/sdl-stars/issues/163) |

All 164 labelled campaigns, 155 native host tests, 20 SDL unit suites, three native tutorial checks, and seven linked production and terraforming witnesses passed. The stargate pursuit pair passed targeted reruns in both Debug builds. Both native regressions matched all 519 files with 31 unused-storage warnings each. The baseline remained byte-for-byte unchanged in this pass.

The combined profile keeps matching external gameplay data from the previous run alongside fresh campaign and native regression profiles. LLVM reported 72 function mismatches for the labelled product union and 71 for the combined union. The inventory reconciles with the raw line and branch summaries for all three files.

The updated specification links and requirement checks passed. Z3 found no counterexample to the endpoint bounds or the one-step reduction in queued terraforming capacity. Full Dafny verification remains pending because the available launcher stalls during startup.

## Turn-generation fault injection

The host and SDL Debug turn suites passed three focused tests that exercise all 11 lines and four branch outcomes marked for fault injection in the inventory. The tests use scoped callbacks to fail one operation at a time while generation, file handling, and recovery run against a real game and its save files.

| Injected failure | Verified result | Additional lines | Additional branch outcomes |
| --- | --- | ---: | ---: |
| Allocation of the transfer buffer or backup path preparation | Each reports a memory error and restores the loaded turn. Active saves, submitted orders, and existing backups match their pre-failure bytes. | 5 | 0 |
| Final save-family commit after the host file closes | Generation returns failure and restores the active saves and previous backups byte for byte. The same orders successfully advance exactly one turn on retry. The missing error alert is tracked in [#166](https://github.com/madebyjeffrey/sdl-stars/issues/166). | 0 | 1 |
| Reading submitted orders after validation succeeds | The receipt reports corrupt orders. The stream closes, the submission stays intact, and validation succeeds on retry. | 0 | 1 |
| Batch file size unavailable or too large for the input buffer | The input is rejected, the stream closes, and parsing state clears. A subsequent valid batch opens and parses. | 6 | 2 |

Run the turn suite with `ctest --test-dir <debug-build> -R '^(sdl_)?test_turn$' --output-on-failure`. The oversized input case runs where an actual file size can exceed the standard library's string size limit.

| Passing test scope | Covered lines | Covered branch outcomes |
| --- | ---: | ---: |
| 164 labelled campaigns | 4,933 / 5,247 (94.02%) | 2,954 / 3,288 (89.84%) |
| Campaigns and external gameplay | 5,102 / 5,247 (97.24%) | 3,111 / 3,288 (94.62%) |
| Campaigns, external gameplay, and fault tests | 5,113 / 5,247 (97.45%) | 3,115 / 3,288 (94.74%) |

LLVM confirms the 15 locations individually in the focused test profile. Adding it to the previous combined run leaves 134 lines and 173 branch outcomes uncovered. Those consist of 132 lines and 170 outcomes classified as unreachable, plus two lines and three outcomes associated with [#160](https://github.com/madebyjeffrey/sdl-stars/issues/160), [#164](https://github.com/madebyjeffrey/sdl-stars/issues/164), and [#165](https://github.com/madebyjeffrey/sdl-stars/issues/165). The labelled campaign goal continues to use campaign profiles.

All 164 labelled campaigns, 155 native host tests, 20 SDL unit suites, and three native tutorial checks passed. Both native regressions matched all 519 reference saves with 31 unused-storage warnings each and zero differences. The separate macOS leak sweep stopped after its first check timed out because `leaks` could not get the target process's task port.

## Previous targeted campaign expansion

| Passing test scope | Before lines | After lines | Before branch outcomes | After branch outcomes |
| --- | ---: | ---: | ---: | ---: |
| Labelled campaigns, 146 before and 164 after | 4,867 / 5,228 (93.09%) | **4,913 / 5,233 (93.88%)** | 2,851 / 3,286 (86.76%) | **2,942 / 3,286 (89.53%)** |
| Campaigns and external gameplay | 5,063 / 5,228 (96.84%) | **5,082 / 5,233 (97.11%)** | 3,044 / 3,286 (92.64%) | **3,102 / 3,286 (94.40%)** |

The combined run reached 14 previously untouched lines and 58 previously untouched branch outcomes. The score fix added five covered lines to the mapping. The raw 100% gate has 151 lines and 184 branch outcomes left.

| New campaigns | Coverage cases and assertions |
| --- | --- |
| `pursuit_boundaries`, `removed_mine_waypoint` | Follow missing, stationary, and moving targets. Compare exactly affordable and fuel-limited movement, radiation in both fleet-ID orders, and arrival after a scout destroys the intended minefield. |
| `dispatch_target_boundaries`, `vanished_waypoint_targets`, `optimal_fuel_boundaries`, `replayed_colonist_landings` | Check rejected transfer partners, deleted targets, fuel order completion, and multiple landings from submitted and waypoint orders. Compare saved cargo, positions, and notices. |
| `production_queue_boundaries`, `packet_launch_identity`, `crowded_shipyard_selection`, `routed_construction` | Check exhausted queues and fleet scans. Vary packet target, speed, decay, and load. Verify which fleet receives new ships and which notices identify single and multiple routed ships. |
| `research_unlock_notices`, `elimination_score` | Compare Genesis with and without the Trader's plans, cap research in two independently funded fields, and check mutual extinction, capital-ship survival, and a zero-score survivor in either seat. Verify the year-30 victory criteria and the notices to winning, rival, and eliminated seats. |
| `minefield_collision_edges`, `mine_sweep_diplomacy`, `mine_sweep_power_limit` | Compare weak and armored ships, co-located salvage, allied and hostile mines, own detonation, and fleet sweeping across the signed power limit. |
| `packet_impact_edges`, `packet_overcrowded_impact` | Compare defended and undefended packet impacts. Verify terraforming stops at the sender’s optimum and check colony destruction on both sides of the former overflow boundary. |
| `publication_file_limit` | Induce a host write error during turn publication using the POSIX file-size limit. Verify the original and backup bytes, then compare the uncapped retry with a control. |

Existing campaigns also exercise a fuel tender with a later ordinary hull, adjacent command-line switches, the loader’s two successful first-slot engine repairs, Claim Adjuster auto-terraforming with and without the required technology, and an orbital adjuster visiting an allied colony already at its optimum.

The [outcome inventory](SDL-STARS-UNTOUCHED-OUTCOMES.csv) accounts for every one of the 407 gaps from the previous combined measurement. Each row has the original and current coordinates, the true or false side where applicable, and a campaign, test design, or source invariant.

| Disposition | Lines | Branch outcomes |
| --- | ---: | ---: |
| Reached by passing campaigns | 14 | 58 |
| Unreachable under the supported game contract | 117 | 153 |
| Requires fault injection | 11 | 4 |
| Further campaign designed in the inventory | 23 | 27 |
| Total from the previous combined measurement | 165 | 242 |

The largest unreachable block is `TransferToOthers`. The live order replay handles transfers directly and cannot append to the deferred list. The remaining campaign designs cover fleet movement near mine and fuel boundaries, construction limits, and queued and remote terraforming. They include controls and expected save or notice assertions. The fault-injection cases cover allocation failure, file sizing after a successful open, a second orders read that fails after validation, and transaction commit failure after the outputs have been written.

| GitHub issue | Result |
| --- | --- |
| [#153](https://github.com/madebyjeffrey/sdl-stars/issues/153) | Fixed locally. Large packet impacts no longer leave survivors because the population and damage product wrapped. |
| [#154](https://github.com/madebyjeffrey/sdl-stars/issues/154) | Fixed locally. Elimination removes the technology score. The sole surviving seat receives its victory notice even when all scores are zero. Mutual extinction gives every seat a defeat notice. |
| [#155](https://github.com/madebyjeffrey/sdl-stars/issues/155) | Fixed locally. Large fleets keep their minesweeping power when the combined value exceeds a signed 32-bit integer. |
| [#156](https://github.com/madebyjeffrey/sdl-stars/issues/156) | Open. An under-engined fleet can auto-route after the fuel estimate overflows. |
| [#157](https://github.com/madebyjeffrey/sdl-stars/issues/157) | Open. Cached production balances can restore the surface minerals cleared by Genesis. |
| [#158](https://github.com/madebyjeffrey/sdl-stars/issues/158) | Open. A save with a zero-slot active ship design passes hosting and keeps the empty design while its fleet drains its tank on a short leg. Two nonempty damage controls repair and travel normally. |

The full runs passed all 164 labelled macOS SDL Debug campaigns, 155 native host tests, 20 SDL unit suites, and three native tutorial checks. The final victory-criteria extension passed targeted reruns in both Debug builds. Both native regressions matched all 519 files after the targeted baseline update, with 31 unused-storage warnings in each run. Before the update, the first change was a zero-asset empire’s score changing from 144 to zero in `smallai4` at turn 80. The other first affected checkpoints were `oneai1` at turn 100 and `oneai5`, `oneai6`, and `smallai6` at turn 150. All 30 differing files changed only the newly eliminated empire’s score and recorded tech level.

The combined measurement uses fresh labelled campaigns and native regressions plus prior matching profile data from six alternate worlds through turn 200, JSON and CBOR parity, and three 16-race games through turn 250. LLVM reported 72 function mismatches for the labelled product union and 71 for the combined union. The line and branch inventories reconcile with all three file summaries.

## Landing and casualty follow-up

| Passing test scope | Covered lines | Covered branch outcomes |
| --- | ---: | ---: |
| Previous 145 labelled campaigns | 4,860 / 5,240 (92.75%) | 2,843 / 3,290 (86.41%) |
| Current 146 labelled campaigns | 4,867 / 5,228 (93.09%) | 2,851 / 3,286 (86.76%) |
| Previous campaigns and external gameplay | 5,061 / 5,240 (96.58%) | 3,037 / 3,290 (92.31%) |
| Current campaigns and external gameplay | **5,063 / 5,228 (96.84%)** | **3,044 / 3,286 (92.64%)** |

The raw 100% checks still fail, with 165 lines and 242 branch outcomes uncovered. That is 14 fewer uncovered lines and 11 fewer uncovered outcomes than the previous combined run. Replacing the fixed landing queue reduced the mapping by 12 lines and four branch outcomes after all source changes.

| Campaign | New evidence from the end-of-year saves |
| --- | --- |
| `landing_capacity` | The 500–500 control leaves the planet unowned. At 501–500, the larger force wins with the same surviving population in either seat. A second group lands 4,000,000, 5,000,000, and 7,500,000 colonists without opposition. The saved colonies finish at 3,625,600, 4,400,000, and 6,600,000 respectively. |
| `ground_assault` | A colony with seven million defenders repels five million ordinary attackers. Its end-of-year population matches a control that began with the expected 1.5 million survivors. |
| `trader_recycling` | Dismantling scouts equipped with X-Ray Lasers at an ally’s starbase advances the ally from Weapons 2 to 3, with both ordinary and Ultimate Recycling. Matching idle fleets leave the level at 2. |
| `minefield_corridor_limits` | A speed trap interrupts the same scout with either field owner. A Space Demolition owner receives the scout’s design in its returned turn. |
| `packet_immunity` and `packet_arrival` | Permanent terraforming stops at the sender’s optimum. Identical seeded packet impacts exercise both outcomes for a lone planetary defense. An Alternate Reality colony gains 11 kT of ironium from the impact and retains the control’s population. A saved negative payload component is treated as zero. |
| `crowded_shipyard` and `freight_constraints` | Adding two healthy scouts to a damaged scout preserves the rounded 33% damage share. A reserved action in a saved transport order is discarded and leaves both fleets’ loads intact. |

Two new host defects are fixed locally. The landing queue now grows for both waypoint orders and replayed transfers, preserving order and merging repeat entries for the same fleet and destination. Ground combat uses 64-bit intermediate products and preserves its integer division order. [#151](https://github.com/madebyjeffrey/sdl-stars/issues/151) · [#152](https://github.com/madebyjeffrey/sdl-stars/issues/152)

All 146 labelled macOS SDL Debug campaigns passed, including targeted reruns of cases extended after the full run. All 137 native host tests, 20 SDL unit suites, and three tutorial checks passed. Both native regressions matched all 519 reference saves and reported 29 unused-storage warnings each. JSON and CBOR each matched all 179 reference saves through turn 10.

The combined profile includes the two native regressions, six alternate-world workflows through turn 200, JSON and CBOR parity, and the three passing 16-race runs through turn 250 from the previous build. The fresh league workflow also exercised the ground-combat tie in which a formerly owned planet becomes unowned. Coverage for changed functions comes from the current build. LLVM reported 71 mismatched functions across the combined product profile. The source inventories reconcile against all three target file summaries.

| Further unreachable code | Lines | Branch outcomes | Reason |
| --- | ---: | ---: | --- |
| [Reserve waypoint for a standing follower](../src/core/turn.cpp#L193) | 2 | 1 | [Loading a fleet](../src/core/file.cpp#L1081) allocates one extra waypoint. [Creating a fleet](../src/core/util.cpp#L1071) allocates three. A valid standing follower already has room for the copied waypoint. |
| [Two-mine floor for starbases](../src/core/turn2.cpp#L2029) | 2 | 1 | The [sweeping formula](../src/core/ship2.cpp#L635) increases a starbase beam’s range by one. The [catalogue’s](../data/parts/beams.yaml) weakest positive starbase sweep is 40 from one Laser. Even after dividing by three for a speed trap, it stays above two. |

The raw totals retain **106 unreachable lines and 115 unreachable branch outcomes**, including the prior audit. Another **59 lines and 127 outcomes** remain open.

## Previous campaign measurement

| Passing test scope | Covered lines | Covered branch outcomes |
| --- | ---: | ---: |
| 141 labelled campaigns, previous run | 4,770 / 5,236 (91.10%) | 2,766 / 3,288 (84.12%) |
| 145 labelled campaigns, current run | 4,860 / 5,240 (92.75%) | 2,843 / 3,290 (86.41%) |
| Campaigns and external gameplay, previous run | 5,017 / 5,236 (95.82%) | 2,990 / 3,288 (90.94%) |
| Campaigns and external gameplay, current run | **5,061 / 5,240 (96.58%)** | **3,037 / 3,290 (92.31%)** |
| Current campaigns, external gameplay, and four focused tests | 5,066 / 5,240 (96.68%) | 3,040 / 3,290 (92.40%) |

The current combined campaign measurement covers 44 more lines and 47 more branch outcomes. The two fixes below change the coverage mapping by four lines and two outcomes. The raw 100% checks still fail with 179 lines and 253 outcomes uncovered. The audit accounts for 102 of those lines and 113 outcomes through supported-game invariants. Another 77 lines and 140 outcomes remain open.

| New or extended campaigns | Evidence from the saved games |
| --- | --- |
| Backup rotation and backup permissions | Numbered and zero-padded backup directories keep the expected turns. Three filesystem failures preserve the current files and previous backups. Restoring access permits a retry. Permission cases run as an unprivileged user on macOS and other POSIX hosts. |
| Generation recovery and batch inputs | A truncated submission and an order that cannot replay preserve the save family and remain pending until valid replacements arrive. Mixed-case switches and malformed command-line or batch paths are checked at the host entry point. |
| Deep-space scrapping, packet production, and Mystery Trader allocation | Check the last available salvage slot, a full roster, and a scrap load split across packets. Test large and combined launches at the packet mass cap. A saved empty packet disappears and a 20 kT control survives with 10 kT. A successful seeded Mystery Trader spawn provides the control for the full roster. |
| Minefield corridor and detonation | A fleet encounters the first of nine disjoint speed traps. Changing the order of the farther fields preserves that encounter. Multiple simultaneous detonations do not strike the same fleet twice. |
| Fleet movement, waypoints, and industry | Allied Interstellar Traveler cargo survives gate travel. A partially equipped freighter without fuel receives the warp-zero routing notice. Set Amount cancels a prohibited colonist unload in deep space. Check gift recipients beyond the player roster, two suppliers feeding either a planet or a freighter, a ship arriving at salvage, research discovery at the mineral threshold, and the cap on Ultimate Recycling resource credit. |

| Issue | Reproduced result and status |
| --- | --- |
| [#146](https://github.com/madebyjeffrey/sdl-stars/issues/146) | A fleet scrapping in deep space crashes the host when all 512 salvage IDs are occupied. The local fix cancels the order and preserves the fleet and cargo when it cannot create the first packet. A one-slot case also verifies that a larger scrap job retains the salvage it published. |
| [#147](https://github.com/madebyjeffrey/sdl-stars/issues/147) | Reversing only the IDs of nine disjoint speed traps changes which field is hit. Open. |
| [#148](https://github.com/madebyjeffrey/sdl-stars/issues/148) | A queued packet charges the colony 100 kT of ironium when the full object roster prevents launch. The same turn reports a missing mass driver or destination, though both are present. Open. |
| [#149](https://github.com/madebyjeffrey/sdl-stars/issues/149) | Forced hosting advanced despite a current submitted orders file being truncated. The local fix requires successful loading and replay, preserves the original files on failure, and permits retry after replacement. |
| [#150](https://github.com/madebyjeffrey/sdl-stars/issues/150) | Construction spends minerals when it rejects ship or starbase designs after a starbase or the required technology is removed. Open. |

All 145 labelled macOS SDL Debug campaigns passed in the final run. All 136 native host tests, 20 SDL unit suites, and three SDL tutorial checks passed. The SDL and headless native regressions each matched all 519 reference saves. SDL reported 31 unused-storage warnings and the headless host reported 29.

External gameplay adds the two native regressions, six seeded alternate worlds, JSON and CBOR format parity, and three games with 16 distinct races through turn 250. The worlds, format parity, and 250-turn games ran after the salvage fix and before the orders-loading fix. Matching mappings contribute coverage, and current profiles cover the two changed orders functions. LLVM reported 71 mismatched functions across the combined product profile. The inventories reconcile against the counts for all three target files. The focused tests exercise injected save failures and directly staged packet state. The final totals through turn 250 exclude the longer endurance rerun.

### Additional unreachable outcomes

These **48 lines and 43 branch outcomes** remain in the raw totals, along with the 54 lines and 70 outcomes documented in the previous measurement.

| Code | Lines | Branch outcomes | Reason |
| --- | ---: | ---: | --- |
| [Fleet pointer scans](../src/core/turn.cpp#L155) | 13 | 14 | [Loading](../src/core/file.cpp#L604) fills every slot below `cFleet`, [insertion](../src/core/util.cpp#L1053) shifts the pointers, and [deletion](../src/core/util.cpp#L964) compacts them. The generation scans cannot encounter a null pointer below the count. |
| [Colonists at a foreign gate](../src/core/turn.cpp#L1484) | 6 | 2 | An ordinary empire cannot depart from a foreign gate with colonists aboard. An Interstellar Traveler bypasses unloading. The foreign-owner colonist unload notices at lines 1504 and 1511 cannot be reached. |
| [Tampered-race repair](../src/core/turn.cpp#L222) | 6 | 7 | The race has already passed the non-AI guard before the second test. If raising the resource attribute to 25 fails to clear 500 points, growth reaches the threshold by 1%. The loop exits at the threshold without entering the technology adjustment. |
| [Movement hazards](../src/core/turn.cpp#L1097) | 4 | 7 | A trader always exits or retargets on arrival, leaving only packets at the decay-rate check. Their arrival fraction is within 0–100%. A partial leg is at least one light-year short and rounding can close less than one. After production, only packets are eligible for movement. A zero-length mine leg already passes the low-speed guard. Radiation kills at most 43% of the passengers or one when at least one is aboard, so the upper clamp cannot activate. |
| [Item and slot ranges](../src/core/turn2.cpp#L251) | 0 | 3 | The automatic-build switch handles every item below `mdIdleFactory`. The decay switch handles all three nonzero values of a two-bit field. Research visits only the enumerated single-bit slots. |
| [Installation limits](../src/core/turn2.cpp#L106) | 6 | 3 | Each operable-installation limit derives from the corresponding colony maximum. The minimum of one for factories and mines remains below the ordinary maximum of at least ten. Alternate Reality returns zero for both. |
| [Missing packet prerequisites](../src/core/turn2.cpp#L584) | 6 | 2 | `Produce` rejects explicit packets with no driver or target. `BuildProdItem` reduces the automatic packet count to zero for the same inputs. No packet can reach the later copies of the guards. |
| [New packet decay before delivery](../src/core/turn.cpp#L1290) | 1 | 1 | Saved packets move before production. A newly built packet contains at least 25 kT of a mineral and loses at most 25% or the 10 kT minimum on its first half-turn. The focused test reaches this outcome by constructing a lighter packet directly. |
| [Transfer phase](../src/core/turn3.cpp#L392) | 2 | 2 | Every direct load action and every jump to `Load` checks the load phase before the repeated guard. Every path to `Unload` likewise requires the unload phase. |
| [Waiting for fuel with no free space](../src/core/turn3.cpp#L469) | 3 | 1 | A supported Wait for Fuel order is limited to 0–100%. The later no-space branch needs a positive fuel deficit and no free tank space at the same time. |
| [Gift fleet allocation](../src/core/turn3.cpp#L905) | 1 | 1 | The gift rejects a full fleet roster before allocating. `LpflNew` returns a valid fleet or the native allocator throws. The null-return branch cannot run with the production allocator. |

The [race point bound](../src/core/race.cpp#L122) uses the normalized stats and valid habitability ranges. At 1% growth and resource attribute 25, the unscaled score begins at 24,450. Independent worst-case deductions are 499 for habitability, 294 for immunity and its factory interaction, 3,345 for factories and their trait, 3,420 for mines, 180 for the primary trait, 3,795 for lesser traits and their penalties, and 4,960 for technology. This leaves at least 7,957 before dividing by three, above the repair threshold of 500.

The open inventory includes allocation failure and a write failure during turn publication, plus game-state cases such as technology gained while scrapping at a starbase, mine strikes that reveal previously unknown ship designs, and packet impacts that reach a planet’s mineral storage limit. The focused save test covers the publication failure by injecting a failed write. Campaign coverage for that outcome needs a reproducible filesystem setup for that exact stage.

## Earlier campaign measurement

| Passing test scope | Covered lines | Covered branch outcomes |
| --- | ---: | ---: |
| 136 labelled campaigns before expansion | 4,466 / 5,233 (85.34%) | 2,537 / 3,288 (77.16%) |
| 141 labelled campaigns after expansion | 4,770 / 5,236 (91.10%) | 2,766 / 3,288 (84.12%) |
| Expanded suite plus external gameplay | 5,017 / 5,236 (95.82%) | 2,990 / 3,288 (90.94%) |

The expanded macOS SDL Debug suite passed all 141 labelled campaigns. The corrected auto-host campaign also passed five consecutive runs. All 20 SDL unit suites, three tutorial checkpoints, and 132 native host tests passed. After both host status fixes, each native regression matched all 519 reference saves with 31 unused-storage warnings and zero file differences.

The combined profile adds both native regressions, six alternate-world workflows, JSON and CBOR gameplay, and the allied, competitive, and stewardship games with 16 distinct races through turn 250. Each 250-turn game matched all 34 host and SDL files at every checkpoint. The full 2,000-turn rerun remained in progress at measurement time. The alternate worlds and 250-turn games ran before the validation exit-status fix. Their turn-generation profiles use the same gameplay mappings, and the updated validation path was measured with the rebuilt campaigns. LLVM reported 71 mismatched functions across the combined product profile. The line and branch inventories reconcile against all three target file summaries.

| Campaign changes | Observable result |
| --- | --- |
| Host workflow, batch hosting, and generation recovery | Explicit native, JSON, and CBOR output overrides are honored. Host validation rejects missing and unreadable input. A rejected later batch entry preserves the committed prefix and stops before advancing later games. A malformed order that cannot replay leaves the save family intact, and submitting a correct replacement permits generation. |
| Engine hazards and wormhole round trip | Safe warp-ten drives retain their ships. The seeded unsafe runs destroy zero, one, two, or all ships and produce the corresponding notices. Cheap Engines either refuses or completes the same leg. Nearby paired wormholes retain the best sampled positions when every minor move is too close to the partner. |
| Dispatch amount and route handoff | A late delivery propagates through three transfers in either fleet-ID order, with all ironium accounted for. A two-way cycle also conserves its cargo. Building one routed ship produces a single-ship notice, and building two produces the plural notice. |
| Random events, Mystery Trader, and research limit | Early colonies are protected from a seeded comet impact. Later impacts and climate events alter the saved environment and preserve standing production. Trader warp speeds and offers follow turn limits. Slow Tech and Generalized Research alter the research distribution after a field caps. |
| Packet launch | An invalid requested speed falls back to the driver speed. Interstellar Traveler packets suffer one extra decay step up to the supported cap. An unspecified mineral type produces a mixed packet. |

| New issue | Reproduced and fixed locally |
| --- | --- |
| [#143](https://github.com/madebyjeffrey/sdl-stars/issues/143) | A blank or overlong later batch entry ended the batch with the previous game's success status. The process now returns failure status 2 and leaves the remaining games pending. |
| [#144](https://github.com/madebyjeffrey/sdl-stars/issues/144) | `stars-host -v` returned success without a report for a missing host save. Missing and unreadable host saves now return failure status 2. |
| [#145](https://github.com/madebyjeffrey/sdl-stars/issues/145) | The auto-host campaign could stop while the old host save was in backup and its replacement had yet to appear. The poll now retries a missing save within the same timeout and still requires both players' new turns. |

### Unreachable outcomes confirmed in the previous run

These locations account for **54 uncovered lines and 70 uncovered branch outcomes** that supported campaigns cannot exercise. They remain in the raw totals.

| Code | Lines | Branch outcomes | Reason |
| --- | ---: | ---: | --- |
| [`TransferToOthers`](../src/core/turn2.cpp#L750) | 41 | 33 | The only enqueue site is in [order replay](../src/core/log.cpp#L928). At the target-side transfer, positive quantities exit before the enqueue and negative quantities go directly to the transfer handler. Zero skips the block. |
| [Legacy player bitmap repair](../src/core/turn.cpp#L97) | 8 | 9 | Host opening accepts [only version 2.85](../src/core/file.cpp#L1303). The migration requires a file version with major version zero. |
| [Standing follow notice](../src/core/turn.cpp#L164) | 2 | 1 | The `else` arm repeats the same fleet-target and single-waypoint test that failed to enter the first arm. |
| [Command-line NUL checks](../src/core/turn.cpp#L688) | 0 | 7 | The desktop constructs its string view from a NUL-terminated argument string. The headless host copies the NUL-terminated arguments and passes a view bounded by their lengths. Neither entry point can include a NUL inside the view. |
| [Object movement](../src/core/turn.cpp#L1282) and [fleet movement](../src/core/turn.cpp#L1675) | 0 | 7 | In the movement arms that use the distance as a divisor, the arrival check has already handled zero distance. Distance between distinct legal coordinates is at least one light-year. Warp 11 and above leave the normal movement arm before the repeated warp test. |
| [Construction design ID](../src/core/turn2.cpp#L471) | 0 | 1 | The earlier branch for an item ID of at least 16 returns from the function on both outcomes of starbase construction. The second check cannot see a starbase item ID. |
| [Research cap](../src/core/turn2.cpp#L2193) | 0 | 5 | The outer check requires a technology level below 26. Computing the price does not modify the level before the inner test for 26 or above. |
| [Terraforming](../src/core/turn2.cpp#L1147) and [mine sweeping](../src/core/turn2.cpp#L2031) | 2 | 3 | Automatic terraforming requires an owned planet before repeating the unowned check. Remote terraforming repeats the same owner comparison after it has evaluated false. Mine sweeping repeats an already true owner mismatch. |
| [Waypoint transfers](../src/core/turn3.cpp#L271) and [recycling](../src/core/turn3.cpp#L729) | 1 | 4 | The transfer filter rules out planet fuel and packet passengers before the later type checks. The second fuel estimate uses the same leg, ship, and cargo inputs as the first. Ultimate Recycling already requires an owned planet. |

At that measurement, **165 lines and 228 outcomes** remained beyond these confirmed exceptions. The largest open groups were waypoint orders, construction, and generation setup and rollback.

## Campaign fixes

The eight failures from the campaign reuse run now pass in this checkout. The fixes were merged separately on GitHub and brought into the local game and campaign code.

| Campaign | Verified result | Merged change |
| --- | --- | --- |
| `long_convoy_follow` | All twelve scouts arrive in either fleet-ID order. A circular follow order keeps both fleets in place. | [#137](https://github.com/madebyjeffrey/sdl-stars/pull/137) |
| `shipyard_notices` | A Space Dock reports its 200 kT limit and a Space Station reports unrestricted construction. | [#142](https://github.com/madebyjeffrey/sdl-stars/pull/142) |
| `mine_notices`, `last_field_slot` | The host describes each field creation or expansion correctly. Wormholes no longer prevent allocation of free minefield ID 511. | [#140](https://github.com/madebyjeffrey/sdl-stars/pull/140) |
| `settlement_casualties` | The strongest losing force determines the winner's casualties in all six seat permutations. | [#138](https://github.com/madebyjeffrey/sdl-stars/pull/138) |
| `draft_submission` | A current draft is reported as partially done, a wrong-generation draft is rejected, and either keeps conditional hosting at the current year. Submitting the correct orders advances both player turns. | [#141](https://github.com/madebyjeffrey/sdl-stars/pull/141) |
| `battle_delay_notice` | Each affected owner receives a notice about the fleets whose orders the battle postponed. | [#142](https://github.com/madebyjeffrey/sdl-stars/pull/142) |
| `dispatch_amount` | A freighter departs carrying 4 kT in either delivery order. Both returned saves preserve the surplus in the depot. | [#139](https://github.com/madebyjeffrey/sdl-stars/pull/139) |

The macOS SDL Debug replay passed all 136 labelled campaigns, 20 SDL unit suites, and three tutorial checks. The separate host Debug build passed all 130 registered tests.

The first native regression change occurs in `smallai6` at turn 103 (2503). Planet 69 has 44,900 colonists after the landing, down from 46,900. This changes 15 files at the turn-150 checkpoint. SDL and the headless host each matched all 519 reference saves after that checkpoint was updated. Each comparison reported 29 unused-storage warnings.

## Campaign reuse follow-up

Eight existing host campaigns gained additional cases. Their passing profiles add nine lines and 13 branch outcomes. With focused tests for orders verification, command-line parsing, Mystery Trader offers, and expired salvage targets, the gains reach 18 lines and 31 branch outcomes. Both measurements use the same three product binaries and 222 mapped sources as the previous run. The LLVM profile mismatch counts were the same before and after.

| Passing tests | Lines before | Lines after | Branch outcomes before | Branch outcomes after |
| --- | ---: | ---: | ---: | ---: |
| Campaigns | 4,861 / 5,171 (94.01%) | 4,870 / 5,171 (94.18%) | 2,840 / 3,226 (88.03%) | 2,853 / 3,226 (88.44%) |
| Campaigns and focused tests | 5,005 / 5,171 (96.79%) | 5,023 / 5,171 (97.14%) | 2,979 / 3,226 (92.34%) | 3,010 / 3,226 (93.30%) |

| Extended campaign | Expected outcome verified |
| --- | --- |
| `fuel_policy`, `gate_network` | A fully fueled freighter retains its warp-zero leg. A 510 kT freighter keeps its position and receives a refusal from a 100/250 stargate. |
| `packet_arrival` | A packet strikes a colony after evacuation. The notice records no casualties, some ore reaches the surface, and the abandoned site completes no queued defenses. |
| `crowded_shipyard` | At the fleet limit, 120 new scouts join the only local fleet. The recorded damaged share retains its minimum of 1% and the total ship count rises by 120. |
| `standing_production`, `research_limit` | Removing a canceled packet leaves standing orders in place. Alchemy relieves a germanium shortage and retains the partial conversion. Surplus research moves to the lowest field when the current field reaches 26. |
| `mine_schedule`, `generation_recovery` | A layer starts a new field when the overlapping field is already above one million mines after decay. Conditional hosting refuses a missing host save. Forced generation succeeds after the file is restored. |

`ParseCmdLine` reaches 167 of 167 mapped outcomes. `SatisfyOrders` reaches 604 of 636 (94.97%). Of the 216 outcomes still uncovered, 33 are in the inactive deferred-transfer path and 31 are in the generation coordinator, including the legacy migration and rollback cases. The next largest groups are 32 in waypoint order resolution, 19 in fleet movement, and 13 each in object movement and production.

The SDL Debug replay passed 128 of 136 labelled campaigns, including all eight extensions. The eight previously reported failures in convoy ordering, notices, landing casualties, draft submissions, minefield capacity, and dispatch amounts reproduced. All 20 SDL unit tests, three host turn suites, and three tutorial checks passed. Native regression matched all 519 reference saves with 29 unused-storage warnings.

## November 29 turn-generation follow-up

Seven new host campaigns and focused SDL unit tests raise coverage across `turn.cpp`, `turn2.cpp` and `turn3.cpp`. The before and after measurements use identical hashes for all 222 mapped source files and the three product executables. The focused baseline includes 17 passing existing tests. The same LLVM profile mismatch warning appeared in both focused measurements.

| Passing tests | Lines before | Lines after | Branch outcomes before | Branch outcomes after |
| --- | ---: | ---: | ---: | ---: |
| Campaigns | 4,834 / 5,171 (93.48%) | 4,861 / 5,171 (94.01%) | 2,810 / 3,226 (87.10%) | 2,840 / 3,226 (88.03%) |
| Campaigns and focused tests | 4,929 / 5,171 (95.32%) | 5,005 / 5,171 (96.79%) | 2,881 / 3,226 (89.31%) | 2,979 / 3,226 (92.34%) |

| File | Lines covered | Branch outcomes covered |
| --- | ---: | ---: |
| `turn.cpp` | 1,963 / 2,030 (96.70%) | 1,135 / 1,223 (92.80%) |
| `turn2.cpp` | 2,168 / 2,247 (96.48%) | 1,243 / 1,367 (90.93%) |
| `turn3.cpp` (`SatisfyOrders`) | 874 / 894 (97.76%) | 601 / 636 (94.50%) |

| Campaign cases | What the returned files verify |
| --- | --- |
| `generation_recovery`, `generation_player_limits` | Conditional hosting waits for orders. A lock or failed backup leaves the game family byte for byte intact. Retrying advances the turn and backs up the original files. Out-of-range signed player values are corrected and reported in both private turns. |
| `deep_space_jumpgate`, `engine_hazards`, `fuel_generator` | A ship-mounted Jump Gate reaches a friendly starbase from open space. The unequipped scout stays put and receives a refusal. Safe warp-ten engines preserve their ships, a radiating engine harms susceptible passengers, and the fuel generator adds 50 mg per year up to tank capacity. |
| `inhabited_mining`, `research_limit` | Alternate Reality miners keep their order at their own inhabited world and add surface minerals. An ordinary race gets a refusal and an idle control adds none. A technology field at the cap holds its level while another field advances. |

Focused tests exercise a rejected order replay and successful retry, command-line switch boundaries, minefield traversal and removal, packet decay, the colonist drop limit, and missing or out-of-range transport targets. All seven host campaigns and all three focused turn suites pass.

The macOS SDL Debug build passed all 20 SDL unit tests and three tutorial checkpoints. All three corresponding host unit suites passed. Native regression matched all 519 reference saves, with 29 unused-storage warnings.

Of the 247 remaining branch outcomes, 35 are in `SatisfyOrders`, 33 in `TransferToOthers`, 31 in `FGenerateTurn` and 21 in `MoveFleets`. Normal order replay leaves the deferred transfer list empty. Some uncovered checks belong to legacy-file migration unavailable under the current file contract or to conditions ruled out by an enclosing check. Those outcomes remain in the denominator. [Deferred transfer analysis](KNOWN-BUGS.md#mineral-upload--fixed-in-28)

## Earlier waypoint coverage measurement

Passing campaigns cover **589 / 622 (94.69%) branch outcomes** and **869 / 895 (97.09%) lines** in `SatisfyOrders`, the waypoint order resolver. The 24 new native-host campaigns added 45 outcomes and 30 lines in that function. All 33 remaining outcomes are listed below by context and individually in the outcome inventory.

| Scope | Previous lines | Current lines | Previous branch outcomes | Current branch outcomes |
| --- | ---: | ---: | ---: | ---: |
| Waypoint resolver · campaigns | 839 / 895 (93.74%) | 869 / 895 (97.09%) | 544 / 622 (87.46%) | 589 / 622 (94.69%) |
| Waypoint resolver · all passing tests | 840 / 895 (93.85%) | 869 / 895 (97.09%) | 547 / 622 (87.94%) | 589 / 622 (94.69%) |
| All turn generation · campaigns | 4,783 / 5,158 (92.73%) | 4,813 / 5,158 (93.31%) | 2,742 / 3,200 (85.69%) | 2,788 / 3,200 (87.12%) |
| All turn generation · all passing tests | 4,897 / 5,158 (94.94%) | 4,926 / 5,158 (95.50%) | 2,857 / 3,200 (89.28%) | 2,900 / 3,200 (90.62%) |

| File | Campaign lines | Campaign outcomes | All-test lines | All-test outcomes |
| --- | ---: | ---: | ---: | ---: |
| `turn.cpp` | 1,821 / 2,016 (90.33%) | 996 / 1,211 (82.25%) | 1,881 / 2,016 (93.30%) | 1,046 / 1,211 (86.37%) |
| `turn2.cpp` | 2,123 / 2,247 (94.48%) | 1,203 / 1,367 (88.00%) | 2,176 / 2,247 (96.84%) | 1,265 / 1,367 (92.54%) |
| `turn3.cpp` | 869 / 895 (97.09%) | 589 / 622 (94.69%) | 869 / 895 (97.09%) | 589 / 622 (94.69%) |

## Waypoint campaigns

Each scenario starts a native host game or prepares a native save, generates one or more years and reopens the host and player files. The tests check orders, stock, position, ownership and reports as appropriate.

| Workflow | What the campaigns check |
| --- | --- |
| Colony ships and mining fleets | An equipped ship founds a colony. A freighter and a colonizer with an empty module slot keep their passengers and receive the refusal. A miner routed to an unowned world starts working alone or joins a miner already there. The surface gains minerals on the next turn. |
| Fleet targets that disappear | Compare merging normally, targeting oneself, and targeting a fleet that scraps earlier that year. A second campaign sends a freighter after a ship 24 light-years away. Its target scraps en route, its destination becomes coordinates, and it arrives with its cargo and receives a single merge cancellation. Both tracking settings are exercised. |
| Waiting for fuel | A tanker flies 16 light-years to reach a waiting freighter. Deliveries of 112 and 150 mg release it for an eight-light-year flight. A 40 mg delivery exposes a lost wait order. A separate miner and freighter at an unowned world keep the planetary target and receive a 6 mg shortfall report for that world. |
| Working a supply depot | Compare cargo drawn from a ship, a working miner and the underlying surface at owned, foreign and unowned worlds. Check fuel and passenger handling separately. Three freighters then exchange stock at the same point. Swapping the feeder and depot IDs exposes a different departing load. A three-year colony resupply checks how the ship unloads excess ironium, waits for a boranium tender, then departs with both requested quantities. |
| Cargo capacity and salvage | Check full holds, refused transfers, combined dunnage and fuel orders, and a ship holding for ore despite having enough fuel. Follow a wreck from creation through collection to the cancellation of a later ship’s salvage order. Compare same-turn scrap and transfer orders with an idle control in deep space and over a colony. |
| Minefields and dismantling | At the field limit, compare laying in a new location with adding to an existing field and repeat with and without wormholes. Dismantle gifted Mystery Trader engines at an allied base, check who learns the part, and compare resource credits from ordinary and gifted scouts under Ultimate Recycling. |
| Roster and battle limits | Scrap every fleet, run another year, then build a new ship. Attempt gifts to computer-controlled and eliminated empires. In a three-player battle, verify that 127 gifts reach the ally immediately and the remaining five arrive the following year. Check the sender’s notice and compare with a six-fleet control. |

### Reproduced failures

| Campaign and issue | Evidence from the generated turns |
| --- | --- |
| `mined_cargo_balance` · [#120](https://github.com/madebyjeffrey/sdl-stars/issues/120) | A freighter with 6 kT attempts to load from a miner carrying 4 kT above an empty surface. The freighter ends with 2 kT and the miner still holds 4 kT. Four kT disappear. With 3 kT already aboard it loses all 3. An empty ship collects nothing. |
| `last_field_slot` · [#121](https://github.com/madebyjeffrey/sdl-stars/issues/121) | A layer creates field 511 with 511 fields already present. Adding the universe’s six wormholes causes the same order to fail with the last slot still free. |
| `retired_supplier` · [#122](https://github.com/madebyjeffrey/sdl-stars/issues/122) | Compared with the idle control, ordering a load from a ship that scraps that year creates 10 kT. Ordering an unload instead loses 8 kT. The wreck or colony receives the same amount as in the control. |
| `battle_delay_notice` · [#123](https://github.com/madebyjeffrey/sdl-stars/issues/123) | Five surviving fleets defer their gift orders at the tactical stack limit. Their owner’s turn contains no excess-maneuvering notice. |
| `dispatch_amount` · [#124](https://github.com/madebyjeffrey/sdl-stars/issues/124) | Set Amount to 4 kT sends the ship away carrying 4 or 8 kT depending on the delivering ship’s fleet ID. Total ore and the flight path agree in both games. |
| `tanker_shortfall` · [existing #113](https://github.com/madebyjeffrey/sdl-stars/issues/113#issuecomment-7121907345) | A ship at 40 mg with a 25% wait on a 450 mg tank abandons the wait in year two and flies away in year three. The earlier reproduction used an orbiting mineral supplier. |

### Remaining waypoint outcomes

Only passing cases earn coverage. Comparing each failing profile with the passing campaigns found one additional resolver outcome, the zero cargo credit at line 369 in `mined_cargo_balance`. The other 32 have no execution in either the passing totals or these six failing runs.

| Context in `src/core/turn3.cpp` | Outcomes | What accounts for the gap |
| --- | ---: | --- |
| Saved references and allocation | 13 | Holes inside the fleet roster, a missing planet or object, a gift outside the player roster, or a failed new-fleet allocation. In the played disappearance scenarios, the host either retains a dead fleet until cleanup or replaces the lost destination with coordinates. The full gift roster is rejected before allocation. |
| Transfer action, target type and resolver pass | 10 | Includes switch defaults outside the defined transfer actions, checks for planet fuel or wreck passengers already filtered at line 199, and repeated load/unload phase checks. Normal unload orders clear their action after processing. |
| Fuel calculation, capacity and routing | 7 | The fuel dunnage case at line 301 skips the ordinary load path, leaving the positive optimal-fuel pickup and its notice unobserved. Re-estimating the same leg uses ship and cargo mass and excludes onboard fuel from that cost. The empty-tank campaign can still route at a fuel-free warp. |
| Recycler ownership and task completion | 2 | The missing sides are an unowned Ultimate Recycling recipient (661) and a living fleet already idle when its last task is canceled (726). The recycler path first checks that the world has an owner. |
| Failing remote-miner load | 1 | Line 369 records zero cargo credited to an empty collector when an orbital mining fleet has ore and the surface has none. The collection must yield the available ore for this campaign to pass. |

The [measurement record](SDL-STARS-ENDURANCE-RESULTS.json) lists the source line, column and true or false side for every group. Some entries are guarded by earlier conditions. Reachability of the others remains open.

## Earlier turn-generation campaigns

| Workflow | What the campaign verifies |
| --- | --- |
| Three empires settle one planet | Identical colony fleets land in the same year. Tied forces leave the planet unowned. A winner gets the colony and the other players receive loss reports. Six permutations compare the surviving population in the host and winner’s files. |
| Bulk freight | Convoys of 1, 312, 313 and 320 identical freighters collect ironium, fly four light-years, turn back and unload. Load All establishes each convoy’s capacity. Fill and Wait check departure cargo against that capacity. The passing controls also check surface stocks against an empty round trip. |
| Mine laying and detonation | Stationary and moving Space Demolition fleets lay standard mines and speed traps over several years. The tests check mine counts, field identity and scheduling. Eight detonation cases check casualties, damaged ships, owner immunity and messages where fields overlap. |
| Colony founding and production | Check inherited orders for ordinary, Claim Adjuster and Alternate Reality settlements. Compare minimum, maximum and one-off terraforming over two years. A three-year queue builds defenses while waiting for a packet driver or target, then resumes shipping. |
| Packet impacts | Six four-year deliveries test a Packet Physics empire immune to gravity and temperature. The host records temporary and permanent environment changes across the midpoint and at each limit. The recipient’s turn verifies either a surviving colony or its destruction. |
| Ship gifts and routing | Compare rejected gifts with a successful gift at the recipient’s design limit. Check a full 512-fleet roster, passengers, hostile relations and a mixed-design offer. Existing fleets and newly built ships take a colony route, respect an explicit waypoint and handle an empty tank. |
| Receiving multiplayer orders | A two-player host checks valid, missing, draft, wrong-seat, wrong-year, wrong-game and wrong-generation files. Correcting a bad submission yields both players’ next turns. A seven-player host resolves the loss of a player’s last fleet and colony, verifies six submissions and tries to advance. |

## Issues from those campaigns

| Issue | Reproduced outcome |
| --- | --- |
| [#119 · Three-way colonization](https://github.com/madebyjeffrey/sdl-stars/issues/119) | With the winner fixed in the second seat, swapping the two losing forces changes the surviving population from 400 to 1,600. The three empires use the same race and the same landing forces in each replay. |
| [#118 · Bulk freight percentages](https://github.com/madebyjeffrey/sdl-stars/issues/118) | A 65,730 kT convoy departs with 65,700 kT on Fill to 100%, or 32,850 kT on Wait for 50%. Load All takes the full 65,730 kT from the same colony. |
| [#117 · Eliminated player blocks hosting](https://github.com/madebyjeffrey/sdl-stars/issues/117) | The report confirms that all six survivors have submitted. Conditional generation stays at 2401. Forcing the turn produces a 2402 file for every survivor. |
| [#116 · Orders from another game](https://github.com/madebyjeffrey/sdl-stars/issues/116) | The host correctly reports a mismatched game ID or generation, then advances when asked to generate only if all turns are in. |
| [#115 · Draft treated as submitted](https://github.com/madebyjeffrey/sdl-stars/issues/115) | A current file with its submitted bit clear is reported as turned in and lets the conditional host advance. |
| [#114 · New minefield reported as enlarged](https://github.com/madebyjeffrey/sdl-stars/issues/114) | A moving layer adds 100 mines to an existing field and creates a new 20-mine speed trap. Both reports say an existing field grew. |

## Initial turn-generation campaigns

| Workflow | Evidence from the saved turns |
| --- | --- |
| Fuel, freight and orbital resupply | Exact loads, wait thresholds, dunnage, reserved stock, full suppliers and under-capacity routes. A freighter that targets a stationary scout over its own colony draws minerals and colonists from the surface, then unloads to the surface. A four-year relay waits until another ship restocks the source, reserves surface boranium, loads germanium as dunnage, flies out and returns its cargo. An unresupplied control stays put. |
| Convoys, gates and wormholes | Four- and nine-ship follow chains arrive in either fleet-ID order. Gate cases check both endpoints, permission to travel, cargo and colonist restrictions. A freighter’s wormhole round trip checks the host and private positions and discovery flags. A coordinate waypoint at the same entrance stops there. |
| Waypoint orders and theft | Tests check cancellation messages as well as fleet survival and order removal for invalid colonization, mining, transport and merging. Ordinary, Pick Pocket and Robber Baron scanners attempt the same transfers against a fleet and a planet. |
| Packet production and arrival | Launch ironium, boranium, germanium and mixed packets, combine launches, overdrive the accelerator, and cancel a launch with no driver or destination. Follow shipments through a full catch, a partial catch and an unprotected impact. Check surface minerals, population, terraforming, destruction and message recipients. |
| Colony reconstruction and shipyards | Build each of nine scanner tiers, automatically select the best scanner and reject a duplicate. Activate a Genesis Device, unload a resupply ship, rebuild the installations and check they stay built. Refit an Orbital Fort, a 200 kT Space Dock and an unrestricted Space Station. At the 512-fleet limit, distinguish lost ships from ships absorbed by a healthy or damaged local fleet. |
| Population, repairs and recycling | Repel or win ground invasions, exercise planetary defenses and Alternate Reality landing restrictions. Compare Inner Strength passenger growth in deep space, at a foreign world and above a full hold at home. Verify annual repairs and fuel generation. Compare material recovered from ordinary and gifted hulls at an ally’s colony with and without a base and Ultimate Recycling. |
| Multiplayer batch hosting | Both SDL and the command-line host advance two two-player games through binary, JSON and CBOR saves. Each year checks all four private turn files, the status reports and a conditional run while submissions are outstanding. |

## Issues from the initial campaigns

| Issue | Expected and observed |
| --- | --- |
| [#109 · Load Optimal](https://github.com/madebyjeffrey/sdl-stars/issues/109) | A supply fleet has 200 mg available. The freighter reports a shortage and stays empty. From the same opening, loading exactly 100 mg completes the first 20-light-year leg. |
| [#110 · Packet terraforming notices](https://github.com/madebyjeffrey/sdl-stars/issues/110) | The host save and the colony owner’s turn agree on the changed environment. Its owner receives the impact report. The sender receives both terraforming notices, including the one addressed to the owner. |
| [#111 · Shipyard capacity notices](https://github.com/madebyjeffrey/sdl-stars/issues/111) | The Space Dock and Space Station both build the ships ordered. The owner receives the same generic notice as for an Orbital Fort, omitting the dock’s 200 kT limit and the station’s unrestricted capacity. |
| [#112 · Long convoy follow orders](https://github.com/madebyjeffrey/sdl-stars/issues/112) | With identical ships, fuel, positions and an eight-light-year leg, a 12-scout chain arrives intact when its leader has the lowest fleet ID. Three scouts stay behind when the leader has the highest ID. |
| [#113 · Waiting order changes source](https://github.com/madebyjeffrey/sdl-stars/issues/113) | A freighter loads 6 kT from fleet 2 and waits for 21 kT. The saved waypoint changes its target to the planet below. Next year the ship completes its load from the surface and departs even though fleet 2 still has no ironium. |

## Earlier remaining turn-generation coverage

The [outcome inventory](SDL-STARS-TURN-OUTCOMES.csv) identifies all 3,200 mapped outcomes by file, function, line, column and true or false result. Across all three files, passing campaigns have 412 outcomes left. Other passing test types cover 112 of these.

| Largest remaining campaign gaps | Campaign outcomes missed | All-test outcomes missed |
| --- | ---: | ---: |
| `ParseCmdLine` | 79 / 167 | 46 / 167 |
| `FGenerateTurn` | 44 / 182 | 41 / 182 |
| `FBuildObject` | 40 / 218 | 9 / 218 |
| `SatisfyOrders` | 33 / 622 | 33 / 622 |
| `TransferToOthers` | 33 / 34 | 33 / 34 |
| `MoveFleets` | 27 / 272 | 27 / 272 |
| `Produce` | 18 / 120 | 6 / 120 |
| `MoveThings` | 16 / 218 | 16 / 218 |
| `FTravelThroughMineFields` | 16 / 190 | 16 / 190 |

Some outcomes need a different kind of test. The generation files include command-line parsing, old save migration and failed file operations. All 33 outstanding outcomes in `TransferToOthers` belong to a deferred delivery list that normal orders replay never populates. `FGenerateTurn` also repeats the same single-waypoint fleet-follow condition inside the opposite arm of its preceding test. Both remain in the denominator. [Deferred transfer analysis](KNOWN-BUGS.md)

## Repeating the measurement

With the instrumented builds from the [coverage setup](SDL-STARS-WORKFLOW-TESTING.md#running-the-arrangement), run `make test-turn-coverage COVERAGE_OUT=dist/turn-coverage` using a fresh output directory. It writes `coverage.json`, per-test logs, `turn-outcomes.csv` and `turn-uncovered-lines.csv`. The command checks both 100% turn-generation targets and returns a failing status when coverage falls short or a campaign fails.

Run the 24 waypoint campaigns with `ctest --test-dir dist/macos-sdl-debug -L waypoint_resolution --output-on-failure`. Both debug and instrumented runs produced 18 passes and six issue-linked failures. Each failed case contributes zero counters to the reported coverage.

The cumulative campaign measurement reuses the previous profiles for 101 registered cases and 13 external gameplay groups, including the three 16-player, 2,000-turn games. Across the resulting 125 registered cases, 102 passed and 23 failed. The all-test totals also include the prior passing full-suite profile. All three product binary hashes and 222 source hashes matched. Independently filtering to matching product function and counter layouts reproduced every per-file line and branch count.

Native regression matched all 519 reference saves, including 29 unused-storage warnings. Both tutorial checks passed. Eighteen of 20 SDL unit targets passed, including all three turn targets. The two known failures reproduced in [report cleanup #98](https://github.com/madebyjeffrey/sdl-stars/issues/98) and [AI packet diplomacy #105](https://github.com/madebyjeffrey/sdl-stars/issues/105). The [measurement record](SDL-STARS-ENDURANCE-RESULTS.json) contains the test names, dispositions, source hashes and counts.
