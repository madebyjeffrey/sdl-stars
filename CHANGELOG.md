# Changelog

Changes from the original Stars! 2.6jrc3 (tag `2.6jrc3`, branch `2.6j`).
Entries marked **host results** change turn generation, so a 2.8 host can
produce different results from a 2.6j host for the same turn.

## Unreleased

- Regression trace launches use native paths on Windows and Wine paths when the executable runs under Wine.

- The mine-laying waypoint message uses a defined text color.

- Empty gauges return zero using a defined scale flag.

- AI freighter targeting initializes its mineral index before the minimum search copies it.

- Closing the battle replay returns a defined modal result, and timer-driven playback advances one step.

- Closing the score dialog returns a defined modal result.

- Opening a game uses a defined temporary size for the mine pane before the frame lays it out.

- Windows x64 builds require Visual Studio's bundled Clang 22 or newer.
  The Windows release and test workflows use the same compiler and SDK.

- Windows turn generation accepts forward slashes in game paths and writes
  backups beside each game, including games stored in dotted directories.

- Native formatting writes validated `%n` counts directly, so Windows
  builds can format text without triggering the CRT's invalid-parameter handler.

- Sorting report text preserves the order of names when the system string
  comparison returns a value outside the report's 16-bit range (#194).

- Completing the tutorial's turn tasks and generating the next year no longer
  crashes in optimized builds (#193).

- The publication file-limit campaign allows more time to build its 700-turn
  fixture on disk-backed systems (#184).

- The Macinti AI uses all ten starbase recycle slots without tripping span
  bounds checks during turn generation.

- A game status change preserves the text and recipient of a message being
  composed.

- Ctrl+A selects the draft in the message editor without submitting the
  turn (#185).

- Starting mineral bonuses use aligned temporary storage when generating
  worlds, so packed planet records are safe to access.

- ZIP export preserves existing files when it cannot reserve a temporary
  archive or fit the temporary filename. A failed export removes only its own
  temporary file.

- Large fleet fuel estimates remain positive when a route’s fuel demand exceeds
  the largest representable quote, including routes with fuel generation.

- **Host results** — A mine collision charges fuel for travel up to the
  collision. Surviving ships retain their share of the remaining fuel (#164).

- **Host results** — Alternate Reality fleets calculate fuel range with
  the passenger mass left after acceleration casualties (#165).

- **Host results** — A fleet that loses ships in a warp-10 reactor accident
  calculates range and fuel use from the surviving ships and fuel (#161).

- **Host results** — Fleet range uses the farthest distance the tank can
  cover at the rounded travel cost, including short legs that round to zero
  fuel use (#160).

- **Host results** — Under-engined ships use the full fuel penalty even
  when the mass and distance exceed the old integer calculation (#156).

- The Export Orders dialog keeps the player’s orders-file filter alongside
  the all-files option.

- **Host results:** A full packet roster cancels the launch without charging
  the colony and reports that no packet slot is available. An automatic
  order stays queued without a false queue-completion notice (#148).

- **Host results:** Reserved production rows are canceled without consuming
  minerals or blocking the next valid construction order (#162).

- **Host results:** Ship construction canceled for a missing starbase or an
  unavailable design leaves this year's minerals and resources available
  for other production (#150).

- **Host results:** A completed Genesis Device clears the surface stock for
  the rest of the production queue and the saved turn (#157).

- **Host results:** Terraforming skips climate endpoints that clamp to the
  current value, so a paid order can improve another axis (#159).
- **Host results:** On a moving minefield collision, surviving ships
  retain their share of the fleet's minerals (#163).

- **Host results:** Large fleets keep sweeping mines after their combined
  sweep power exceeds the signed display limit (#155).

- **Host results:** Hosting cancels a deep-space scrap order and preserves
  the fleet and cargo when its first salvage packet cannot be created (#146).
- **Host results:** Minefield crossings retain all disjoint intervals and check
  them in order of entry along the route (#147). The smallai4 native regression
  first changes at turn 135 (2535), with its first affected checkpoint at turn 150.

- **Host results**
  Resolve simultaneous ground landings with 64-bit combat totals and preserve
  integer casualty rounding when the combined strength exceeds 32 bits (#152).

- **Host results**
  Exclude technology points from newly eliminated empires and send the
  elimination victory notice to the surviving player even if scores tie (#154). The
  first changed scores are in smallai4 at turn 80, oneai1 at 84, oneai5 at 107,
  oneai6 at 110, and smallai6 at 129. The native baseline includes these scores.

- **Host results**
  Correct mineral packet casualties on large colonies whose population
  made the intermediate damage product overflow (#153).

- **Host results**
  Preserve the correct surviving population after large ground landings
  by widening the intermediate casualty calculations (#152).

- **Host results**
  Count all queued colony landings during turn generation. More than
  1,000 landings previously discarded the excess colonists and could alter
  the winner of a contested planet (#151).
- **Host results** — A complete mobile ship design saved with zero slots
  regains its catalog slot layout and a Quick Jump 5 engine on load (#158).
- A failed final turn publication reports the host save write error after
  rollback, including during otherwise quiet hosting (#166).

- **Host results:** Forced generation rejects a current submission that it
  fails to read, preserving the game for a retry after the orders are replaced
  (#149).

- Host validation exits with status 2 when it cannot load the host save
  (#144).

- The host batch command returns failure status 2 when it rejects a later
  batch entry. Turns already generated remain committed (#143).

- **Host results:** When several players land colonists at the same planet,
  the winning force takes casualties based on the strongest opposing force
  regardless of player seat order (#119).

- **Host results:** Load Optimal draws enough fuel for the next leg from the
  named supply fleet when fuel is available (#109).
- **Host results:** Pending transport orders retain their named supplier across
  turns (#113). Orders to transfer to a scrapped fleet are canceled (#122).
- **Host results:** Large fleets use their full capacity to calculate Fill Up
  to and Wait for percentage thresholds (#118).
- **Host results:** Loading from a mining fleet draws from its hold first and
  then from the eligible planet surface, conserving cargo (#120).
- **Host results:** Set Amount returns excess cargo to its waypoint depot after
  other fleets unload, including deliveries from fleets with higher IDs (#124).

- **Host results:** Standing follow orders carry the lead fleet’s waypoint
  through the whole convoy regardless of fleet ID order (#112).

- Home, End, Up and Down navigate the fleet battle-plan dropdown.
  Return applies the highlighted plan, and Escape cancels the open list (#108).

- The game library imports combined turns after a missed deadline and opens the
  player at the latest year (#107).

- The Progress Timeline chart menu accepts clicks and keyboard selections on
  macOS (#99).

- The scanner's measuring tape releases capture when the button that started
  the drag is released. Middle-button and Shift+right-button drags both work
  (#101).

- Fleet reports show the quantity and units for Load Exactly transport orders
  (#102).

- Fleet reports show the selected percentage once for Fill Up to and Wait for
  transport orders (#103).

- Fleet reports show the current fuel wait instead of the next waypoint's
  task while the fleet is waiting for fuel (#104).

- **Host results:** Cybertron skips offensive mineral-packet targets marked
  Friend by the sender (#105).

- **Host results:** Packet terraforming sends the colony notice to the colony
  owner. The packet sender receives the sender's notice (#110).

- **Host results:** A mine layer reports a new field for each mine type it
  disperses when it also increases an existing field of another type (#114).
- **Host results:** A player can create a minefield in the last free slot even
  when wormholes are present (#121).

- **Host results:** Starbase completion notices use the hull's shipbuilding
  limit. Space Docks report their 200 kT limit and Space Stations report that
  they can build ships of any size (#111).

- **Host results:** Players receive a notice when a battle with too many
  ship stacks delays their fleets' waypoint orders (#123).

- **Host results:** Planet transport orders are canceled if the fleet is out of
  orbit, preventing remote cargo transfers and divergent turn results (#106).

- Clearing a game's report now preserves dots in its directory path and
  removes the intended `.chk` file (#98).

- The message pane stays responsive when a long private message needs a
  scrollbar. Repainting the edit preserves its scroll position (#97).

- New Game releases the library name after a failed initial write, including
  when the failed creation leaves a save journal with no previous game files.
  Journals with recoverable data are preserved (#96).

- Return to Library now saves orders and history together. Previously a
  history write failure could leave new orders on disk. A failed Save or
  Save & Submit preserves the active player and edits for retry (#95).

- Conditional hosting (`-t`) loads each game before checking its submitted
  orders. Single games and batch entries wait for current human submissions,
  including when an older submission is redelivered (#94, #100). A host-file
  load failure exits with status 2.

- The host's status report (`-v`) lists a player's saved draft as partially
  done until the player submits it (#115).

- Hosted turn generation creates missing player turn files when advancing a host-only or partial game. A failed generation restores the previous host, orders, turns and backups, and stops the batch with exit status 2.

- The Race Wizard growth arrows now bypass habitat immunity checks. Clicking
  either arrow previously read beyond the three habitat axes.

- **Host results:** A complete mobile ship design saved with zero slots
  regains its catalog slot layout and a Quick Jump 5 engine on load (#158).

- **Host results:** Terraforming ignores climate endpoints that clamp to
  the planet's current value. A paid order can still improve another axis
  when one axis has already reached its limit (#159).

- **Host results:** After a warp-10 reactor accident, the surviving fleet
  uses its current fuel and composition to calculate range and spending (#161).

- **Host results:** Malformed production entries have bounded design lookups
  and cannot block the next valid order or consume minerals (#162).

- **Host results:** A queued ship or starbase canceled during hosting
  because its prerequisites are missing leaves that turn's minerals and
  resources available for other production (#150).

- **Host results:** Mineral packet impacts calculate large colonies’
  casualties without overflowing the population and damage product (#153).

- **Host results:** An empire eliminated during the turn loses its technology
  points before ranking. A sole survivor receives a victory notice even with
  a score of zero. If everyone is eliminated, every seat receives a defeat
  notice (#154). The first affected native regression checkpoints are
  smallai4 at turn 80,
  oneai1 at 100, and oneai5, oneai6 and smallai6 at 150.

- **Host results:** Large fleets keep their minesweeping power when the total
  exceeds the range of the signed sweep field (#155).

- **Host results:** The landing queue grows with the number of fleets, so
  simultaneous colonization counts every fleet when more than 1,000 land
  in the same turn (#151).

- **Host results:** Ground combat and settlement calculate casualty ratios
  without overflowing the intermediate products on large landings (#152).

- **Host results:** Forced hosting stops when a current orders file fails
  to load. The host preserves the current game and submissions for retry
  (#149).

- **Host results:** A scrap order in deep space is canceled if there is no
  room for its first salvage packet. Hosting continues and the fleet keeps
  its cargo (#146).

- Host validation returns failure when the host save cannot be opened (#144).

- Batch hosting returns failure if a later batch entry is rejected after
  earlier games have advanced (#143).

- **Host results:** A mine layer that enlarges an existing field and creates
  a field of another type reports each result separately (#114). The last
  free minefield slot is available even if a wormhole follows the fields
  in the object list (#121).

- **Host results:** Simultaneous landings count the strongest losing force
  when determining the winner's colonization casualties (#119).

- **Host results:** Set Amount rechecks excess cargo after other fleets
  unload, so late deliveries do not change the departing load (#124).

- **Host results:** Space Dock and Space Station completion notices report
  their shipbuilding limits (#111). Fleets delayed by the battle stack limit
  receive an explanation in their owner's turn (#123).

- The host reports valid draft orders as partially done and waits for the
  player to submit before conditional generation (#115).

- Save and Save & Submit can be retried after a blocked orders or history file
  is cleared. `NATIVEFAMILY` recovers the failed save journal even when the
  active game still holds the family lock (#95).

- Hosted turn generation now creates missing player turn files when advancing a host-only or partial game.

- Added PascalCase C++ wrappers for labels, panels, group boxes, radio groups,
  numeric edits, scrollbars, scrolling panels and tab strips/pages. Stack and
  grid layouts share measurement with custom game controls. `NewPlanNameDlg`
  now arranges its fields and buttons automatically; `RelationsDlg` uses a
  standard group frame, and the planet pane shares scrolling geometry.
  Nested control-parent panels participate in dialog Tab navigation. Existing
  cargo parsing, game rules and save formats remain unchanged.

- Completed the Battle Lab tactics increments: named independent program copies,
  paired A/B experiments with resumable saved reports and text export, and a VCR
  decision inspector using captured programs. Compound AND/OR/NOT conditions,
  enemy range/weapon reach, per-group states, guarded transitions and round timers
  share one model across text, ladder and function-block views. Schema 3 reads
  existing versions 1/2; engine fingerprints guard report replay/resume. Ordinary
  game combat and game-file layouts are unchanged.

- Battle Lab now supports repeatable batches with saved seed schedules, immutable
  run inputs, survivor/resource-loss summaries and individual trial replay.
  Fleet programs and per-design overrides select native tactics and target
  categories from ordered round/ship/shield conditions. Ladder, function-block
  and text views edit the same validated program; decision traces explain each
  round's rule. The lab library writes schema 2 and reads schema 1. Normal game
  battle orders and game-file records are unchanged.

- `PaintEdit` now updates multiline scrollbar ranges without invalidating the
  control during its own paint. The former repaint loop could starve timers and
  leave presented text stale, including in the Battle Lab program and batch
  dialogs. A regression checks that painting a multiline edit leaves no pending
  invalid region.

- Runtime structures now use Boolean flags and ordinary unsigned fields for
  246 former bitfields. Values outside their original widths are rejected by
  record encoders instead of being silently truncated; file layouts remain
  unchanged. `FBuildObject`, `CMaxMines`, `CMaxFactories` and production forecasts
  explicitly limit installations to 4095. Battle countdowns and starbase-design
  counts use ordinary decrements, preserving the subtraction previously hidden
  in bitfield overflow. Native planet arrays can exceed 64 KiB and still support
  generation rollback. Valid-value contracts and frozen catalog images are
  checked independently of expanded native layouts. Native and host regressions
  each match 519 checkpoints through turn 150, with 29 unused-storage warnings
  and zero differences/errors; no baseline changed.

- `GenerateFleetDlg` now centres the fleet preview over the workbench on each
  opening instead of using the resource template's screen position (0, 0).
  The smoke test checks placement again after moving the owner window.

- JSON and CBOR gameplay loading and saving now use owned record cursors instead
  of temporary binary images. Existing disclosure, replay, marking and appended
  turn behavior remains shared with the binary loaders. `FGenerateTurn` restores
  session values, random seeds and original heap addresses after failure, so
  callers can retry without reloading recovered files. Successful generation and
  binary record layouts remain unchanged; no regression baseline was changed.

- Battle Lab now generates fleets for the selected player, with size, combat
  style, hull mix and economy options, a live preview and repeatable variations.
  Generated designs obey race/technology restrictions, resource budgets and
  whole-battle replay limits. Use fleet replaces that player's fleet; cancelling
  preserves it. Existing library entries, replays, combat rules and game-file
  records are unchanged. Generated ships remain editable and can be saved normally.

- Owner-drawn list selection and focus now preserve the two-pixel recessed
  border. `FDrawOwnerList` clips callbacks inside the frame, preventing the
  component palette's selection indicator from flattening it between paints.
  A pixel regression covers focus gain/loss and selection for both border styles.
- The Battle Lab now registers the game's component-information popup class.
  Right-clicking either the icon or name in the designer shows that part's
  actual statistics. `FakeListProc` hit-tests displayed row rectangles, including
  smooth-scroll offsets, and ignores blank space instead of reusing a selection.

- Added File → Save Format preferences and CBOR alongside binary 2.85 and JSON.
  JSON schema 2 derives encoding counts, masks and lengths while optional hints
  preserve exact conversion; schema 1 remains readable. Saves now use recoverable
  family transactions, including backups, with cross-process locking and recovery
  after an interrupted host. `FGenerateTurn` now treats output and backup failures
  as failures instead of reporting a successful partially written turn.
  Batch generation stops with exit status 2; the desktop stops repeated generation
  or waiting when the required save fails.
  Successful turn generation and binary record layouts remain unchanged.
  Native, host, JSON and CBOR regressions each match all 519 checkpoints;
  no scenarios or turns moved. Both structured formats preserve all 655 corpus
  files byte-for-byte through conversion back to binary.

- Battle Lab now shows ship groups in a visual grid, with click/plus adding,
  double-click editing, player rosters and allied teams for up to 16 players.
  A persistent JSON library stores independent ship designs and complete battle
  setups, including unfinished drafts. It shares the game's JSON codec and
  native file services, with staged writes, external-change detection and
  protection against concurrent workbench writers. Combat rules and game-file
  records are unchanged; programmable AI remains future work.

- `CompatRouteEvent` now preserves SDL wheel deltas for natural scrolling.
  It previously negated events marked `SDL_MOUSEWHEEL_FLIPPED`, undoing the
  macOS scroll-direction preference. Input tests cover both axes and smooth
  list movement in both directions; ordinary wheel events are unchanged.
  All 32 selected desktop checks pass; native regression matches all 519
  checkpoints with no scenarios or turns moved.

- `CompatListProc` now scrolls by pixels and retains fractional wheel input.
  Previously small Magic Mouse/touchpad events were discarded and larger
  events jumped three whole rows. Tall component tiles now scroll at text-list
  speed; painting, selection and item rectangles share the partial-row offset.
  `FTrackSlot` takes its preview origin from the displayed item rectangle.
  Keyboard and scrollbar row commands still align to whole items.
  Native regression matches all 519 checkpoints; no scenarios or turns moved.

- Save documents now support JSON schema 1 alongside unchanged binary 2.85.
  Commands, messages, battle continuations, AI history and universe data use
  shared named-field models. `--save-format=json|binary` selects output; loading
  and managed-library inspection detect either format. `stars-host --convert-save`
  converts existing files without regenerating state or salts. The format API
  and JSON runtime writes validate, stage and atomically replace individual files;
  binary remains the default. Turn-generation rules and baselines are unchanged.

- Designer and VCR movement labels now use UTF-8 character strings. The old
  byte table contained legacy fraction codes and passed an unsigned pointer
  to the typed `%s` formatter, producing unreadable Initiative/Moves values.
  The workbench smoke test covers every movement label.
- The Battle Lab designer initially focuses its component list. Cocoa modal
  sessions now preserve each window's previous level while retaining modal
  input handling, so ordinary dialogs do not acquire a floating window level.
  Native screenshot-preview ordering still needs desktop confirmation.

- `FTrackSlot` now displays the dragged component in a temporary child above
  the designer's controls. The old background blits let the component list
  cover the preview and could restore stale pixels after repainting. Preview
  cleanup releases the window and mouse capture before applying the drop.
  The smoke test checks both over-list and over-hull previews at 1x/2x, waits
  for capture/rendered frames and checks that no preview remains after release.
  Native and host regression each match all 519 checkpoints; no scenarios or
  turns moved.

- Initial window display now invalidates and paints all visible descendants;
  `HwndCreateDialog` also prepares nested controls before presenting its frame.
  Previously an initialization-time validation could leave a scrollbar's
  empty black canvas in the first displayed frame. A pixel regression covers
  a nested list scrollbar before the message loop runs. Game rules and file
  formats are unchanged. Native regression matches all 519 checkpoints;
  no scenarios or turns moved.

- Added owned save documents for host/player state, orders and history, with
  typed main records, optional knowledge and explicit 2.85 compatibility
  payloads. Existing binary writers use the shared adapter; documents can also
  be read and rewritten independently of live game heaps, retaining appended
  segments and exact bytes. JSON and format selection remain future work.
  Native and host regression each match all 519 checkpoints; no scenarios or
  turns moved.

- `FGetMouseMove` and `FGetRMouseMove` now dispatch pending paints while
  tracking a drag. Discarding them left child scrollbars invalid and prevented
  SDL from presenting the ship designer's dragged component until release.
  The Battle Lab test now checks a presented preview while the mouse is held
  and the component scrollbar when opening the designer. Native regression
  matches all 519 checkpoints; no scenarios or turns moved.

- Separated save preparation, per-battle disclosure and orders-template updates
  from binary record emission, preserving file format 2.85 and operation order.
  See [save pipeline](docs/SAVE-PIPELINE.md) for the remaining work before JSON.

- `FWriteDataFile` now writes obscured planets from a copy. Previously it hid
  the live starbase temporarily, and a write exception could leave it hidden
  and produce an incorrect host recount. Success and injected-failure tests
  now verify that the live planet is unchanged during output. Native and host
  regression each match all 519 checkpoints; no scenarios or turns moved.

- Battle Lab now opens the game's visual ship designer from **Add design** and
  **Edit design**. It applies the fleet's race/technology restrictions and keeps
  chosen ship images. Cancel preserves the fleet; accepting a design does not
  write game orders or alter the previous replay. Existing combat rules and
  game-file records are unchanged. Native and host regression each match all
  519 checkpoints; no scenarios or turns moved.

- Added `stars-battle-lab`, a separate SDL battle workbench with two editable
  fleets, predefined race/technology restrictions, resource budgets, ordinary
  battle plans, repeatable seeded simulation and the existing VCR. Setups are
  session-only in this first version. Its C++20 `stars.battlelab` module uses
  the production combat engine; game rules and file formats are unchanged.
  Native and host regression each match all 519 checkpoints; no scenarios or
  turns moved. See [Battle Lab](docs/BATTLE-LAB.md).

- `TrackMenu` now retains the selected command ID for `TPM_RETURNCMD`.
  Its Boolean return type previously reduced every nonzero command to 1.
  Popup selection, cancellation and teardown contracts cover the fix.
  Turn generation and game-file formats are unchanged; native and host
  regression each match all 519 checkpoints with no scenarios or turns moved.

- `FCompatModalInputTarget` now accepts input to popups owned by the active
  macOS modal dialog. Previously combo-list clicks were discarded because the
  popup has a separate SDL window, blocking Continue, designer and new-game
  workflows. A direct SDL input test also verifies unrelated windows remain
  blocked. Turn generation and game-file formats are unchanged; native and
  host regression each match all 519 checkpoints with no scenarios or turns moved.

- `FExportLibraryOrders` now preserves the formatted filter length separately
  from the default extension length. Previously its save chooser received a
  truncated filter and could not export orders. The file-workflow test now
  fails promptly on unexpected message boxes instead of timing out.
  Turn generation and game-file formats are unchanged; native and host
  regression each match all 519 checkpoints with no scenarios or turns moved.

- Removed desktop map printing: File/Print Map, PDF export and physical-printer
  submission are no longer available. Removed the printing backend, its tests
  and Cairo/Poppler/CUPS build requirements. Game-file formats and turn
  generation are unchanged. Native and host regression each match all 519
  checkpoint files; no scenarios or turns moved.

- `FZipLibraryDirectory` now removes a failed export's temporary file only after
  successfully creating it. Previously, exhausting temporary-name retries could
  delete another writer's file, and a truncated temporary pathname could delete
  the existing destination archive. Failure preserves occupied candidates and
  existing exports; owned temporary files are still cleaned up. This does not
  change turn generation or game-file formats. Native and host regression each
  match all 519 checkpoint files; no scenarios or turns moved.

- RDL variant `apply` now retains and validates the enclosing union type before
  returning a record constructor result. Direct projections previously bypassed
  union requirements, and nested generic inference treated a case name as an
  unknown type. Case projections remain available; regressions cover direct
  validation, nested generics, typed empty aggregates and owner-dependent trait
  arguments. Native regression matches all 519 checkpoints; no scenarios moved.

- RDL constructor checking now retains the enclosing generic definition's type
  parameter scope. Valid record constructors in generic rules previously failed
  with an unbound-variable error. Global bindings retain separate scopes; tests
  cover several instantiations and trait calls forcing owner-validated generic
  results. Native game checkpoints are unaffected.

- RDL `validate_value` now finishes owner-dependent checks on retained trait
  arguments when an application is selected. Ownerless arguments previously
  stayed unchecked indefinitely. Validation uses each selection's owner while
  preserving already-owned inputs; regressions cover reusable applications,
  generic records/variants, cached checks and atomic failure. Native game
  checkpoints are unaffected.

- RDL `context` now distinguishes a named entity from a nested value with the
  same type. Nested requirements and derived properties previously read the
  containing object's `self`. Regression tests preserve nested `self`, outer
  owner context and named-reference identity. Native checkpoints are unchanged.

- RDL `instantiate_trait` now uses owner-sensitive argument keys for evaluation,
  separate from logical trait identity. Cached applications previously reused
  another owner's metadata and skipped its requirements. Regressions cover
  both evaluation orders, retained results and generic wrappers. Native game
  behavior and checkpoints are unaffected.

- RDL variant constructor registration and `apply` now retain and infer the
  enclosing type parameters. Generic payloads previously reached normalization
  with unresolved variables. Checking, field access and matching now substitute
  those parameters and reject incompatible instantiations. Generic variant
  regression tests pass; native game checkpoints are unaffected.

- RDL `query_item_type` now preserves captured argument types on partially
  applied functions. Empty `List.sum` and `List.product` previously returned
  integer identities for real projections. Regression tests cover empty,
  filtered and populated queries for both numeric types; native checkpoints
  are unaffected.

- RDL `pattern` now obtains entity-reference types from their declarations.
  Direct and query references previously missed valid named cases or selected a
  wildcard instead. Object, optional and trait-reference regressions cover the
  fix; native game checkpoints are unaffected.

- RDL `instantiate_trait` now defers provider constraints until component
  composition, matching named traits. Templates previously rejected base values
  that modifiers would make valid. Scalar and record regressions cover both
  repaired and invalid final values; native game checkpoints are unaffected.

- RDL `instantiate_trait` and variant `apply` now validate normalized arguments
  and payloads before use. Structural records previously bypassed their `require`
  constraints. Regression tests cover rejected queries, retries and atomic loads.
  The experimental interpreter does not change native game checkpoints.

- `CreateWindowExA` keeps modal `#32770` dialogs independent on Cocoa while
  retaining their Win32 owner and modal behavior. Native SDL parent attachment
  made the race wizard stutter while dragging; the same creation path is used by
  the New Game wizard. Cocoa modal sessions process input only for the active
  dialog; modeless dialogs and other platforms keep native parenting.

- `DrawBtn` now draws the spinner arrows slightly smaller and keeps them centered
  in their existing buttons. Button size and hit targets are unchanged.

- `FTrackBtn` now passes an empty optional label to `DrawBtn` for unlabeled
  controls. The race wizard's growth-rate buttons previously passed `NULL`,
  which was converted to `std::string_view` and crashed while drawing the
  first press. Increasing or decreasing the ideal growth rate now works.

- Runtime object-target access keeps `OBJ` and `PART` pointer storage compatible
  with the active Win16 packing while dispatching `PART` snapshots through an
  aligned typed view. The first variant-storage attempt triggered Linux
  alignment errors; current native and host regression runs still match all
  519 checkpoints. `FCanTerraformLppl` now represents unavailable terraform
  output with `std::optional` and preserves unwritten cost entries, matching the
  old output-parameter behavior.

- `CchSprintfFields` now links from the shared formatter library. Standalone
  SDL compatibility tests previously failed to link because its definition
  was only in the core object target. The formatter implementation and game
  output are unchanged; native and host regressions each match all 519
  checkpoints.

- `NewGameWizard` now uses the bounded filename copy length to remove the
  `.xy` extension. If the copy does not contain that suffix, it cancels safely
  instead of indexing before the basename. Valid filenames and saved records
  are unchanged.

- `DrawMineSurvey` now starts the fully surveyed unowned-planet label at the
  beginning of its local buffer. It previously measured uninitialized storage
  before appending the production value. The visible label now contains only
  the production value; game rules and saved records are unchanged.

- `CommandHandler` now snapshots the active file path before save and tutorial
  prompts or `WriteIniSettings` can reuse the shared work buffer. Returning to
  the title screen previously copied the last INI value into the game's base
  path instead of preserving its file family. The path is still bounded UTF-8,
  and only its final extension
  after the last path separator is removed. Game rules and saved records are
  unchanged.

- `FOpenGame` now rejects an oversized generated startup path before copying it
  into its 256-byte file-dialog buffer. A maximum-length basename plus `.hst`
  previously overflowed that local buffer; fitting startup paths and game file
  behavior remain unchanged.

- `DrawScannerSBar` now keeps enough local text capacity for the complete
  distance, unit, connector and location label. A valid long location name
  previously overflowed its 100-byte stack buffer. Bounded catalog writes
  and location appends preserve fitting output and complete UTF-8 names;
  screen clipping and saved records remain unchanged. No native regression
  checkpoint moved after regeneration and comparison.

- `FWasRaceFile` now owns its input path across reads, password prompts and
  close callbacks. Shared-buffer changes could previously replace the loaded
  race filename or its diagnostic, and a long error path could overrun the
  work buffer. Complete UTF-8 paths reach I/O unchanged; only diagnostic text
  is shortened to its buffer. Invalid path text is rejected before I/O. No
  native regression checkpoint moved after regeneration and comparison.

- `NewGameDlg` now bounds the blank-title filename fallback to the saved
  title's 31-byte UTF-8 budget. A longer basename previously overran the
  title field and could corrupt adjacent game state. The full filename and
  fixed record layout remain unchanged. No native regression checkpoint moved.

- `FLoadGame` and `FWriteLogFile` now admit complete UTF-8 basenames before
  changing load state, appending template orders or invoking file I/O. Their
  raw copies could overrun the shared basename or stage malformed text. Owned
  snapshots also keep filenames stable across shared-buffer changes and writer
  callbacks. The loader checks host/player identifiers before loading, and
  consistently uses the normalized game family for orders and recent files.
  Valid record bytes, storage widths and game rules remain unchanged. No native
  regression checkpoint moved after regeneration and comparison.

- `GenNewGameFromFile` now owns its source filename before logging changes
  shared buffers. With logging enabled, the command-line basename could lose
  its extension before the open, and a work-buffer input could become version
  text. Creation now opens the original complete UTF-8 filename, including
  extensionless names. Malformed paths and logging basenames exceeding their
  storage are rejected before staging. Definition contents, saved layouts and
  game rules remain unchanged. No native regression scenario or checkpoint moved.

- `ClearFile` and `OutputSz` now form complete report filenames within a
  capacity derived from the basename and extension limits. Their former
  256-byte arrays could overflow while clearing a report or truncate the path
  while writing one. Near-limit UTF-8 basenames now reach the intended `.chk`
  or `.log` file. Existing extension selection, report text, saved layouts and
  game rules remain unchanged. No native regression scenario or checkpoint moved.

- `FGenerateTurn` and `CreateBackupDir` now build complete backup paths in
  owned strings. A valid basename near its 255-byte limit could overflow the
  256-byte backup arrays or leave no room for a file extension. Rotation keeps
  the same directory names, copy/rename choices and file-operation order while
  leaving the shared basename intact. Saved layouts and generated turn contents
  are unchanged; no native regression scenario or checkpoint moved.

- `MakeNewName` now keeps ship-design clone suffix handling inside the saved
  32-byte name field. Empty names and short closing-parenthesis suffixes could
  read before that field; an unterminated field could also reach unbounded
  pixel measurement. Short names receive the existing ` (2)` suffix, and
  unterminated fields remain untouched. Normal digit stepping, UTF-8 fitting,
  saved widths, file formats and host turn results are unchanged.

- `SetPlanetTitleBar` now keeps the complete planet caption in bounded owned
  storage. Its former 30-byte local buffer overflowed when a valid UTF-8 planet
  name and the `Planet ` prefix exceeded that capacity. Planet names, stored
  field sizes, fleet captions, file formats and host turn results are unchanged.

- `AddMRUFile` now validates the complete UTF-8 recent-file path within its
  256-byte row before changing the list or writing preferences. The unbounded
  basename/extension join could overrun its local buffer, and malformed text
  could still rotate the list and publish nine preference values. Invalid or
  oversized paths now leave every recent-file row and preference untouched;
  fitting filenames, file formats and host turn results are unchanged.

- `FLoadGame` now rejects failed size/position queries instead of accepting two
  `-1` error results as matching EOF positions. `CbFileSize` returns an optional
  full-width count, and `StarsCopyFile` rejects an unavailable count before
  constructing a byte range. Existing successful loads/copies, saved widths and
  host turn results are unchanged.

- `FSetUpBatchProcessing` now reads the full returned file size into
  session-owned storage. Previously its signed 16-bit lowword conversion wrapped
  lists at 64 KiB and could place the cursor end before its buffer at 32 KiB.
  Batch cursor/end values are bounded indices; failed loading clears the owner.
  Existing short-list bytes, game records and host turn results are unchanged.

- `FSetUpBatchProcessing` and `FRunCmdLine` now read bounded batch filename
  lines, preserving LF, CRLF and an unterminated final line. Previously the
  unconditional last-byte removal truncated LF filenames and the copy loops
  could overrun the path buffer or read past the list. Empty, overlong or invalid
  UTF-8 paths now stop the batch; a failed `-b` setup reports command-line failure.
  Valid CRLF paths, game files and host turn results are unchanged.

- `ReadRt`, `RgFromStream` and tutorial record skipping now keep the source's
  remaining byte range. Truncated memory-backed headers and payloads report a
  corrupt-file error instead of reading beyond the resource. Partial read bytes
  are published as for file reads; an exhausted memory source stays distinct
  from file input. Tutorial failures clear the borrowed cursor and close created
  output streams. Valid tutorial bytes, file layouts and host results are unchanged.

- `OutputFileString` now appends a sized text view without narrowing its byte
  count to 16 bits. Previously 65536 bytes wrote nothing, and longer text lost
  each complete 64 KiB block. Existing short logging output, file formats and
  host turn results are unchanged.

- `WriteRt` now receives a readonly payload span and rejects payloads above
  its 1024-byte scratch capacity before copying, changing encryption seeds
  or publishing a record. Oversized input previously overwrote scratch
  storage and wrote malformed data without an error. Existing framing,
  valid record bytes, stored widths and host turn results are unchanged.

- `PszFromLongK` now rounds large numeric labels without overflowing signed
  32-bit arithmetic before its `999M` clamp. Debug builds could display values
  above 2146983647 as negative millions. Normal rounding, numeric storage
  widths, file records and host turn results are unchanged.

- `LogChangeName` now rejects names exceeding 31 UTF-8 bytes, malformed UTF-8
  and embedded NULs before changing the fleet or log. Previously it could
  write an overlong name that replay rejected. Borrowed name slices are staged
  before replacement, and failed name allocation/resize retains the current
  owner. Valid name bytes, record sizes and host turn results are unchanged.

- `PszGetCompressedString` now returns owned catalog text. Multiple lookups
  no longer overwrite one another, and retained popup, button-tracking and
  menu labels keep their storage alive. Fleet destination/task labels also
  return owned values. The decoder retains every catalog byte and its
  256-byte capacity; file records, report goldens and host turn results are
  unchanged.

- `PszPlayerName` now returns an owned label instead of shared work storage.
  A second lookup no longer overwrites the first result, and host-status
  formatting retains the player name when writing into that work buffer.
  Drawing and message callers retain their existing 50-byte label budget,
  grammar and UTF-8 text. Save records and host turn results are unchanged.

- `WriteRtPlr`, `WriteRtShDef` and `WriteBattlePlan` now bound saved-name
  staging and reject unterminated or invalid UTF-8 names before publishing a
  record. Ship-design encoding takes an actual byte span and returns its byte
  count; insufficient capacity leaves the destination unchanged. The old
  unchecked storage/cursor arguments are removed. Valid record bytes,
  compression budgets and host results are unchanged.

- Display and fixed-label copies in `SetMsgTitle`, `ReadIniSettings`, report
  fields and drawing/name helpers now use their actual array or tail capacity.
  Oversized text receives a terminated complete UTF-8 prefix. Fitting text,
  fixed field widths, file records and host results are unchanged.

- `ScoreXDlg` keeps each history-menu heading within its 40-byte row.
  Previously the catalog append could use the rest of the shared work buffer
  and overwrite the next heading. Long labels now retain a complete UTF-8
  prefix; fitting labels, file records and host results are unchanged.

- `PszCalcEnvVar` now emits the temperature unit `ºC` as UTF-8. Previously
  it inserted the single byte `0xBA`, which was invalid application text and
  could lose its suffix during UTF-8 copying or drawing. The live planet-report
  golden now contains the same UTF-8 unit. Numeric values, save records and
  turn-generation results are unchanged.

- `TitleWndProc` now frees the writable title bitmap when its window is
  destroyed. Previously it passed the allocated copy to `FreeResource`, which
  left it allocated until runtime shutdown. Repeated destruction remains safe;
  rendering, file records and host results are unchanged.

- `FWriteTutorialMFile` treats tutorial resource bytes as borrowed module data.
  Previously its heap-unlock cleanup replaced the last error with an invalid
  handle error, and a failed output operation left the memory stream active.
  Cleanup now preserves the primary error and clears the borrowed input on
  failure. Tutorial bytes, file records and host results are unchanged.

- `CchGetString` now receives the destination capacity and returns a terminated
  UTF-8 prefix when a catalog entry is too long. Previously it copied until the
  source terminator regardless of the destination size. Report headings,
  toolbar rows and mutable text-drawing buffers now carry their capacities;
  fitting catalog text, file records and host results are unchanged.

- `CchSprintf` and the SDL `wsprintfA` now receive each destination's actual
  capacity. Previously both allowed 1,024 output bytes even for smaller stack
  buffers or slices. Short destinations now receive a terminated, complete
  UTF-8 prefix, and empty destinations are left untouched. Output that fits,
  file records and host results are unchanged.

- `ClickToolbar` honors unhandled dropdowns and completes their ordinary button
  action on mouse release. Previously `TBDDRET_NODEFAULT` suppressed the action,
  while `TBDDRET_TREATPRESSED` sent it on mouse down. `TbWndProc` now returns
  `TBDDRET_DEFAULT` for menus it handles, preserving the game's filter/menu
  behavior. Game files and host results are unchanged.

- `CheckDlgButton` now returns failure when the requested child control is
  missing or the dialog handle is invalid. Previously the SDL wrapper reported
  success even when no button received `BM_SETCHECK`. Existing button updates,
  game files and host results are unchanged.

- `DispatchMessageA` now matches dequeued timer captures by message time.
  The C08 pending list previously kept captures newest first, so rearming one
  thread timer under another owner before dispatch could run its older message
  against the newer owner. The callback-context test covers both dispatch orders.

- `WinMain` and the command-line host close their application session on every
  exit. `FreeStuff` stops native callbacks, timers and windows before releasing
  game streams/heaps, then clears borrowed UI state and private caches. Repeated
  close is safe; reentrant close from a window procedure keeps its active frame
  alive. A new initialization after close restores the original defaults. This
  ownership change preserves game files and all native host results.

- Library folder callbacks capture logical window IDs and transfer their UTF-8
  paths through owned messages. Previously a late result could retain its path
  after a window closed, or target a recycled HWND after runtime restart.
  Nested dialogs borrow the path until dispatch returns; cancellation and failed
  callbacks release it. Game files and host results are unchanged.

- `StarsCompatPostMessageAsync` owns pending worker-post records through delivery
  or shutdown. Previously records left in SDL's event queue could be abandoned.
  Owned one-shot payloads now also release on target destruction, allocation
  failure, callback failure, cancellation and runtime restart. MSG layout and
  successful numeric-post behavior are unchanged.

- `StarsCapturePendingError` preserves a primary failure already being handled
  while UI cleanup runs. Previously a cleanup callback inside a catch handler
  could leave its secondary error pending for the next operation. A scoped
  primary-error guard suppresses that secondary capture and retains any first
  already-pending error. Host results and regression checkpoints are unchanged.

- `DibFromBitmap` releases its temporary global-memory block when pixel
  conversion fails. Previously it discarded the handle and retained the block
  in the wrapper registry. Scoped cleanup also restores the selected palette
  and device context during unwinding. A resource-count fixture detects the
  old retained handle; host results and regression checkpoints stay unchanged.

- `DibFromBitmap` queries the native `BITMAP` size instead of the original
  14-byte Win16 size, which left dimensions uninitialized when the native query
  rejected it. A 2-by-2 bitmap now converts with its actual dimensions and size.
  This UI repair changes no host results or regression checkpoints.

- `TransferStuff` restores the previous transfer frame and dialog mode on every
  return or exception. A failed lookup previously left `pxfer` pointing at a
  returned stack frame and left its dialog mode installed. Nested transfers now
  restore the outer frame. This UI cleanup does not change host results or files.

- `MoveThings` initializes its retargeting message ID before processing things.
  Previously a trader could compare an uninitialized ID when it kept its course;
  the THING view migration exposed an optimized-build movement difference.
  The initialization retains the existing native regression results.

- `GetPrivateProfileStringA` and `WritePrivateProfileStringA` release their
  registry lock and partial profile storage when a C++ I/O operation throws.
  Fault injection previously deadlocked a retry. Failed profile saves now also
  close/remove their temporary file during unwinding; publication stays checked
  and the existing destination remains unchanged.

- `OpenCombo` stops on dropdown notification failure and closes a partial popup
  when owner drawing fails. Previously failed initialization could leave the
  combo dropped with capture held. Rollback restores capture and selection;
  reentrant callbacks that replace the popup retain their replacement.

- `MessageBoxA` stops modal setup when an owner-disable callback fails. It
  previously continued creating a prompt and queued its alert sound with the
  error pending. Owners restore before the first error reaches its caller.

- `FFileDialog` stops before launching a chooser if disabling its owner fails.
  Previously it still called the native adapter. Restoration preserves owner,
  focus, native-dialog count, filename bytes and the original callback error.

- `DialogBoxParamA` stops before dialog initialization if disabling its owner
  fails. Previously the dialog still received initialization callbacks despite
  the pending exception. Owner restoration completes before error delivery.

- `FWatchLiveResize` stops painting/presentation after a failed layout or paint
  callback. Previously it continued drawing after layout failure. Presentation
  counters and refresh/resize flags now restore during failure or window
  destruction, and renderer exceptions are contained before returning to SDL.

- `HwndCreateDialog` destroys a modeless dialog when its creation callbacks fail.
  Previously it returned a live window while the checked C++ caller received an
  exception and could not take ownership. Initialization stops at the first
  pending failure; successful creation and modal return values are unchanged.

- `TrackMenu` now preserves the selected popup command ID when a caller requests
  `TPM_RETURNCMD`. Previously every successful selection returned 1.

- `TrackMenu` suppresses command delivery and selected-ID returns when popup
  teardown fails. Previously a failing `WM_UNINITMENUPOPUP` callback still queued
  `WM_COMMAND` after selection. Capture and popup cleanup finish before failure
  delivery; normal menu selection is unchanged.

- `FFileDialog` restores its owner, focus and native-dialog counter and frees
  chooser buffers when a C++ adapter throws. Manual cleanup previously left the
  owner disabled with a native dialog still counted after unwinding. Callback
  failures during cleanup preserve the primary error.

- `StarsCapturePendingError` keeps a C++ exception already unwinding as the
  primary failure. A callback failing during cleanup previously left a secondary
  error pending after the primary had been caught. Standalone cleanup failures
  and the first already-pending error remain deliverable.

- `_lread` and the other wrapper registry operations release their locks during
  C++ exception unwinding. Manual release could leave the file registry locked
  and deadlock a retry. Fault injection reproduces the old hang; the scoped-lock
  implementation retries successfully. File bytes and gameplay are unchanged.

- The SDL platform environment helper preserves UTF-8 Windows lookup without a
  `getenv` macro. That macro rewrote C++ standard-library declarations and
  broke Windows builds after ownership headers included `<cstdlib>`.
  Workflow harnesses that inherited the macro now call the helper explicitly,
  retaining Unicode paths and names when the Windows CRT code page differs.

- `LpNewFontRaster` and fallback glyph matching use their owned Fontconfig
  configuration for default substitution on Fontconfig 2.17 and newer. The older
  default entry point initialized a second configuration outside the wrapper's
  ownership; native macOS `leaks` found three leaked allocations (416 bytes).
  Font contracts pass and game behavior/regression baselines are unchanged.

- The C++ compilation audit explicitly reads UTF-8 sources and compiler manifests,
  fixing a decoding failure on Windows systems using the default CP1252 locale.
  Game behavior and regression baselines are unchanged.

- Windows SDK reference tests can be enabled alongside the ordinary tests.
  CMake registers their shared enum-ABI and file-service contract targets once;
  previously the combined configuration failed with duplicate-target errors.

- SDL modal message pumps now unwind when a thread timer or another unowned
  callback fails, completing dialog and owner cleanup before delivering the
  pending C++ exception. Previously they continued dispatching commands until
  the dialog was closed. Turn generation and regression baselines are unchanged.

- Stored constants now use C++ enums with explicit underlying types matching
  the original widths and signedness. C11 callers and generated tables retain
  compatible integer typedefs. Integer/record-field conversions and enum
  arithmetic are explicit; a cross-language ABI test checks all 145 stored
  types. Constant values, file format 2.85 and regression baselines are unchanged.

- Application-owned files now use a shared C++17 stream/filesystem service for
  game records, host settings, library metadata/import/export, profiles, help,
  inspection and PDF output. Opaque streams and owned legacy tokens keep native
  handles private. Exclusive creation, private temporary-file modes, sharing,
  live-file identity, truncation and durable publication retain narrow native
  adapters. UTF-8 paths, binary record sizes, turn results and baselines stay
  unchanged.

- Recoverable memory and file failures now use typed C++ exceptions instead of
  `setjmp`/`longjmp`. Scoped guards restore recovery state and flags and release
  owned handles. Window, dialog, timer and inspector callback failures are
  contained inside C++ thunks; the C runtime completes its dispatch/modal cleanup
  before the game receives the error. Existing operation-specific recovery and
  format 2.85 remain intact. Turn results and regression baselines are unchanged.

- The game, desktop UI and command-line host now compile as GNU C++17 while
  retaining their source filenames, C ABI, integer storage widths and binary
  record formats. The SDL wrapper and generated tables remain C11. This first
  migration step retains existing error recovery and file handling; game
  behavior and native regression baselines are unchanged.

- ZIP game imports now validate each entry name as UTF-8 and require the ZIP
  UTF-8 filename flag for non-ASCII names. Unsupported names receive a specific
  error instead of the generic invalid-archive message. Existing ASCII ZIPs
  remain supported. Game behavior, file layouts and regression baselines are
  unchanged.

- `BrowserDlg` now resets the Technology Browser to an available item in the
  selected category when Show Only Available Technology excludes the current
  item. Already available selections stay in place. Turn generation, file
  layouts and native regression baselines are unchanged.

- The Continue button keeps the short "Continue Game" label. Its remembered
  game, player and year appear on a separate line below the player selector,
  avoiding clipped button text. Continue behavior and baselines are unchanged.

- The Games view now lists each managed game once and uses a separate Player
  dropdown for its available turns, including each player's year. Selecting a
  game defaults to its remembered player when available; refreshing preserves
  the current game/player choice. Continue asks for an explicit dropdown choice
  if the remembered turn is missing. Host Games keeps its separate view. File
  layouts, turn generation and native regression baselines are unchanged.

- The in-game File menu now labels its existing Close action "Return to Main
  Screen", making the route back to Games, Host Games and Race Designs explicit.
  It keeps the existing save/discard/cancel flow and macOS Command+W shortcut.
  Game behavior and regression baselines are unchanged.

- `FGetNewGameName` now derives a new game's library entry from its game title,
  without a separate naming dialog. Filename-invalid characters are adjusted
  without changing the stored title. A duplicate offers Add Revision (for
  example, "Orion (Revision 2)") or Back to Wizard to rename the game; existing
  copies are kept. UTF-8 names and full game/backup path limits remain bounded.
  Turn generation, file layouts and regression baselines are unchanged.

- `FWatchLiveResize` now restores the retained race-wizard frame when macOS
  exposes the window while the next page is still initializing. Previously
  logical visibility suppressed that redraw, allowing the native background
  to flash despite retaining the window and texture. `CreateWindowExA` registers
  the replacement page before updating its native caption and avoids redundant
  native setup during the handoff. Game behavior and regression baselines are
  unchanged.

- `CreateWindowExA` now preserves the race wizard's completed frame and native
  owner attachment across Back/Next transitions. Previously the reused window
  discarded its drawing resources and reattached to its owner for every page,
  allowing a visible flash. All six pages keep the same window and replace its
  contents after painting completes. Game behavior and regression baselines
  are unchanged.

- `CompatEditProc` now shows the standard I-beam mouse cursor over text fields.
  Previously they retained the surrounding window's cursor.
  `FCompatControlClass` gives the other standard controls and dialog backgrounds
  an arrow cursor so they reset the pointer after leaving a text field, instead
  of retaining its I-beam. Game behavior and native regression baselines are
  unchanged.

- New Game now opens the three-page setup directly, titled "New Game". The
  retired basic setup is removed, and Start Tutorial is available on the starting
  screen. Player selection offers predefined races, saved Race Library designs
  and computer players, with no race-file picker. New/Edit Race still saves
  through the library. Full UTF-8 filenames remain attached to roster selections,
  including when replacing a design in a full roster. Turn generation, file
  layouts and native regression baselines are unchanged.

- Library management prompts are now silent, including delete confirmations,
  errors and prompts from owned dialogs and wizards. `InitLibraryGames` disables
  message-box sounds for the library window's ownership tree; unrelated game
  alerts retain their sounds. Game behavior and regression baselines are unchanged.

- The race-save confirmation now displays ordinary quotation marks around the
  design name. Its text-table entry previously used C-style escapes, which this
  literal text format displayed as extra backslashes. Game behavior and native
  regression baselines are unchanged.

- The race creation wizard now uses a wider, taller layout on all six pages,
  with wider name fields and trait columns, taller radio controls, more space
  between habitat/economy rows and a lower navigation row. Previously its compact
  layout crowded labels and inputs. The name fields also clear the advantage
  points panel. Name limits, game behavior and native regression baselines are
  unchanged.

- The macOS application icon now scales the approved artwork to 87.5% within its
  transparent canvas. Previously it filled nearly the entire icon and hid the
  application switcher's selection highlight. SDL's runtime icon and the app
  bundle's ICNS use the same inset. Game behavior and regression baselines are
  unchanged.

- macOS now uses Command letter shortcuts for New, Open, Save, Find, Close and
  Quit, with matching menu hints. `InitInstance` assigns Command+Shift+S to Save
  and Submit and Command+R to library Continue, avoiding Select All/Copy conflicts.
  Text fields accept Command+A/C/X/V/Z. Command does not set Control's input
  state or trigger the debug function-key shortcuts. Queued-input checks use the
  actual application tables and verify menu hints and editing behavior. Close
  retains its save prompt; Quit uses the existing exit handler.
  Game behavior, file layouts and native regression baselines are unchanged.

- `CompatEditProc` now accepts Option+Left/Right for word navigation on macOS,
  with Shift extending the selection. These keys previously arrived as Alt menu
  messages and did not move the caret. `CompatRouteEvent` routes Option editing
  keys without activating menus. Control word navigation on Windows and Linux
  uses the same existing word boundaries. Queued-input checks cover both modifier
  keys, selections and UTF-8 words. Game behavior and native regression baselines
  are unchanged.

- `CompatEditProc` now collapses a text selection to its left edge on Left and
  right edge on Right. Previously it moved one character from the active end,
  making the result depend on selection direction. Checks cover both selection
  directions, Shift extension, UTF-8 and multiline CRLF boundaries. Game behavior
  and native regression baselines are unchanged.

- `PaintControl` now bounds the vertical padding of checkbox and radio focus
  frames by the control height. Previously the top and bottom edges could be
  clipped on short controls such as the PRT page. Checks cover all ten PRT
  radios, compact control borders and unchanged label pixels. Game behavior and
  native regression baselines are unchanged.

- On macOS, `CompatEditProc` now treats Command+Left/Right as Home/End in text
  fields, with Shift extending the selection. Multiline fields use the current
  visual line's boundaries. Both Command keys retain their queued modifier state;
  ordinary arrows and Control word navigation are unchanged. Game behavior and
  native regression baselines are unchanged.

- `PaintControl` now places checkbox and radio-button focus frames outside the
  measured label instead of insetting its drawing area and overwriting letters.
  Rendering checks cover mnemonics, UTF-8, wrapped and clipped labels, and
  right-aligned check marks. Game behavior and native regression baselines are
  unchanged.

- `stars-help-guide` now registers its generated asset tree for cleanup.
  Previously Ninja's built-in `help` target collided with the nonempty help
  directory and made Clean fail. Build/clean/rebuild checks cover stale assets
  and repeated cleans. Game behavior and native regression baselines are unchanged.

- `FScannerReady` no longer tests fixed-array addresses for null, and `rgzpqTut`
  initializes its production-queue bitfields without overlapping union members.
  This removes compiler warnings while retaining the compiled tutorial table
  bytes, game behavior and native regression baselines.

- UI-only `TILE` records now align their callback pointers and array strides
  natively. Previously their byte packing caused macOS linker warnings and
  required disabling chained fixups. That workaround is removed; saved record
  layouts, game behavior and native regression baselines are unchanged.

- `FBeginLibraryRace` and New Game race customization now open the wizard
  directly and save under its race name instead of asking for a filename first.
  `FSaveCurrentLibraryRace` reuses unchanged designs and offers Update Existing,
  Save New Version or Cancel for changed designs. New versions preserve earlier
  entries; cancelling or failing a save preserves existing files. Names remain
  UTF-8 and are adjusted only for portable filenames. Simulation results and all
  native regression baseline scenarios are unchanged.

- `LibraryNameDlg` now centers the filename/name prompt over its visible owner,
  within the desktop work area, instead of opening at the template's top-left
  origin. This includes New Race and other library naming actions. Tests move
  the library before opening New Race to check owner-relative placement.
  Simulation results and all native regression baselines are unchanged.

- `DestroyNativeWindow` now detaches ordinary native owned windows before
  destroying them. On macOS, cancelling the library race filename dialog could
  expose the hidden, empty gameplay frame despite its HWND remaining hidden.
  Native cancellation checks cover both the filename dialog and race wizard.
  Simulation results and all native regression baselines are unchanged.

- `TitleWndProc` now opens the library directly without the automatic recent-file
  import offer. Import remains an explicit library action or the result of opening
  an external file. Startup tests require a single visible library window, retain
  recent-file settings and leave source files untouched. Simulation results and
  native regression baselines are unchanged.

- Managed-library labels, prompts, errors and file-filter text now come from
  `text/strings.txt` instead of literals in `libraryui.c`. Wording, existing
  text IDs, file formats and native regression baselines remain unchanged.

- `FindImportUniverse` now accepts uppercase and mixed-case `.XY` extensions
  during folder and ZIP imports. Previously these complete game families were
  rejected even though selecting their player turn file worked. Source files,
  simulation results and all native regression baseline scenarios are unchanged.

- `CopyBackupDirectory` now preserves `backup` and `backup0`–`backup98` as well
  as `backup.NNN` during folder and ZIP imports and exports. Previously transfers
  silently omitted the engine's default and short-numbered backup folders.
  Simulation results and all native regression baseline scenarios are unchanged.

- `FCanLeaveCurrentGame` now retains the active player, pending edits and prior
  submission state when saving orders or history fails. Previously Return to
  Library unloaded the game after a failed Save or Save & Submit. Simulation
  results and all native regression baseline scenarios remain unchanged.

- Game import reads external folders through a private snapshot, including folders with read-only permissions. Backup imports respect the enclosing game lock, and failed imports clean up staged files even when their paths exceed the importer’s limit.

- `FImportSubsequentTurn` now installs a player’s first standalone turn using
  the matching managed universe, including host-only games. Previously it
  required an existing turn for that player. It validates the player slot,
  stages publication and retains companion orders/history. No simulation results
  or native regression baseline scenarios change.

- `FImportLibraryRace` now saves converted legacy designs as format 2.85,
  including their UTF-8 names and accepted replacement password. Previously it
  copied the original bytes and discarded those conversions. Imported originals,
  simulation results and native regression baselines are unchanged.

- `FLoadLibraryRace` and the race import, duplicate and export callers now
  reject negative `FWasRaceFile` results. Cancelling a password prompt previously
  continued with the prior design and could bind it to another race’s save path.
  Simulation results and native regression baselines are unchanged.

- `FDeleteLibraryGame` now suppresses Continue across restarts after deleting
  its remembered game until another game is explicitly opened. This reconciles
  deletion with metadata-based session selection; simulation and file formats
  are unchanged.

- `FExportLibraryGame` routes a native ZIP destination through the selected-game
  save prompt, preserving the current orders before creating the archive just
  as folder export does. Simulation and save formats are unchanged.

- Desktop Import Game now accepts ZIP archives, validates and safely stages
  their contents through the managed-game importer, and Export Game offers a
  ZIP destination containing the full game family and numbered backups.
  Import and export leave the managed source intact.
- `FDeleteLibraryGame` confirms deletion by library name, names the player
  files, host state, history and backups it removes, and reminds users to
  export first. It removes the selected managed folder only and clears its
  recent-file entries without replacing a deleted Continue target with another
  player or game.

- `InitLibraryGames` now keeps Import Game clear of Rename and Duplicate.
  Its previous position covered both buttons and intercepted their clicks.

- `FImportLibraryOrders` now rejects player slots absent from the selected
  hosted game; previously a consistently numbered file for any slot up to 16
  could be installed even though host generation would ignore it.

- `FSelectedLibraryGameName` now resolves Export Game, Duplicate and Rename
  from the visible library view instead of the hidden Games selection. Host-only
  libraries enable these actions, and both lists refresh after duplicate/rename.

- `ShipCommandProc` now opens the fleet rename dialog without copying the shared
  fleet-name buffer onto itself. This preserves existing rename behavior and
  avoids a checked-CRT trap on macOS.

- The desktop library now has a separate Host Games view for managed games
  containing both the universe and host files, including host-only imports.
  Import Orders validates the incoming player's game, turn and generation,
  ignores identical orders, and asks before replacing different saved orders.
  Host generation continues through the existing turn engine and managed file
  paths; simulation behavior, CLI behavior and disk record layouts are unchanged.
- `FImportSubsequentTurn` now offers Cancel, Replace, or Import as Separate Copy
  for changed same-year and older turns. Replace stages the managed game and
  backs up that player's previous turn, orders, and history before publication;
  Separate Copy duplicates the selected game and changes only the incoming
  player's turn. Orders and history remain available, later-turn updates keep
  their no-warning path, and game formats and simulation results are unchanged.
- `FReplaceConflictingLibraryTurn` clears the failure status when restoring the
  previous game succeeds on retry. A failed conflicting import then correctly
  reports that the managed game and orders were preserved, rather than directing
  recovery from a folder that has already been restored. Simulation results and
  save formats are unchanged.
- Dialog-resource and combo contract tests now include the conflicting-turn
  dialog instead of rejecting the expanded resource inventory.
- The expanded Linux game-creation/import workflow uses the same 200-second
  test budget as macOS and Windows, avoiding its previous 100-second cutoff.
- `FExportLibraryOrders` and `RememberLibraryGame` recognize Windows picker
  paths with forward slashes when the library root uses backslashes. Orders
  retain their exchange filename, and library history and dirty-game export
  use the same membership check. Simulation and save formats are unchanged.

- `FInitLibrary` and `FInitRaceLibrary` read environment paths through SDL's
  UTF-8 API on Windows. Libraries under accented or non-Latin settings and
  override paths can now import races and export orders. Simulation results,
  save formats and native regression baselines are unchanged.

- The PDF map test now starts from a managed game, avoiding a wait at the
  external-game Import dialog. Its full planet-position and PDF checks also
  run on macOS. Product behavior and simulation baselines are unchanged.

- The designer save/reload test now uses a managed game and changes its live
  research choice before reopening saved orders, so a failed reload cannot
  pass unnoticed. The workflow also runs on macOS. Product behavior and
  simulation baselines are unchanged.

- The portable file-workflow test handles both Windows path separators and
  opens its Unicode fixtures through the native UTF-8 file boundary, avoiding
  invalid chooser offsets and fixture I/O failures. Product behavior and
  simulation baselines are unchanged.

- Windows managed game and race paths now accept picker-style forward slashes
  and native backslashes consistently. Startup reopens an existing managed
  game instead of importing another copy, and managed race selection retains
  its correct filename. Simulation and save formats are unchanged.

- Recent-file migration now reports a missing selected player file by path
  instead of silently importing its valid siblings. Other recent entries
  continue to import, including relative filenames. Sources, simulation
  results and file formats are unchanged.

- The real file-workflow test keeps its timer active while accepting the race
  import dialog, avoiding a deadlock. The same workflow now runs with portable
  chooser substitutions on macOS, Windows and Linux in addition to the Linux
  portal test. Product behavior and simulation baselines are unchanged.

- Desktop Open and recent-file actions now distinguish races from games by
  file contents. Race selections import into Race Designs and open the copied
  design for editing; cancelling customization retains the import and leaves
  the source unchanged. Simulation and file formats are unchanged.

- Desktop startup now imports its supplied external game path without asking
  the user to select it again. Managed game paths reopen their existing copy.
  Command-line host behavior, simulation results and file formats are unchanged.

- New Game race edits now save to the selected design, retaining full library
  filenames per roster entry. Importing another race no longer redirects an
  earlier design's edits, and customizing a predefined race creates a separate
  managed design. Game simulation and file formats are unchanged.

- Existing recent game files now receive a one-time import offer. Accepting
  copies valid games into the managed library and explains invalid entries;
  declining is remembered. Desktop Open Game, recent external games, and
  external race selection now use managed import workflows. Imported sources
  remain unchanged, and command-line host paths are unchanged.
- `FInspectImportFile` accepts the empty end records written by the game's
  orders and history writers. Complete game exports containing saved orders
  can now be reimported; trailing bytes are still rejected. File formats,
  host results and native regression baselines are unchanged.

- `FExportSelectedLibraryGame` asks for a destination before resolving dirty
  orders. Canceling the folder chooser no longer saves the loaded game, and
  choosing Don't Save is requested only once per export. Host results and
  native regression baselines are unchanged.

- `FExportLibraryGame` rejects destinations whose full game or backup paths
  exceed the loader's capacity, instead of silently truncating filenames and
  reporting an incomplete export as successful. Host results and native
  regression baselines are unchanged.

- The desktop Games library can export a complete game family to a folder named
  for its library entry. Exports include all player files, host state, and
  backups, retain the managed original, and leave existing destinations intact.
  Game behavior and disk record layouts are unchanged.

- `FCopyLibraryGameEntry` now rejects collisions between renamed binary family
  members and unchanged sidecars, including case-only collisions and entries
  inside backups. Staging previously overwrote either file and rename then
  removed the originals. Failed duplicate and rename actions preserve both
  source files and do not publish a partial game. Simulation baselines are
  unchanged.

- Managed-game duplication and rename reject linked files, linked folders and
  Windows reparse points. `RemoveLibraryGameEntry` previously followed directory
  links while removing the old renamed tree and could delete external files.
  Cleanup now removes a link itself without traversing its target. Original
  games and external targets remain intact when staging is rejected.
  Simulation behavior and regression baselines are unchanged.

- The Games library offers Duplicate and Rename actions. Copies have independent
  files and session metadata; rename changes the managed folder and matching
  binary file family, including backups. Both preserve the stored game title,
  embedded identity and exchange basename, and failed publication restores the
  original game. Simulation behavior and disk record layouts are unchanged.

- Reopening a duplicated or renamed managed game now retains its original
  exchange basename. `RememberLibraryGame` previously looked for metadata one
  folder too deep and replaced that basename with the current library name.
  Simulation behavior and regression baselines are unchanged.

- Double-clicking a game in the library now opens the selected player turn.
  The title-window command handler previously fell through into Duplicate and
  opened a copy-name dialog. Simulation behavior and baselines are unchanged.

- Managed-game duplication and rename now preserve the complete directory tree.
  The copier previously skipped the default `backup` and numbered `backupN`
  folders; rename then deleted those omitted backups with the original tree.
  Sidecar folders and all supported backup names now survive both actions.
  Simulation behavior and regression baselines are unchanged.

- `FExportLibraryOrders` now confirms replacement of the final numbered orders
  filename after correcting its extension. Previously, choosing a different
  extension could silently overwrite an existing `.xN` file. Declining leaves
  that file and pending managed work untouched. Native baselines are unchanged.

- `FExportLibraryOrders` no longer formats a selected destination or fallback
  library name over the same buffer, fixing Linux exports that silently failed
  after choosing a filename. Game simulation and native baselines are unchanged.

- The desktop can export the active player's saved orders as an ordinary `.xN`
  file. Export saves current orders first, suggests the remembered exchange
  basename, keeps the active player's extension when the destination name is
  changed, retains the managed game, and preserves submission status. Failed
  saves and exports leave the previous managed orders file intact. Game
  simulation and disk record layouts are unchanged.

- Existing managed games now accept a valid later standalone player turn,
  including skipped years. The importer matches by game identity, asks which
  managed copy to update when several match, treats identical turns as no-ops,
  and retires only that player's old orders after the staged turn is installed.
  History, backups, other players and imported source files are preserved.
  Game simulation and disk record layouts are unchanged.
- Continue now identifies and resumes the most recently played managed game
  and its remembered player. If that turn is unavailable, it selects the same
  game's player list so the user can choose another available turn. Returning
  to the title screen keeps the existing Save / Don't Save / Save & Submit
  choices; canceling the prompt leaves the active player loaded. Game-file
  formats and simulation behavior are unchanged.

- Race designs can now be duplicated to the next free `.rN` filename, exported
  as ordinary race files, and deleted after a confirmation naming the selected
  design. Export validates the copied file and retains its existing checksum
  and password data; failed exports preserve any existing destination, and
  cancelling deletion leaves the managed design in place.
  Game behavior and record layouts are unchanged.

- The desktop title screen now manages race designs in a separate Race Designs
  folder. New and Edit use the race wizard and save directly to the selected
  design; Import opens the copied design in the wizard, and cancelling keeps
  the imported file. Imports preserve the original bytes and receive a unique
  `.rN` filename. Cancelled edits restore the loaded race, and saves retain
  the existing checksum and password behavior. Game behavior and record
  layouts are unchanged.

- Managed race saves and imports now publish from private staging directories,
  preserving existing designs with names that resemble the former staging
  suffix.

- Managed race filenames now reject Windows reserved device stems, including
  `CON`, `COM1` through `COM9`, `LPT1` through `LPT9`, and `CLOCK$`.

- Race Designs now lists only nonempty race files, not matching directory names.

- macOS UTF-8 and profile compatibility tests now link the C++ filesystem bridge
  that provides their C-callable path helpers.

- The desktop Games library can import a game family from a selected file or
  folder. It validates format, record framing, game identity and player slots
  before copying the universe, available turns, companions and backups into a
  uniquely named managed folder. Imported source files stay untouched, and
  player rows show their own turn years. Simulation behavior and disk record
  layouts are unchanged.

- Game library actions now resolve the selected row through its stored library
  name instead of removing display-status text, preserving valid names that
  contain those status phrases.

- `TestUtf8Profile` was compiled but never called on Windows SDL, failing its
  warning-as-error build and omitting Unicode profile coverage. The call now
  uses the same platform guard as the definition; the fixture uses a portable
  temporary directory and a Unicode filename instead of a hard-coded `/tmp`
  path. Game behavior, save layouts and baselines are unchanged.

- `TestPicker` used native Win32 filesystem APIs through SDL wrapper headers,
  preventing Windows SDL test builds. A small C++17 filesystem bridge with a C
  ABI now supplies strict UTF-8 fixture paths and portable directory operations.
  Picker coverage includes Unicode directories, and hierarchy capture avoids
  the Windows CRT's narrow temporary-file path. Game behavior, save layouts and
  baselines are unchanged.

- `FOpenFile` checked for format 2.85 before classifying unsupported versions,
  making its older/newer version messages unreachable. It now reports valid
  older and newer BOF versions accurately and treats malformed BOF records as
  corrupt, preserving that diagnostic across read-error recovery. Reader tests
  cover older, newer, malformed and current-format host files; save layouts
  and simulation results are unchanged.
- `FWasRaceFile` now imports protected legacy races only after validating the
  original records and checksum, confirming any shortened names and accepting
  a replacement UTF-8 password. The old password is not authenticated, and
  its hash is replaced before the race can be saved or used directly in New
  Game creation. Cancellation stops both paths; race writes remain format
  2.85. Race/player state, native regression baselines and turn generation
  contain no copied legacy hash and are otherwise unchanged.
- `FWasRaceFile` now imports unprotected race designs from formats 2.49–2.84.
  A bounded legacy parser verifies record framing and the original CP1252
  checksum before converting names; pre-2.55 singular-only records gain a
  plural form. Names that exceed 31 UTF-8 bytes are shortened only after the
  player confirms the proposed complete-code-point names. Protected legacy
  races follow the replacement-password workflow in the next entry; legacy
  game, turn, history and orders files remain rejected. Imports leave their
  source files unchanged, and saves use 2.85. Gameplay attributes, native
  baselines and host results are unchanged.
- `NewPasswordDlg` let the edit control silently keep a shortened prefix when
  password input exceeded 15 UTF-8 bytes. Password fields now reject the whole
  oversized edit or paste and ask the user to enter the password again; other
  text fields retain truncation. The rejection remains until the field changes,
  so no-op Backspace or Delete cannot clear it. Exact-limit Unicode passwords
  remain valid. Native baselines and turn generation are unchanged.
- `WriteBattlePlan` used a 36-byte buffer for raw names whose length marker,
  31-byte text and terminator require a 37-byte record. Its temporary buffer
  now covers that existing record size. Disk fields, native baselines and
  host results are unchanged.
- `FFinishPlrMsgEntry` passed a negative raw-message length to `memcmp`,
  reading past unchanged uncompressed UTF-8 messages and marking them changed.
  It now compares the stored byte count. Native baselines and host results
  are unchanged.
- `FWriteScanString` still interpreted scanner snapshot names as CP1252,
  double-encoding UTF-8 in exported JSON. It now validates and preserves UTF-8
  bytes while escaping JSON quotes and controls. Unterminated snapshot names
  are rejected. Native baselines and turn generation are unchanged.
- `GenNewGameFromFile` checked the 16-bit truncated file size, allowing a
  large definition to wrap into a small readable prefix. It now checks the
  actual native file size before allocation. Native baselines and valid
  definitions are unchanged.
- `PszFormatString` copied expanded names and paths past its 256-byte buffer.
  Its expansions are now bounded, and message/printf truncation preserves
  complete UTF-8 code points. Normal messages, native regression baselines
  and turn generation are unchanged.
- `UnpackBattlePlan` could leave an existing plan partially changed on a
  rejected name. It now validates into temporary text and reports failure;
  `FRunLogRecord` increments the plan count only after success. Native
  regression baselines and valid host results are unchanged.
- Wrapper list/menu/class setters and `OpenFile` could retain malformed UTF-8,
  and picker navigation could retain an unsupported resolved directory.
  These inputs and print destinations are now validated; picker extension
  abbreviations preserve complete code points. Native baselines are unchanged.
- `GenNewGameFromFile` validated only its title and copied its final output
  path without a capacity check. It now validates the whole UTF-8 definition,
  accepts an optional BOM and bounds the output path. Native regression
  baselines and results for valid definitions are unchanged.
- `ReadRtPlr`, `FReadShDef`, `FReadFleet` and `UnpackBattlePlan` could read
  names past their record boundary; `FRunLogRecord` treated failed compressed
  fleet names as raw bytes. Readers now require complete, bounded UTF-8 text,
  and `FDecompressUserString` rejects incomplete escapes. Player messages are
  validated before entering memory, and game/header/race-checksum records
  require their fixed sizes. Valid files, native baselines and host results
  are unchanged; malformed records are rejected or skipped as appropriate.
- Generated fleet names and clipped mineral/message titles could split UTF-8
  characters, causing strict drawing to reject whole labels. These cuts and
  bounded menu, class, file-title and font/printer label copies now preserve
  complete code points. Native regression baselines and gameplay are unchanged.
- `NewPasswordDlg` allowed 16-byte UTF-8 passwords, which the 15-byte login
  field and command line could not accept. Both change-password fields now
  use the login byte limit and preserve complete code points. Native regression
  baselines and turn generation are unchanged.
- Application text now uses UTF-8 on all platforms: generated catalogs/data,
  resources, controls, clipboard/composition, drawing, reports and passwords.
  `WriteBOF`, `FOpenFile`, `FWasRaceFile`, `FMarkFile` and `FLoadLogFile`
  write/require format 2.85 instead of accepting legacy encoded text. Record
  sizes stay fixed; text and password limits count UTF-8 bytes. Existing game,
  race and non-ASCII password compatibility is deliberately dropped. Settings
  start fresh in `StarsUtf8.ini` with a UTF-8 BOM. Unsupported native paths
  report conversion errors. The help build uses a UTF-8 bundle, and tutorial
  assets use 2.85 with their old battle event headers converted in place.
  **Serialized host results:** all nine native scenarios move from checkpoint
  0 solely because BOF version 2.84 becomes 2.85; no simulation fields change.
- `LibraryNameDlg`, `FChooseLibraryGameName` and `FFinishLibraryGame` passed
  two compressed strings from the same shared buffer to `MessageBox`, making
  the body and caption identical according to compiler argument order. Library
  alerts now preserve the error message separately from the Games caption,
  fixing GCC new-game workflow checks. Turn generation, file formats and
  regression baselines are unchanged.

- `FGetNewGameName` now asks for a portable, unique library name. Desktop games
  and all their generated companions live in per-user application data and can
  be reopened from the startup Games list after restarting. Failed or cancelled
  creation does not publish a library entry. Session metadata is stored outside
  game records; host paths, game titles, formats and simulation baselines are
  unchanged.

- Removed the suspended Rust/Bevy startup experiment and its optional build
  integration. `WinMain` uses the original SDL title-screen workflow for every
  desktop build. Turn generation, file formats and regression baselines are
  unchanged.

- New-game checks waited for the title after cancelling the save picker,
  although cancellation now returns to the live wizard page. The checks
  verify the chosen size remains and no file was created, then cancel the
  wizard and verify the title and original game state before retrying Finish.
  Production code and regression baselines are unchanged.

- Scanner-drag checks counted presentations before the completed tree paint
  pass, reporting zero frames under batched presentation. Each simulated
  drag tick now finishes that pass and still requires one frame per update.
  Production code and regression baselines are unchanged.

- `ShowTutor` reactivated the visible tutorial window on instruction updates,
  taking keyboard focus from the player's controls. It now shows the tutor
  only when hidden, preserving focus while instructions change. Turn
  generation, file formats and regression baselines are unchanged.

- `CloseCombo` allowed focus changes during selection callbacks to reenter
  cancellation, reverting the displayed row after the game accepted the new
  task. Closing now guards against re-entry, preserving the accepted selection.
  A regression test moves focus during `CBN_SELCHANGE`. Turn generation,
  file formats and regression baselines are unchanged.

- Child-window composition and positioning checks read the presented image
  before pending window-tree paints completed. Their inspection helpers now
  finish pending paints before asserting pixels, matching the batched
  presentation contract. Production code and regression baselines are unchanged.

- `ShowCompatWindow` repeatedly applied deferred maximization on SDL
  dummy displays, which cannot maximize native windows, leaving the frame
  hidden and breaking client/tutorial checks. Deferred maximize/minimize
  requests now show normally on that headless driver. Desktop behavior,
  turn generation, file formats and regression baselines are unchanged.

- Windows SDL unit and release CI let CMake select the runner Python without
  PyYAML instead of the installed MSYS2 interpreter. Debug and Release
  configuration now explicitly use UCRT64 Python and its PyYAML package.
  Game behavior, file formats and regression baselines are unchanged.

- Linux SDL CI omitted desktop backend development packages and stopped at
  SDL configuration with a missing XCURSOR dependency. Unit, regression and
  tutorial workflows now install the documented desktop backend dependencies.
  Game behavior, file formats and regression baselines are unchanged.

- `DialogBoxParamA` restored only logical focus when closing dialogs such as
  the ship designer, leaving their macOS owner without native keyboard focus.
  Modal dialogs, completed wizard sequences and active modeless owned windows
  now reactivate a visible, enabled owner and restore its previous control.
  Shutdown/quit, hidden or disabled owners, nonactivating cards and explicit
  close-handler focus choices are preserved. Game behavior and baselines are
  unchanged.

- Added `make mac-bundle` / the `macos-bundle` preset to package and sign an
  Apple-silicon app with its icon, offline guide and relocatable runtime
  libraries. Signing discovers an eligible keychain identity on each build,
  signs nested code with Hardened Runtime, verifies the result and preserves
  the previous app on failure. Ordinary platform builds, game behavior and
  file formats are unchanged; notarization remains separate work.

- Replaced GNU linker wrapping in active unit/desktop tests and the optional
  regression tracer with private C test adapters. macOS Debug now builds the
  unit suite; test directory cleanup supports the Windows CRT, and the heap
  reuse test accommodates native alignment and forces free-list coalescing.
  Production symbols, game behavior, disk formats and baselines are unchanged.

- Ordinary SDL windows now request focus when shown, including the modeless
  technology browser, reports and tutorial. Disabled/minimized windows, child
  controls and nonactivating detail cards remain excluded; `SWP_NOACTIVATE`
  is respected. Game logic, file formats and regression baselines are unchanged.

### Added

- The approved planet, spacecraft and sans-serif "2" artwork now identifies the
  SDL desktop on macOS, Windows and Linux. Windows embeds it as the executable
  icon, and Linux installs matching launcher artwork. The original small game
  icons and turn generation remain unchanged; the macOS bundle uses the same artwork.

- `GetCursorPos` in the SDL wrapper previously rejected the Windows video driver,
  preventing native desktop cursor queries. It now reads SDL's desktop-relative
  mouse state on Windows as on X11/Cocoa, retaining coordinate validation and
  unsupported-backend errors. Turn generation and regression baselines are unchanged.

- Added an opt-in Windows desktop check that opens actual system open/save
  pickers and automatically cancels them, verifying native ownership, message
  pumping and directory preservation. Final source-layout qualification records
  the successful builds/regressions and the Windows tutorial's page-42 drag stop.

- Archived the retired Wine/AutoHotkey tutorial and native new-game harness in
  `tests/reference/win32-tutorial`, retaining gestures and qualification evidence.
  Active test instructions use the SDL workflow runners; generated CLion build
  directories are ignored. Third-party origins, licenses and frozen checkpoints
  remain intact.

- Moved game, desktop, host and platform sources and headers into their own
  `src/` directories, preserving filenames and contents. Build paths, text ID
  usage scanning, precision experiments and the tutorial parser follow the new
  layout. Generated output stays under `dist/`; disk formats and baselines stay
  unchanged.

- Removed the retired native UI command-line, Unicode-dialog and label adapters.
  Desktop sources now directly use the SDL wrapper; Windows filesystem and
  argument services remain available to the host and SDL entry point. The SDL
  preprocessor output of the six affected UI files is unchanged.

- The desktop client now builds only through SDL3 and the Win32 wrapper on
  Windows, Linux and macOS. The native Win32 product target is retired; SDK
  contract tests are opt-in. Presets, CI, game tests, regression commands and
  Windows runtime packaging use the SDL client. Source locations are unchanged.
- Windows wrapper open/save dialogs now use native Unicode system pickers,
  preserving Stars wildcard filters and shared filename validation. Headless
  tests retain the constructed picker. Game rules, disk layouts and regression
  baselines are unchanged.

- `FJoinFile` in the Windows SDL file browser now normalizes backslash paths before splitting
  filenames and changes Unicode directories through the wide CRT. New Game
  qualification now opens the actual save picker, tests Cancel, then creates
  Basic/Advanced games with ASCII and Unicode filenames/directories. This
  corrects the Windows adapter; host results and the baseline do not change.

- Native Windows x64 SDL3 builds now use the same Win32 source wrapper as the
  Linux/macOS client. UCRT64 Debug/Release presets and a PowerShell packaging
  script produce a portable runtime without WSL or MSYS2 on the user's PC.
  Wrapper symbols are isolated from SDK imports; Windows paths/settings use
  UTF-8 at the boundary. Game rules, disk layouts and regression baselines
  remain unchanged. See `docs/WINDOWS-SDL3.md` for scope and qualification.

- The native SDL tutorial runner now drives Mini-Miner design and component
  drags, automatic terraforming templates, planet Value sorting, merge orders
  and further transport/production/research tasks through year 2418/page 50.
  Checkpoints verify exact designs, cargo, routes and queues through normal UI
  input. Coverage remains partial; the final year-2437 walkthrough is unfinished.

- `CommandHandler` now starts one Print Map document and checks page/document
  completion instead of restarting each page and ignoring failures. The SDL
  PDF backend opens only completed output in the platform viewer; viewer
  rejection retains the PDF and reports its UTF-8 path. Actual Letter/tiled/A4
  map tests verify all planet marks and unchanged game state.
- Offline help now exports one self-contained document with all 414 topics,
  original diagrams, fonts, navigation and popups. Context selection survives
  OpenFile portal export without relative assets or URL fragments. Real
  headless Firefox acceptance walks the entire guide without a content server.

- The SDL entry point now sets the `org.starsgame.Stars` application identity
  and product version before creating windows, matching its installed launcher
  instead of SDL's executable-name fallback. Entry/exit sanitizer tests pass.

- Private X11 install verification now tolerates windows destroyed during
  startup discovery while retaining fatal checks for other protocol errors
  and cleanup of its owned application/window-manager processes.

- Linux product packaging now provides the `sdl-package` CLion/CMake preset,
  relocatable runtime install rules and a local Flatpak bundle on Platform
  26.08. Installed help finds its assets relative to the executable; tracked
  source exports are reproducible, versioned and hashed for reliable caching.

- The planet/fleet pane now scrolls expanded sections at small window sizes,
  with proportional thumbs, live dragging and accumulated wheel input. Its
  existing controls keep their content coordinates and remain reachable.

- `MessageWndProc` now supports wheel navigation between messages, accumulating
  partial notches and preserving the current message when Ctrl/Shift is held or
  a message is being composed. Long message edit controls retain text scrolling.
- A pinned, private Mesa dependency patch fixes the runtime assembler's empty
  executable-heap leak on driver unload. A concurrent lifetime regression,
  SDL-only Wayland check and optional CMake test prefix qualify the fix without
  replacing system graphics libraries or suppressing sanitizer reports.
- Native Windows paths and file selection use UTF-16 APIs behind UTF-8 application
  boundaries. Open/save offsets remain byte offsets; Unicode paths work through
  core reads/writes, existence checks, backups and cleanup. Fallback file-picker
  fields now edit/draw UTF-8 with font fallback, preserving clipboard and filename
  bytes. Native captions and hierarchy inspection retain their encoding.
- `ParseCmdLine` converts native UTF-8 passwords to the existing CP1252 bytes and
  rejects malformed, unrepresentable or overlong input. Password fields use
  explicit conversion and SDL rejects unsupported password input/paste instead
  of substituting `?`. Existing file layouts and password hashes are preserved.
- `LSaltFromSz` explicitly performs the original 32-bit wrapping arithmetic,
  removing signed-overflow undefined behavior exposed by long accented passwords.
  Direct race loads retain complete UTF-8 cache boundaries and full UI suggestions;
  filename abbreviations no longer lowercase or cut inside UTF-8 bytes.

- Native Wayland windows leave desktop placement to the compositor instead of
  failing creation. Menus/tooltips retain parent-relative coordinates; pointer
  queries and captured input use surface coordinates. High-density windows keep
  logical control sizes while presenting at the display pixel density. Private
  Weston checks exercise software and explicit OpenGL presentation at 100%/200%.
- macOS SDL client presets enable the product and Cocoa picker without the
  Linux/GNU-linker test harness. macOS execution remains unqualified.

- The intro screen opens in a centered desktop window with a title bar, close
  and minimize buttons instead of covering the screen. Returning to the intro
  uses the same window layout; its artwork and version text use client coordinates.

- Linux SDL open/save calls use the desktop FileChooser portal through libdbus
  by default, preserving Stars filters and filename validation while returning
  native UTF-8 paths. Platform defines select an AppKit panel adapter on macOS;
  the existing Windows build keeps system common dialogs. Headless mode selects
  the deterministic compatibility browser.

- SDL open/save pickers resize their file list and fields, accept editable
  locations, keep Back history, navigate Up/Home, toggle hidden files and create
  folders through a cancellable name dialog. Existing filename contracts remain.

- The SDL compatibility layer adds standard scrollbars with page-aware thumbs,
  list horizontal scrolling and Ctrl-drag selection, multiline edit wrapping and
  formatting rectangles, caret/context menus and basic SDL IME preedit. Combo
  dropdown scroll styles retain the closed field's normal arrow and width.
  Scanner and report bars now supply visible page sizes for proportional thumbs,
  preserving their existing last scroll positions.

- A built-in scanner inspector exposes copied player-client map objects and JSON
  snapshots with stable game/turn/player/kind/ID keys, coordinates and filter
  state. Select/reveal uses the normal secondary scanner selection path without
  issuing orders. The hierarchy inspector opens it through a game UI callback.

- The SDL compatibility UI uses Windows 95 colors and two-level raised/sunken
  borders for menus, toolbars, buttons, fields, lists and scrollbars. Checkboxes
  draw ticks; split menu arrows retain independent press state. Linux desktop
  title bars and resize frames remain native.

- Stars uses a standard Win32 toolbar with split filter buttons, dropdown menus
  anchored to button rectangles, check groups and tooltips. The SDL compatibility
  layer implements the toolbar subset; Windows uses `comctl32`. Scanner commands,
  turn results and save layouts are unchanged.

- The native compatibility headers declare additional standard styles, messages,
  keys and GDI constants with shared MinGW value checks. The hierarchy inspector
  expands styles and control kinds into names while preserving numeric values.

- The SDL entry point accepts `--headless`; headless CTest presets run invisible
  UI workflows sequentially with dummy video/audio and software rendering.

- The SDL client has a built-in window/control hierarchy inspector, opened with
  Ctrl+Shift+F12, with stable logical IDs and JSON snapshots for in-process
  automation. Drawn scanner objects remain separate inspection work.
- SDL edit controls support clipboard operations, undo, line queries and multiline
  vertical navigation. Lists support extended ranges, drag/autoscroll and
  incremental search; child scrollbars repeat held arrow/page requests.

- The mouse wheel zooms the scanner at the cursor, one zoom level a notch;
  Ctrl+wheel (a touchpad pinch) zooms too. The tilt wheel and Shift+wheel
  scroll the scanner sideways.
- The mouse wheel scrolls the report tables by rows, as many a notch as the
  mouse settings say; the tilt wheel and Shift+wheel scroll a column a
  notch.
- Alt+click (Cmd+click on a Mac) with a fleet selected adds a waypoint at
  the fastest useful speed: the speed a fleet with a colonize task gets,
  the fastest up to warp 9 whose fuel fits, slowed to the lowest that
  arrives as soon. Alt held while dropping a dragged waypoint does the
  same. Players set colonize tasks on scouts to get this speed, at the cost
  of a warning every turn. Turn generation is unchanged.
- The selected fleet's path in the scanner has a tick where each year of
  travel ends: a fleet moves its warp squared in light years a year, each
  leg at its own warp, and stops at every waypoint.
- Dragging the scanner with the left button pans it. A press still selects
  what is under it, as a click does; the view moves once the mouse moves
  past the system's drag distance. Dragging a waypoint, Shift and Ctrl
  clicks and the measuring tape (Shift+right-drag) are unchanged.
- The wheel goes to the window under the cursor rather than the window with
  the focus, so the panes and lists scroll where the player points, as with
  Windows 10's "scroll inactive windows" setting. A drop-down list the player
  only points at ignores the wheel, so it can't change an order by accident.

### Changed

- **Host results:** all 178 extended floating intermediates now use binary64
  `double`, with fast-math and contraction disabled. Cybertron AI scenarios
  `oneai5` and `smallai6` change from turn 1; the native baseline moves with
  this change. Save layouts and field widths remain unchanged. Habitability
  can change by one before wizard pricing, while the 140,665 tested races
  retain their point balance. See [DOUBLE-PRECISION.md](docs/DOUBLE-PRECISION.md)
  for coverage, other possible rounding effects and platform limits.

- Race-attribute masks now use an unsigned 32-bit operand, giving bit 31
  defined shift behavior under native C sanitizers. Stored bits, file layouts
  and turn results are unchanged.

- The game's text and static data are now built from source files rather
  than checked-in C tables: the strings, messages, tutorial and planet names
  from `text/*.txt`, and the hulls, parts, starting designs, predefined and
  AI races, default battle plans and the AI's designs, part preferences and
  research orders from `data/**/*.yaml`. Building needs Python 3 and PyYAML.
  The text, data, turns and files are unchanged.

### Fixed

- macOS Retina windows now use backing canvases at the display's physical pixel
  density and rasterize text at that density, instead of enlarging low-resolution
  glyphs. Logical font metrics, advances, control geometry and mouse coordinates
  stay unchanged. Menu text, child composition, scrolling and raster operations
  use the same backing scale; existing game bitmaps retain nearest-neighbor
  rendering. Windows, Linux and non-Retina displays retain scale-one rendering.
  Turn generation, file formats and regression baselines are unchanged.

- Window creation now explicitly hides new native windows after SDL setup.
  Cocoa could expose owned popups despite the requested hidden flag, showing
  black during renderer setup before the wrapper's first paint. macOS menu,
  combobox and tooltip popup windows also start with a clear native backing
  until their completed opaque canvas is submitted. A native test checks the
  scanner-combobox tooltip is actually hidden before rendering and its first
  frame has the opaque tooltip background. Turn generation and regression
  baselines are unchanged.

- Native SDL exposure now immediately resubmits the last completed window
  texture, including exposure during menu/window dispatch and while a new paint
  is pending. Cocoa can clear a newly exposed view to black after its prepared
  frame was presented; previously ordinary exposure waited for the message
  queue to reach painting. Refreshing the completed texture does not reenter
  application drawing or upload unfinished panes. Turn generation and regression
  baselines are unchanged.

- New SDL windows now complete show-time layout and paint their visible controls
  while the native window remains hidden, then submit the finished frame again
  immediately after native show. This avoids waiting for queued exposure to
  replace a black drawable. `Popup` also assigns its handle and font before
  showing; starbase detail previously painted before `hwndPopup` was available,
  producing different first and subsequent frames. Game rules, file formats
  and regression baselines are unchanged.

- The SDL window wrapper now requests native and logical focus when its first
  ordinary window is shown. Terminal launches on macOS previously left the title
  screen inactive. Minimized, disabled and nonactivating windows do not consume
  this startup request. Turn generation and regression baselines are unchanged.

- Mineral and other `starspopup` detail cards now use an owned, nonactivating
  native tooltip window. They previously used an ordinary desktop window on
  macOS; native close left `hwndPopup` stale and blocked subsequent mineral
  popups. Destruction now clears the popup state on every close path.
  Border-only popups no longer acquire a title bar, and nonactivating cards
  retain mouse capture on behalf of their focused owner.
  Turn generation and regression baselines are unchanged.
- The SDL painting wrapper now presents completed pane paints together and
  paints the first frame before showing a native window. Previously icon draws
  and individual pane paints uploaded incomplete frames, exposing black areas
  and slowing startup. A live-resize event watcher also lays out and paints at
  the current size during native resize tracking instead of waiting for the
  outer message loop. Game rules, file formats and regression baselines are unchanged.

- New-game setup now keeps its current page open while choosing the game
  filename and makes that page the save picker's owner. Previously the wizard
  closed first and attached the picker to the hidden main frame. Canceling
  filename selection returns to the same page. Turn generation and regression
  baselines are unchanged.

- The SDL modal dialog wrapper now requests native input focus after showing
  an initialized dialog. Previously it focused only the logical control,
  leaving new-game dialogs inactive on macOS and consuming the first click
  for activation. No-activate windows retain their policy; turn generation and
  regression baselines are unchanged.

- The Makefile's platform selection now closes with Make's `endif` syntax;
  the previous `endif()` prevented every Make target from parsing.

- `NewGameWizard` treated a modal dialog's `-1` result on application quit as
  permission to advance, repeatedly opening pages against the pending quit
  message. It and the nested race wizard now unwind like cancellation, and the
  SDL modal wrapper rejects new dialogs while quit is pending. This fixes Cmd-Q during new-game setup;
  turn generation and regression baselines are unchanged.

- The Cocoa file picker previously failed before opening when SDL's framework
  lacked CP1252 iconv support, including when choosing a new game's name.
  It now converts picker titles and filters with the game's fixed CP1252
  converter. UTF-8 paths, save formats and turn generation are unchanged.

- `InitInstance` previously showed and immediately hid the main frame before
  opening the title screen, exposing a brief window and maximize animation on
  macOS. It now keeps the frame hidden and defers its saved show command until
  the game first displays it. Turn generation and regression baselines are unchanged.

- The SDL wrapper headers now use standard C null and integer-limit definitions
  and an explicit dialog callback signature for their remaining `FARPROC`
  instances, avoiding Apple Clang prototype and macro-redefinition errors.
  macOS SDL links use classic pointer fixups for the original packed UI tables.
  Structure layouts, file formats and turn generation are unchanged.

- `FSaveRace` and race-only `FOpenGame` bound the remembered race basename to
  its existing 16-byte buffer. Native long filenames previously overwrote
  adjacent globals; saving and reopening still use the full selected path.
  Separate UI storage retains the complete repeat-save suggestion, while the
  SDL cache boundary preserves complete UTF-8 characters.

- SDL native file pickers preserve their owner's native focusability while
  disabling game input, and use SDL's exported Wayland parent handle when
  available. Fullscreen title ownership and cancellation have private-display
  tests; the reported desktop disappearance still needs compositor verification.
  Backend failures and overly long selected paths now show an error message;
  cancellation remains quiet.

- Edit undo combines adjacent Delete/Backspace removals in either direction
  and extends an undoable replacement when typing continues at its end,
  matching the shared Windows SDK control checks.

- `GetCursorPos16` initializes its point when a backend cannot report a cursor
  position, preventing an uninitialized coordinate read by legacy UI callers.
  Successful cursor queries and on-disk point widths are unchanged.

- `CompatComboProc` no longer invalidates an open dropdown on read-only item
  queries. Owner-drawn Transport fields read their rows during painting; those
  queries previously caused continuous repainting and starved UI timers.


- The SDL resource generator now embeds the tutorial's three recorded data
  resources. `FWriteTutorialMFile` previously could not load them, preventing
  the native tutorial from generating its next year.

- `PaintScroll` validates pending paint even after a scrollbar is resized to
  zero width or height. Previously it returned before `BeginPaint`, repeatedly
  producing paint messages and starving timers after waypoint task changes.

- `DrawBtn`, `InitBtnTrack`, `FTrackBtn` and `FTrackXfer` copy rectangles from
  packed button records before aligned Win32 access. Split/transfer rendering
  and input previously loaded misaligned `RECT` objects under fatal UBSan.
  Button layouts, hit targets and game/file behavior remain unchanged.

- `UndoEdit` now marks text-changing undo/redo as modified and restores the
  actual replacement range. It sends the SDK's final change notification after
  selecting that range; previously redo collapsed the selection and restored an
  outdated modified flag.


- `UndoEdit` preserves the SDK's empty-history and read-only contracts. Empty
  undo returns success, restores its retained position and sends only a change
  notification; read-only single-line undo returns success without altering
  pending history, while read-only multiline undo returns failure.


- `CompatDialogProc` no longer ends a modal for an unhandled OK/Cancel command.
  Stars' ship designer uses those buttons to leave edit mode while keeping the
  designer open; default handling previously closed the whole window.


- `ScannerWndProc` applies the current zoom when a deferred resize refresh
  runs. Previously resize messages posted captured zoom commands; rapid zoom
  changes and scrollbar visibility changes could replay alternating stale
  values indefinitely, starving dialogs and timers. Loaded-game private-X11
  workflows reproduced and verify the repair. Turn generation is unchanged.

- `CompatDialogProc` preserves an application's `EndDialog` result when its
  callback returns false. Default command handling previously overwrote zero
  cancellation results with `IDCANCEL`, causing production Cancel to commit
  edits. Shared SDK dialog checks and loaded-game SDL workflows cover cancel,
  accept and reopening. Game rules and saved-file layouts are unchanged.

- `CompatEditProc` normalizes initial text and `WM_SETTEXT` for uppercase and
  lowercase edit styles. Previously only inserted text was converted. Both
  single-line and multiline controls retain SDK text-limit, modified/undo and
  notification behavior; read-only controls still accept programmatic text.
  Game results and saved-file layouts are unchanged.

- `CompatListProc` redraws single-selection owner-drawn rows synchronously with
  `ODA_SELECT` when selection changes, instead of only queuing a full repaint.
  Keyboard changes draw before notification, repeated selections draw nothing,
  and owner callbacks may reset or destroy the control safely. Game results
  and saved-file layouts are unchanged.

- SDL edits group consecutive Backspace/Delete operations for undo and restore
  the complete deleted selection, instead of undoing only the final character.
  Cursor changes and focus changes end the group. Game results are unchanged.
- SDL edits no longer add a spurious undo record when text-limit rejection
  inserts nothing. Existing undo history survives; limit/update/change
  notifications and the modified flag retain their SDK behavior.

- The SDL list-box runtime sends owner-draw focus actions before focus
  notifications, including the empty-list focus indicator used by production
  and fleet panels. Previously it only queued a full repaint and omitted empty
  owner-drawn lists. Focus drawing tolerates callbacks resetting or destroying
  the control. Game results and saved-file layouts are unchanged.

- `FFileDialog` keeps the selected folder, filename and filter when native file
  validation fails or overwrite is declined, instead of reopening at the initial
  location. A selected directory becomes the retry location. Game state and
  saved-file formats are unchanged.

- The SDL compositor fills the corner shared by horizontal and vertical
  scrollbars with Windows 95 button-face gray instead of leaving it black.

- `ScrollWindow` moves overlapping RGBA window pixels by rows instead of the
  generic per-pixel raster-operation path. Captured scrollbar dragging presents
  the completed content and thumb together once per update. `SetScrollPos`
  invalidates only the changed standard bar, preserving the scanner's incremental
  scrolling path instead of forcing a full map redraw.

- `CompatScrollProc` repaints the scrollbar thumb during captured mouse movement,
  instead of waiting for the mouse queue to empty. Unchanged nonclient bar layout
  no longer repeats resize/show work. Consecutive native motion messages retain
  the newest position to avoid drag lag behind expensive map redraws.

- SDL combo arrow buttons retain their full raised bevel inside the sunken
  field border, with a depressed button and offset triangle while open.

- SDL mnemonic underlines leave a pixel below the text baseline instead of
  touching the letter, matching ordinary font underline placement.

- SDL split toolbar menu activation presses only the arrow area and shifts its
  triangle, preserving the action button's appearance and checked state.

- SDL split toolbar buttons use adjacent full-height classic bevels for the
  action and menu-arrow areas, with a compact dropdown triangle.

- SDL combo dropdowns keep row highlights separate from the selected value.
  Hovering no longer changes game settings; clicking a row or pressing Enter
  confirms it, while Escape and outside clicks cancel without selection changes.

- SDL combo lists use owned compositor popups and paint their rows before
  opening, fixing dropdowns appearing empty at the edge of the main window.

- SDL radio buttons paint a round selected dot instead of a square.
- `ExecuteButton` anchors toolbar filter, minefield and zoom menus below the
  triggering button instead of at the mouse position. Turn results are unchanged.
- `TooltipWndProc` anchors tips beside their control rectangles, keeping them
  inside the frame. The SDL window adapter uses an owned, nonactivating native
  tooltip role and converts moves to owner-relative coordinates.

- The SDL window boundary converts CP1252 titles to UTF-8 on creation, updates
  and wizard reuse, preserving narrow game text and avoiding X11 conversion
  failures/leaks on non-ASCII titles.

- `LpAlloc` and `LpReAlloc` align ordinary heap payloads for native pointers
  and other C types, including reused and grown blocks. Battle allocation
  boundaries and saved-file layouts remain unchanged.
- `SetVisPFInit` skips the player-race lookup for the host's all-player
  sentinel, avoiding an out-of-bounds read of player -1. Visibility rules
  remain unchanged.
- `PtToScan` multiplies signed coordinates instead of left-shifting negative
  values. Scanner rounding and turn results remain unchanged.
- `WriteFleet` writes compressed 16-bit values through byte-safe stores;
  variable-length records can place them at odd offsets. Serialized bytes
  remain unchanged.
- Silent SDL process cleanup now frees list and combo storage even when
  application destroy callbacks are skipped after game-state teardown.
- `FLookupPart` skips player race/technology lookups for the host sentinel;
  host part access has no player restrictions. `WriteRt` skips the memory
  copy for empty records, whose caller may supply a null payload.
- `DoCyberPackets` and `FEnumPktAttack` use byte-safe accesses to the
  four-byte mineral limit in the two-byte-aligned AI workspace.
- Packet movement skips the receiving-race lookup for an unowned planet,
  whose nonexistent player was previously indexed as -1.

- `TitleWndProc` paints the splash image and buttons during creation, before
  the native window appears. Startup cleanup no longer leaves a blank title
  screen while the first queued paint waits.

- `ReadIniTileSettings` normalizes `isupper` to a boolean before storing the
  one-bit expansion flag. Linux builds now restore expanded planet/fleet
  sections from saved settings instead of silently collapsing them.

- The SDL wrapper's `CreateWindowExA` now sends the initial top-level client
  size notification. Stars can lay out its toolbar, scanner and other panes
  immediately after opening a game, without requiring a manual resize.

- `BrowserDlg` now destroys its modeless Technology Browser on Close or the
  window's X instead of using `EndDialog`, which left the SDL browser open.
  Turn generation and saved files are unchanged.

- `FOpenGame` uses the platform directory separator and checks for a missing
  separator when continuing a saved game. Linux Continue Game and relative
  filenames no longer dereference a null pointer. Saved files and turns are unchanged.

- The SDL client's `CreateWindowExA` now chooses both default dimensions
  when the width is `CW_USEDEFAULT`, so a new main window has usable height.
  Menu dropdowns use SDL's owned popup role so the desktop compositor does
  not cancel them by deactivating their owner during creation.

- The SDL race wizard retains one desktop window across Back/Next page
  transitions, avoiding repeated close/open animations. Each page still
  creates and destroys its own logical dialog and controls; Windows dialog
  behavior and turn generation are unchanged.

- `DrawRace2` no longer copies the habitat explanation into a 32-byte stack
  buffer. The 67-character template corrupted the stack while painting the
  race wizard’s habitat page and crashed the native Linux client. Displayed
  text, game rules and turn generation are unchanged.

- The scanner no longer leaves a band drawn out of place when it scrolls
  while a redraw is still pending (`ScrollScanner`), as after a wheel zoom
  followed at once by a trackpad scroll. The original drew the pending
  area at the new position and then scrolled it with the rest.

## 2.9.0 (2026-10-05)

### Added

- `stars-host`, the game's host without windows, for Windows, Linux and
  macOS. It takes `stars.exe`'s host command line (`-a`, `-g`, `-b`, `-t`,
  `-v`, `-s`, `-p`, `-l`) and generates the same turns where `long double`
  is x87 extended precision (x86-64; on Apple silicon, an x86_64 build run
  by Rosetta). Messages go to stderr; it never waits for a player.
  `stars-host --version` prints its version, which names its platform
  (`2.9 linux-x64`, `2.9 macos-x64`); the Windows build keeps `2.9x64`.
  It writes the universe, planet and fleet dumps (`-dm`, `-dp`, `-df`) as
  `stars.exe` does, and `--ini <file>` reads the `stars.ini` settings a
  host uses (`[Files] Logging`; `[Misc] DefaultPassword`, `NewReports`,
  `NoHostNames`, `Backups`).

### Fixed

- Creating a universe from a definition file no longer writes the race
  file's path past the end of a 16-byte name buffer (`FWasRaceFile`). Only
  the file name is kept, as the race dialogs keep it. Results are unchanged;
  macOS stopped the program at the overrun.

## 2.8.1

### Changed

- Removed serial number requirement and various cheater checks during turn
  generation. Still writing empty serial bytes in place of old rgbConfig/lSerial
  in rtlog records for backwards compatibility with tools that load it.

### Fixed

- Patch releases now display `Version 2.8.1x64` instead of
  `Version 2.8x64 (2.8.1)` (`SzVersion`, `cmake/version.cmake`). Initial
  releases still omit `.0`, and development builds retain their full version.

## 2.8.0 (2026-10-04)

### Changed

- Files written by 2.8 (games, turns, orders, histories and races) carry
  file format version 2.84 instead of 2.83, so Stars! 2.6j and 2.7 refuse
  them. 2.8 still loads 2.6j and 2.7 files, so a 2.8 host can take over a
  2.6j game. The records are unchanged (`WriteBOF`). Opening a file from a
  later version now says it is newer; the original called 2.84 files older
  (`FOpenFile`).

### Added

- Product version from git tags and build numbers, stored in a
  `VERSIONINFO` resource. It is shown as `Version 2.8x64` (or
  `2.8x64 (2.8.1-dev.N+gSHA)` between releases) in the About box, splash
  screen and report headers, marking the 64-bit Win32 build.
  The save-file format version is separate (see Changed). See
  [docs/VERSIONING.md](docs/VERSIONING.md).

### Fixed

- Macinti AI: deciding whether to build mine layers no longer reads past
  the start of its design list when it has no miner design; a missing design
  counts as zero ships (`DoMacintiAiTurn`). **Host results.**
- Robotoid and Macinti AI: deciding whether an attack fleet joins up with
  others no longer reads a fleet's position as a ship count when the AI has
  no destroyer design (`DoRobotoidAiTurn`, `DoMacintiAiTurn`). **Host
  results.**
- Cybertron AI: mine-laying fleets sent to a random planet now lay mines
  there indefinitely, like the AI's other mine-laying orders. The original
  left the order's countdown as uninitialized stack bytes, so whether the
  fleet laid at all depended on the save path and, after turn 80, it
  usually stopped on arrival (`DoCyberAiTurn`). **Host results.**
- Macinti AI: the same fix for its mine-laying fleets, whose order's
  countdown was uninitialized stack bytes (`DoMacintiAiTurn`). **Host
  results.**
- Macinti AI: an armada too weak to count as a war fleet is now judged by
  its actual strength when choosing whether to attack, retreat or wait. The
  original compared an uninitialized value (`FPotentMacWarFleet`,
  `TargetMacArmada`). **Host results.**
- Message text: a quantity formatted without a preceding mineral no longer
  reads a unit string from before the unit table; it gets no unit
  (`PszFormatString`). Display only.
- Minefields: fleets travelling due north or south now hit minefields along
  their route. The route/field intersection measured a vertical route from
  its start point instead of its closest point to the field
  (`FIntersectCircleLine`). **Host results.**
- Cybertron AI: no longer scraps the ships of its newest starbase-defender
  design once that design passes the recycle age. After checking its
  defender designs it protected the newest destroyer design again instead
  (`DoCyberAiTurn`). **Host results.**
- Ship design: with Regenerating Shields, a large armor slot (such as 24
  Superlatanium on a Space Dock) no longer overflows into a huge armor
  value; it gets half its armor like any other (`UpdateShdefCost`).
  **Host results.**
- Scanning: scanners and stargates with ranges above about 463 ly now see
  cloaked starbases (such as ISB races') within their reduced range. The
  range-times-visibility product overflowed 32 bits, so lightly cloaked
  starbases were often only obscured (`SetVisPFFleets`, `SetVisPFPlanets`,
  `SetVisPFThings`). **Host results.**
- Colonizing: a ship needs an installed colonization or orbital
  construction module. A design slot that once held a module but now holds
  none no longer counts (`SatisfyOrders`). **Host results.**
- Native build: the Battle Plans drop-downs (targets, attack who, tactic)
  saved 0 (None/Disengage, Nobody) whatever was chosen, and the production
  dialog's Required Minerals panel ignored the selected item. Both sent the
  Win16 message numbers for `CB_GETCURSEL`/`LB_GETCURSEL`, which Win32
  controls ignore (`BattlePlansDlg`, `DrawProductionDlg`). Now as in the
  original.
- Native build: the planet and fleet dumps no longer crash. `PszFromLong`
  tested the value behind its optional count pointer instead of the
  pointer, which the dumps pass as NULL; Win16 silently read the start of
  its data segment.
- Native build: the planet dump's Factories column printed 0 and shifted
  the factory count into Def %. The mine and factory counts were passed as
  two 16-bit words each, as the Win16 binary pushed them (`DumpPlanets`).
- File copies (`StarsCopyFile`, used for turn-file backups) close the copy
  when done. The original closed the wrong handle, leaving each backup
  open with exclusive sharing for the rest of the session, and a copy whose
  destination couldn't be created left the error-recovery state pointing at
  a finished call.
- Turn generation keeps a backup of the turn file of a player who submitted
  no turn, as the original did. The reconstruction had the copy's source
  and destination reversed (`FGenerateTurn`).
- Claim Adjuster turn files carry only the other players' habitat. To give
  a CA player their habitat, the original sent every visible player's full
  record, including tech levels, research spending and target, racial
  traits, production template and diplomatic relations (`FWriteDataFile`).
  **Host results** for AI Claim Adjusters, which plan from their own turn
  file.
- Stealing: a waypoint transport order can no longer load colonists or fuel
  from a planet or fleet it may only rob with a Robber Baron or Pick Pocket
  scanner; the player gets the "attempt was unsuccessful" message instead.
  Minerals can still be stolen (`SatisfyOrders`). **Host results.**
- Race files: shortening a race name no longer saves a race file that Stars!
  rejects as corrupt. The checksum covered leftover characters of the
  longer name in memory, which aren't saved (`IRaceChecksum`). Race files
  already saved with a bad checksum still have to be recreated.
- Pursuit: when a pursued fleet splits or disappears, every pursuer
  retargets the heaviest matching fleet where it was last seen, as in 2.6j
  RC4. RC3 (the reconstructed release) spread pursuers over fleets nobody
  else was chasing (`ValidateWaypoints`). **Host results.**
- `FCheckFile`'s AI-player check reads the requested player's record. The
  original stopped at the first player record, or at any earlier record
  whose first byte matched the player number, and read its AI bit. No
  caller uses this check yet, so nothing changes in play.
- Loading a corrupt player record no longer writes past the player's data.
  The original trusted the record's relation count and name lengths, so a
  count above 16 or a name of 32 or more characters overran the relations
  and names (`ReadRtPlr`). Valid files load as before.
- Native build: a fleet's "has completed its assigned orders" message is
  removed again when the fleet is used up colonizing, scrapping or meeting
  the Mystery Trader, or is replaced when it completes new orders, as in
  the original. The stored goto was compared as unsigned and the fleet's
  goto, which has its high bit set, as signed, so they never matched
  (`FRemovePlayerMessage`, `FFindPlayerMessage`).
- Healing: ships that gated, fought or hit mines no longer heal by merging
  into a fleet that didn't; the fleet they join doesn't heal that turn
  either (`Merge2Fleets`). **Host results.**
- Native build: a detonating minefield no longer crashes turn generation
  when a fleet is inside it. `FTravelThroughMineFields` read the travel
  distance through the NULL pointer `ThingDecay` passes for a detonation,
  which Win16 read harmlessly from the start of its data segment.
- Minefields: a fleet immune to a detonating minefield (its owner's mine
  layers in their own field) can still be hit by another player's
  detonating field that turn. The immune check used up the fleet's one
  detonation check (`ThingDecay`, `FTravelThroughMineFields`). **Host
  results.**
- Fleets: merging can no longer pass 32767 ships of one design in a
  fleet. A waypoint or AI merge wrapped the count negative; now the ships
  that don't fit stay in their own fleet (`Merge2Fleets`). Merging all
  fleets at a location clamped the count to 32766 and lost the rest; now a
  fleet that doesn't fit is left out (`FFleetMergeAll`). **Host results.**
- Pursuit: a fleet chasing another no longer stops when a third fleet
  chasing it catches up. The pursuer marked the caught fleet as done
  moving; now it keeps following with the rest of its move (`MoveFleets`).
  **Host results.**
- Cargo: minerals, fuel or colonists sent to another player's fleet that
  don't fit in its hold stay with the sender, as the "unable to transfer"
  message says. The original took them from the sender and destroyed them
  (`FRunLogRecord`). **Host results.**
- Turn files no longer tell a player which other players have seen a
  minefield, a wormhole or the Mystery Trader, who has travelled through a
  wormhole, or which part the trader carries. Each player's file keeps only
  that player's bit of these masks (`FWriteDataFile`). Turn files only; AI
  play is unchanged.
- Production: changing or deleting a ship or starbase design clears the
  progress of queued items of that design. The original kept the
  completion percentage and charged only the rest at the new design's cost,
  so a mostly built cheap starbase could be finished as an expensive one
  (`FRunLogRecord`). **Host results.**
- Scores: a planet's population and resources in the published scores are
  taken as it produced and grew that year. Loading colonists onto ships at
  waypoint 1, after production, no longer lowers them (`Produce`,
  `CalcPlayerScore`). Scores only; play is unchanged.
- Popups: right-clicking a location on the map, and choosing a waypoint's
  target, list every fleet and object there. The original stopped at 100
  entries, so objects past them couldn't be selected or targeted
  (`ScannerWndProc`, `ClickInShipOrders`, `PopupMenu`). Client only.
- Race wizard: a race that was Random and is then customized is no longer
  replaced by a random race when the game is created. Choosing Custom kept
  the random-race setting (`RaceWizardDlg1`).
