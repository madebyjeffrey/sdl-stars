# Known original Stars! bugs and features

This maps the user-supplied release bug list to the current reconstructed
sources. Locations use filenames and original function names, not line numbers.
The bugs planned for 2.8, and their status, are tracked in
[ROADMAP.md](ROADMAP.md), step 5. The balance items (chaff, split fleet dodge,
battle board overload, 0.2% minimum damage, profitable scrapping, mine damage
allocation) are kept here for reference only; 2.8 doesn't change them. False
public scores, once listed with them, is fixed in 2.8.

**Located** means the relevant mechanism is visible in the source; it does not
mean the complete player-reported scenario has been reproduced in a test.
**Candidate** means the processing path is identified but the exact cause or
trigger remains unconfirmed. **Different here** identifies a material difference
from the supplied description, including existing native repairs. Historical
J/JRC3/JRC4 fix claims below come from the supplied list and are not independently
verified release history. See [WIN16-PARITY.md](WIN16-PARITY.md) for native changes
and [ROADMAP.md](ROADMAP.md) for the post-tag work.

## A mine collision can restore fuel to surviving ships — fixed

`MoveFleets` used to charge the planned distance even when a mine stopped
movement early. It now deducts fuel through the point of collision before
redistributing fuel and cargo from ship losses. The original route's estimate
cannot top up the surviving ships after a collision (#164).

## Acceleration losses can stop a newly affordable leg — fixed

`MoveFleets` calculated fuel range using the original passenger mass
even after Alternate Reality acceleration casualties. The reduced mass
now determines affordability (#165).

## A reactor accident leaves a fleet's old fuel budget active — fixed

`MoveFleets` now recalculates maximum range and route cost following a
warp-10 reactor accident. Surviving ships can move with their current
fuel, and an outdated estimate cannot replenish their tank (#161).

## A fleet can move farther than its fuel allows — fixed

`EstFuelUse` formerly rounded down the fleet's rate before estimating its
range. It now finds the farthest distance whose rounded fuel cost fits
the tank, including partial legs that require no fuel after rounding (#160).

## An under-engined ship can receive an unaffordable route — fixed

`EstFuelUse` could overflow a 32-bit product even for a single light
ship when the engine penalty raised the rate. Fuel estimates now keep
the mass and distance product wide through the division (#156).

## A large fleet’s fuel quote can wrap across years or waypoints — fixed

`LFuelUseToWaypoint` now keeps its annual leg cost, fuel gain, and cumulative
route peak in wide arithmetic. Quotes above the signed 32-bit limit return
2,147,483,647 mg after applying fuel generation and usable depot stops.

## Export Orders loses its file filters — fixed

`FExportLibraryOrders` overwrote the filter length when formatting the
default extension. It now uses the full filter text to build the save dialog.

## Minefield collision salvage can consume the surviving fleet's cargo — fixed

`FTravelThroughMineFields` balanced cargo between survivors and casualties,
then salvaged the survivors' minerals. Moving collisions now salvage the
casualties' share. When every ship is destroyed, all cargo still goes
into salvage (#163).

## A large fleet can stop sweeping mines — fixed

`CMineSweepFromLpfl` multiplied ship count by per-ship sweep power in
signed 32-bit arithmetic. It now multiplies and accumulates in 64 bits
and caps the returned power at the existing signed limit (#155).

## Deep-space scrapping can exhaust salvage IDs — fixed

`SatisfyOrdersPass` dereferenced a missing salvage object when the owner's
salvage IDs were full. It now reports the canceled order, and the fleet and
cargo remain available. `DropSalvage` reports the last deposited packet if
a later allocation fails, so canceling a scrap order cannot duplicate
minerals already deposited (#146).
## Minefield IDs can change which interval stops a fleet — fixed

`FTravelThroughMineFields` kept a maximum of eight separate intervals for
each mine type and silently dropped later entries. It now merges same-type
overlaps in route order and retains every interval (#147).
## The colonization queue could drop landings after 1,000 entries — fixed

`FQueueColonistDrop` rejected additional landings even as their fleets
were removed. The host now grows the same queue for colonization orders
and replayed cargo transfers. Matching entries still accumulate by fleet
and destination, and landings resolve in their original order (#151).

## Large ground landings could overflow the casualty calculation — fixed

`DropColonists` multiplied population and troop strength in 32-bit
arithmetic before division. A large uncontested landing could leave
just 100 colonists. Wider intermediate products retain the existing
rounding order. Combined landing counts and strengths also use 64-bit
totals through the winner, runner-up, and casualty calculations (#152).

## Mineral packet damage could overflow at large colonies — fixed

`MoveThings` multiplied the population by packet damage in 32-bit
arithmetic. An impact that annihilated a smaller colony could leave a larger
colony alive. The casualty calculation and annihilation check now use wider
arithmetic (#153).

## A newly eliminated empire could outrank the survivor — fixed

`UpdatePlayerScores` published technology points before marking the
empire eliminated. A newly eliminated empire now scores as one already
marked dead. Game-over notices identify the sole survivor even if its
score is zero, and mutual extinction sends defeat notices to both seats
(#154).
## A zero-slot ship design skips engine repair — fixed

`FReadShDef` repaired a missing engine while walking the saved slots. A
complete mobile design with no slots skipped that loop, and the fallback
in `FGenerateTurn` did not restore the slot count. The loader restores the
catalog slot layout and required Quick Jump 5 engines before calculating
the design's cost and mass (#158).

## Fleet battle-plan dropdown ignores keyboard navigation — fixed

`FHandleKey` sent Home, End, Up and Down to the message pane when the
battle-plan combo was the keyboard target. Escape could close the Fleets
report while the list remained open. The focused combo now receives those
navigation keys and handles Escape while its list is open (#108).

## Fleet transport orders misread their supply — fixed

`SatisfyOrders` now transfers the missing fuel for Load Optimal before checking
for a shortage (#109). Pending transfers retain their fleet target across saves
and wait at their current location when separated from the supplier (#113).
Transfers to destroyed fleets are canceled (#122).

Fill and wait thresholds now multiply before division for large fleets (#118).
Mining pickups draw from the fleet's hold before eligible surface stock and
count the amount actually transferred (#120).

Set Amount checks for excess cargo again after the unload pass. It checks
suppliers before their depots when multiple fleets are returning surplus
cargo along a chain (#124).

## Long convoys leave followers behind when the leader has a higher fleet ID — fixed

`FGenerateTurnContents` stopped propagating standing follow orders after
eight scans of the fleet list. It now continues as long as a scan gives
another follower its next waypoint. Cycles still finish the scan without
receiving a waypoint. A 12-fleet convoy now arrives in either fleet ID
order in the host and player saves (#112).

## Game library rejects combined player turns — fixed

After a missed deadline, the host appends a new turn segment to the
player's file. Import inspection stopped at the old segment's trailer.
The inspector now checks every segment's game, player, year, player data
prefix, and trailer. It uses the latest year's metadata for the update
(#107).

## Cybertron offensive packets target friends — fixed

`FEnumPktAttack` considered friendly colonies for offensive mineral packets.
The selector now excludes colonies whose owner the sender marks Friend.
The regression checks unilateral and mutual Friend declarations and verifies
that neutral and enemy colonies remain eligible (#105).

## Packet terraforming misroutes the colony owner's notice — fixed

`MoveThings` sent both versions of the terraforming notice to the packet
sender. For a foreign colony, the colony owner now receives the recipient
version. The regression tests both permanent and temporary changes (#110).

## Transport orders reuse stale planet data in deep space — fixed

`SatisfyOrders` processed planet transport orders without a successful
planet lookup. A fleet in deep space could reuse planet data from another
fleet, even triggering ground combat and changing subsequent random rolls.
The transport order is now canceled when the fleet has no planet in orbit.
The regression checks that an in-orbit unload succeeds and the deep-space
fleet retains its cargo (#106).

## Starbase completion notices omit their shipyard capacity — fixed

`FBuildObject` chose the notice using the saved design's cargo capacity.
It now uses the base hull's shipbuilding limit for both the notice and its
numeric parameter (#111).

## Oversized battles silently delay fleet orders — fixed

`SendBattleMessages` could finish a two-player battle report without sending
the existing notice for skipped fleets. It now sends that notice independently
of the battle report and links to one of the player's delayed fleets (#123).

## Late deliveries change the load dispatched by Set Amount — fixed

Set Amount checks for excess cargo again after the unload pass. It checks
suppliers before their depots when multiple fleets are returning surplus
cargo along a chain (#124).

## The colonization queue can lose a fleet after 1,000 landings — fixed

`FQueueColonistDrop` rejected a new landing after 1,000 queued entries.
`SatisfyOrdersPass` dismantled the fleet anyway. The host now grows the
queue for waypoint orders and replayed cargo transfers. Matching entries
still accumulate by fleet and destination, and landings resolve in their
original order (#151).

## Large ground landings can overflow the casualty calculation — fixed

`DropColonists` used 32-bit products before dividing by the total force.
An uncontested 5,000,000-colonist landing could leave just 100 colonists.
The products now use 64-bit arithmetic and retain the existing rounding
order (#152).

## Mineral packet damage can overflow at a large colony — fixed

`MoveThings` multiplied the population by packet damage in 32-bit arithmetic.
An impact that destroyed a smaller colony could leave a larger colony alive.
The casualty calculation and comparison now use 64-bit arithmetic (#153).

## A newly eliminated empire can outrank the survivor — fixed

`UpdatePlayerScores` formerly stored technology points before setting the
empire's eliminated flag. The points could push the dead player into first
place and send the sole survivor a defeat notice. A newly eliminated empire
now enters the ranking with the same zero-asset score as one already marked
dead. Game-over notices identify the sole surviving seat directly, including
a survivor with no colonies or technology points. Mutual extinction sends
a defeat notice to every seat (#154).

## Large fleets can stop sweeping minefields — fixed

`CMineSweepFromLpfl` now accumulates sweep power with 64-bit arithmetic
and caps the final value at the existing signed return limit. Larger fleets
continue to sweep even when their combined power exceeds that limit (#155).

## Terraforming can choose an unchanged climate endpoint — fixed

`FCanTerraformLppl` now clamps each candidate to the legal climate range
before comparing it with the current value. This excludes unchanged
endpoints from `IBestTerraform` and its distance-normalized ranking.
Paid and remote terraforming can improve another axis at the limit (#159).

## Malformed production entries can spend or block resources — fixed

`CBuildProdItem` starts with a zero-initialized quote. Unsupported object
classes and design indices have zero costs, and `FBuildObject` checks
the ship and starbase slot bound before using a queued design index.
The next valid order can build with the same budget as in the control
queue (#162).

## A canceled ship or base consumes production materials — fixed

During hosting, `GetProductionCosts` checks the same required shipyard
and design availability as `FBuildObject`. A canceled job keeps its
existing cancellation behavior and leaves the current year's resources
and minerals available to the following order (#150).

## Forced hosting ignores a truncated current submission — fixed

`FGenerateTurn` rejected failed order replay after a successful load but
advanced if the orders file itself failed to load. A read failure now aborts
generation with the same rollback as a replay failure. `VerifyTurns` also
reports an orders load failure as corruption (#149).

## Scanner location label overflows its stack buffer — fixed on develop

`DrawScannerSBar` appended a location name of up to 359 UTF-8 bytes to the
distance/unit/connector in a 100-byte local array. The actual parent paint
call reproduces a stack-buffer overflow in `strcat` under ASan. The local
owner now fits all four source budgets, the separator search is bounded,
and catalog writes and location appends carry their destination capacities.
Complete names are retained for drawing; the existing screen clip decides
what is visible. Tests compare actual narrow/wide status-bar pixels with an
independently assembled reference label, including long UTF-8 names and
maximum catalog values. No record size or game rule changes; regenerating
and comparing the native baseline moved no checkpoint.

## Scanner measuring tape ignores middle-button release — fixed

`ScannerWndProc` starts the measuring tape for either middle-button down or
Shift+right-button down. `FGetRMouseMove` previously waited for a right-button
release in both cases. The tracker now receives the release message for the
button that started the drag. The scanner test verifies that the matching
button ends the drag and releases capture (#101).

## Generated startup filename overflows the file-dialog buffer — fixed on develop

`FOpenGame` generated a `.hst` path in the 360-byte session work buffer, then
copied it into a 256-byte local dialog buffer without checking its length. A
maximum-length basename can exceed that local capacity. The path now passes
through strict bounded UTF-8 staging and is rejected before extension parsing
or file I/O when it does not fit. An actual file-workflow test covers this
boundary; fitting startup paths and game behavior remain unchanged.

## Race filename changed across callbacks — fixed on develop

`FWasRaceFile` borrowed its filename until the end of loading, including after
file and password callbacks. An actual parent test loads a valid race while
the open callback changes Work/Base: the filename cache becomes the callback's
replacement text. The failure branch also copied an arbitrary path into the
360-byte work buffer. A readonly input view is now admitted as complete UTF-8
and owned locally before I/O. The full path survives callbacks and reaches the
open; only diagnostic staging uses a bounded complete UTF-8 prefix. Record
widths, race checksums, conversion and password behavior remain unchanged.
Regenerating and comparing the native baseline moved no checkpoint.

## Blank new-game title overflows its field — fixed on develop

`NewGameDlg` used an unbounded basename copy when the title edit was empty.
The source allows 255 UTF-8 bytes while the saved title holds 31 plus NUL.
An actual parent dialog test reproduces the overflow with a 33-byte name.
The fallback now keeps a complete UTF-8 prefix within the title's own span;
the filename and record layout remain intact. Tests exercise fitting and
oversize names, multibyte boundaries, unchanged adjacent state, entered text
and cancellation. No native regression checkpoint moved.

## Game-file inputs staged before validation — fixed on develop

`FLoadGame` and `FWriteLogFile` copied unvalidated input into `szBase[256]`.
The writer could also append a production-template record before discovering
that its filename was unusable. Actual parent tests observe malformed UTF-8
reaching the open/create callbacks after staging. Local whole-input snapshots
now precede those effects and remain stable when callbacks change shared text.
The loader validates its host/player extension with a bounded integer parser
before any loading; unsupported tags, zero/out-of-range slots, overflow,
trailing data and embedded NUL fail early. Its normalized family name is owned
for later orders and MRU use, avoiding dependence on the caller's buffer.
Actual orders/reload tests cover external and shared inputs, overlapping name
and extension storage and supplied suffixes. Record widths and game rules stay;
regenerating and comparing the native baseline moved no checkpoint.

## Definition filename changed by logging — fixed on develop

`GenNewGameFromFile` borrowed its input from the caller, then reused `szBase`
and `szWork` for logging before opening that input. The command-line caller
passes `szBase`, so removing its extension changed the filename being opened.
A work-buffer input could likewise become version text. The actual parent
tests capture the shortened filename and fail a complete game-creation case.
The function now accepts a sized readonly view and owns a snapshot before
logging. Its display prefix is independent of the complete I/O filename;
logging stems must fit their actual field. Extensionless names are admitted
without a null-pointer write, and directory dots are kept in the path.
Tests cover the three input owners, bounded slices, invalid text, long inputs,
actual creation/reload and unchanged definition bytes. Saved widths, game
rules and native regression checkpoints remain unchanged.

## Report-file path capacity — fixed on develop

`ClearFile` and `OutputSz` staged report filenames in 256-byte arrays even
though `szBase` alone can hold 255 UTF-8 bytes. Adding a dot and extension
overflowed the clearer and truncated the writer's filename. Actual parent
tests reproduce a two-byte ASan stack overflow in `ClearFile` and a missing
complete `.log` path from `OutputSz`. Both now use one optional owned path
whose capacity includes the complete basename, dot, longest extension and
terminator. Its storage stays on the stack because reports also run from
allocation-error alerts. The extension table is an immutable typed constant;
report text now enters through a sized readonly view. Existing extension
selection, header/append behavior, saved widths and game rules remain.

`ClearFile` now finds the extension in the final path component. An extensionless
game in a dotted directory keeps its full basename when locating the report,
leaving any neighboring report intact (#98).

## Turn-backup path capacity — fixed on develop

`FGenerateTurn` joined the backup directory, basename and extension inside a
256-byte local array; it also appended extensions to `szBase[256]` itself.
`CreateBackupDir` used another fixed 256-byte shared buffer. A valid basename
could therefore exceed either destination after these joins. The actual parent
sanitizer-built turn test reports index 257 outside `char[256]` for a 250-byte
UTF-8 basename. The directory helper now returns an owned path, and generation
holds separate complete current/backup filenames without changing the session
basename. Extension capacity is reserved before rotation. Tests exercise the
250/255-byte basename boundary, binary backup contents and all directory naming
branches. File-operation order, unsubmitted-turn copy behavior, saved widths and
generated turn contents remain unchanged; no native checkpoint moved.

On Windows, `FGenerateTurn` and `CreateBackupDir` now split both slash styles
when locating a game's backup directory and basename. `SetSzWorkFromDt` uses
the same separators so it preserves dots in parent directories. The batch
campaign verifies backups and private turns for both games in the roster.

## Failed file-size queries masquerade as byte counts — fixed on develop

`file.cpp`, `FLoadGame`: the EOF check compared `CbFileSize` and `LSeekFile`
directly, so two failed queries returning `-1` looked like a successful match.
A real loader fixture closes the `.m1` token at its final EOF and reproduces a
successful return from the parent. The loader now rejects either unavailable
size or negative position before comparing values. `CbFileSize` and its token
service return optional full-width counts; all callers preserve zero/failure
separately. `StarsCopyFile` also rejects a failed query before its tail range,
where the old `LOWORD(-1)` could exceed the 2048-byte buffer. New copy tests
check full multi-chunk binary output and metadata-failure cleanup. No valid
record bytes, field widths or turn-generation rule changes.

## Batch file size wraps through a signed lowword — fixed on develop

`turn.cpp`, `FSetUpBatchProcessing`: the file size was narrowed to `int16_t`
before allocation, reading and end-pointer calculation. A 65600-byte real-file
reference was read as 64 bytes; lengths at the signed boundary could also put
the end pointer before the allocation. The loader now obtains a full optional
64-bit size from its open token and reads an exactly sized session-owned string.
The original cursor/end debug names are retained as bounded indices; no game
arena or narrowed count backs the list. Tests cover 32768, 65536 and 65600 bytes,
complete byte retention, invalid size queries and actual two-game execution.
Only transient batch storage changes; no saved width or game rule changes.

## Batch filename line truncation and unchecked copies — fixed on develop

`turn.cpp`, `FSetUpBatchProcessing`/`FRunCmdLine`: both filename loops assumed
CRLF and blindly wrote `pch[-1] = 0`, dropping a real filename byte on LF input
or the final line. They also tested the source byte before its end and did not
carry the destination capacity. A shared bounded line view now consumes LF,
optional CR and a final unterminated line, then uses the command path's strict
UTF-8/byte-budget validation. Blank or invalid names stop processing without
copying beyond the path. Real tests reproduce the LF truncation and exercise
both initial and later names through two generated games, with rejection of a
later overlong path. The separate batch-size wrapping repair is recorded above.

`FRunCmdLine` previously retained a successful generation status when it
rejected a later path. It now returns failure status 2 while preserving
already committed turns (#143).

## Host validation reports success without a host save — fixed

`FRunCmdLine` returned success without a validation report when the host save
failed to load. Validation now exits with status 2 on load failure (#144).

## Forced hosting ignores a truncated current submission — fixed

`FGenerateTurnContents` aborted when order replay failed after a successful
read but advanced if reading the orders failed. Both cases now abort and
roll back generation. `VerifyTurns` reports corruption if its read or replay
fails (#149).

## Turn publication failure can roll back silently — fixed

`MdGenerateTurn` reported a failed save-family commit through a file-error
path that could suppress the alert. It now reports the host save write error
after rolling back and releasing the transaction lock. The previous game
and submitted orders remain available for retry (#166).

## Conditional hosting advances games with outstanding orders — fixed

`turn.cpp`, `FRunCmdLine`: moving to the next batch entry cleared the
player count before the readiness check (#94). The same readiness check
could advance a single game after last year's submitted orders were
redelivered (#100). The host now loads the selected game under the turn
transaction's lock before checking its roster and orders. The batch test
keeps the pending game's draft in both list orders. The single-game test
redelivers a previous submission and verifies that the host waits for current
orders before advancing.

`log.cpp`, `FCheckLogFile`: the `-v` receipt report accepted an unsubmitted
draft because it inspected the orders outside turn generation (#115). It now
checks the submission flag after validating the file, so invalid drafts
receive their file error and valid drafts are partially done. The
conditional-host tests also cover the existing readiness check for orders
from a different universe or generation (#116) and for an eliminated seat
with no orders (#117).

`FRunCmdLine` now returns failure status 2 when a later batch pathname is
rejected. Previously it returned the prior game's successful generation
status even though it skipped the remaining games (#143).

## Host validation reported success without a host save

`turn.cpp`, `FRunCmdLine`: `-v` exited successfully after a failed host
load without writing a validation report. It now exits with status 2 for a
missing or unreadable save (#144). A readable save still produces the report.

## Conditional hosting checks orders before loading the host — fixed

`turn.cpp`, `FRunCmdLine`: advancing to the next batch entry cleared the
player count before the readiness check. The host interpreted the empty
roster as ready and advanced the game even with outstanding orders (#94).
The same readiness check could advance a single game with a stale submitted
orders file (#100). The conditional path now loads each host before checking
its roster and keeps the game-family lock through generation. The batch
regression exercises both list orders with a submitted game and a game with
an unsubmitted draft. The single-game regression redelivers the previous year's
submission and verifies that the host waits for the missing current orders.

`log.cpp`, `FCheckLogFile`: the `-v` receipt report accepted an unsubmitted
draft because it inspected the orders outside turn generation (#115). It now
checks the submission flag after validating the file, so invalid drafts
receive their file error and valid drafts are partially done. The
conditional-host tests also cover the existing readiness check for orders
from a different universe or generation (#116) and for an eliminated seat
with no orders (#117).

## Memory-backed records lack source bounds — fixed on develop

`file.cpp`, `ReadRtHeader`/`RgFromStream`, and tutorial loops in `log.cpp`/
`logui.cpp` advanced an unbounded byte pointer. A readable-guard fixture
reproduces copying beyond each logical source prefix without an error. The
session cursor now carries a readonly remaining span, including an explicit
active-but-empty state. Short reads publish only available bytes before the
same corrupt-file error as file IO. Record skipping validates the complete
header/payload before advancement; tutorial resources return sized readonly
spans, and failure releases the cursor and any created output file. Existing
valid replay bytes, encryption boundaries and saved layouts are unchanged.

## Text append length wraps at 64 KiB — fixed on main

`utilgen.cpp`, `OutputFileString`: casting `strlen` to `uint16_t` discarded
complete 65536-byte blocks before appending. Real file tests reproduce failures
at 65536, 65537 and 131073 bytes against the old implementation. A readonly text
view now carries its full byte count into the native write service; create/seek/
close order and existing short output remain unchanged. This changes no game
record or turn-generation result.

## Late library folder results — fixed on main

`libraryui.c`/`mdi.c`: import/export chooser callbacks copied a path and posted
it through a borrowed HWND; only the receiving handler freed it. Window closure,
dropped messages or handler failure could retain the allocation, and HWND reuse
could route a late result into a new runtime. The callbacks now capture monotonic
logical IDs on the UI thread and transfer one-shot payloads whose dispatch owns
the path through nested dialogs. Generic cancellation/restart fixtures and the
actual library import workflows pass; no file-format or host results move.

## Abandoned asynchronous post records — fixed on main

`message.c`/`input.c`: a worker allocated its SDL user-event record and only the
main-thread consumer released it. Shutdown could discard the event before that
consumer ran. The registry now owns accepted records, with a separate producer
reference while SDL filters run; cancellation releases them without dereferencing
stale event pointers. Owned payloads survive nested dispatch and release on
rejection, dropped delivery or shutdown. Permanent allocation/filter/race/stale-ID
fixtures pass functionally, under native leaks and with sanitizers. This changes
no game files or host results.

## Cleanup while handling a primary exception — fixed on main

`errors.cpp`: checking only `std::uncaught_exceptions()` prevented replacement
while a C++ exception unwound, but a catch handler has no uncaught exception.
Its cleanup callback could therefore leave a secondary error pending. A named
primary-error scope now covers those handlers and final failure cleanup. The
real exception fixture checks both suppressed secondary capture and preservation
of the first already-pending error. Both regression baselines remain unchanged.

## Failed bitmap conversion storage — fixed on main

`utilgenui.c`: after successful reallocation, a rejected `GetDIBits` conversion
returned without releasing its global-memory block. The wrapper registry kept
the block reachable, so a leak detector alone could miss it. Scoped owners now
release the block and restore native drawing state on failure or unwinding.
An unsupported RLE conversion checks the registry count before and after; a
controlled build that releases ownership on that return fails this assertion.
Both regressions retain 519 matches, 25 accepted warnings and no differences
through turn 150.

## Native bitmap query size — fixed on main

`utilgenui.c`: `DibFromBitmap` requested a 14-byte Win16 `BITMAP` from the
native wrapper, which requires the full native structure. The rejected query
left dimensions uninitialized. It now requests `sizeof(bm)`; the actual
converter fixture checks a 2-by-2, 32-bit image and its sixteen pixel bytes.
Desktop and host each retain all 519 baseline matches through turn 150, with
25 accepted warnings and no differences, errors or skipped inputs.

## Transfer dialog borrowed frame — fixed on main

`shipui.c`: `TransferStuff` published its stack `xfer` through `pxfer` but did
not restore the old pointer on return. Failed object lookup also left
`mdXferDlg` installed; nested calls could overwrite the outer frame/mode.
A scoped restoration now covers every return and exception. A real rejected
lookup fixture checks both outer values, while desktop/host regressions remain
519 matches with the same 25 accepted warnings and no differences or skips.

## Mystery Trader movement message state — fixed on main

`turn.c`: `MoveThings` previously tested `idm` after the no-course-change branch
without first assigning it. The THING view migration exposed this undefined
read in optimized macOS builds: the first native checkpoint difference was
`noai`, turn 50, `game.hst`, record 156, with the trader's position changed while
its destination and speed matched. Initializing the movement pass to `idmNone`
restores the existing baseline: desktop and host each match all 519 files through
turn 150, with the same 25 accepted unused-storage warnings and no differences.
A movement fixture covers
an unchanged course with a fixed random seed. Full migration qualification is
recorded in [the implementation ledger](CPP-B-IMPLEMENTATION.md).

## Race habitat growth hit test — fixed

The Race Wizard has five hit rectangles for each of three habitat axes, followed
by the growth arrows at indices 15 and 16. `IrcRaceDlgHitTest` previously
consulted a fourth immunity value for either arrow. It now checks immunity
only for the first 15 rectangles. The SDL race dialog test exercises growth in
both directions, including with all three axes immune.

The [historical M04 fixture](../spec/M04-wizard-controller.md#habitat-growth-hit-test-boundary)
records the earlier behavior (GAP-27).

## Production editor queue sanitization — located on main

`produce.c`: `InitProduction` removes an unavailable copied queue row with
`memcpy(lpprod, lpprod + 1, followingRows * sizeof(PROD))`. Two or more following
rows make those ranges overlap, so the C result is undefined. With exactly one
following row the copy is defined, but the loop decrements `ipl` and still
advances `lpprod`: it processes the old physical row, leaving the moved active
row's count potentially unclamped. A count-10 factory row immediately following a removed
entry can remain 10 while availability 1 is charged against its old copy.

The [M09 specification](../spec/M09-production-management.md#312-sanitization-and-its-undefined-boundary)
and [source-extracted fixtures](../tests/spec/check_production_editor_source.py)
record the defined case and detect overlapping ranges before executing the copy.
This establishes the current source mechanism, not a full player-facing trigger
or original-binary parity. Real UI reproduction, historical comparison and any
behavior/baseline change remain open; no runtime repair was made by the review.

## Planet queue capacity wrap — located on main

`util.c`: `FLookupPlanet` grows the stored queue with used count plus two;
`memory.c` allocates that full request, but `LpplReAlloc` stores its maximum in
an eight-bit header. Used counts 254/255 therefore request 256/257 physical rows
with maximum header 0/1. A later `FDupPlanet` into a null/insufficient editor
queue allocates from that maximum, then copies the larger used count. It can
request too little storage for that copy even though the stored source has
adequate backing. Actual safety then depends on usable bytes supplied by native
heap alignment and free-block reuse.

The [S06 contract](../spec/S06-planet-editor-contracts.md#header-wrap-and-defined-domain-boundaries)
and [source-extracted fixtures](../tests/spec/check_planet_editor_source.py)
exercise actual write-back followed by a fresh selected read for both counts;
an exact-size heap-service double and bounds guard stop before the invalid row
copy. The actual heap-alignment helpers also show that fresh 0/1-row requests
have fewer than 254 usable rows on this platform; oversized free-block reuse can
differ. The entry states, wrapped request and copy length are confirmed. Full
UI reachability of 254/255 active rows, original binary comparison and a separately scoped repair remain open. This is not a
newly enforced queue limit or a claim of original-binary parity; no runtime or
baseline change was made by the specification review.

Related callers remain in the audit inventory: `FLoadGame` constructs a queue
using payload row count plus two, while `EstimateItemProdSched` allocates from
capacity before copying used rows. The [S01 record adapter](../spec/S01-game-file-records.md#6-planet-and-production-queue)
and [M09 forecast copy](../spec/M09-production-forecast.md#interface-input-domain-and-copied-storage)
retain those source paths. The forecast now has a guarded source fixture; full
loader/native-heap refinement remains open, and selected-read evidence alone
does not qualify either caller automatically.

The host `Produce` caller has a related active-count boundary: prepending a
partial to 255 used rows requests 256 only when used equals maximum, then stores
both headers through eight bits. The [host execution contract](../spec/M09-production-execution.md#physical-queue-operations-and-ordinary-exit)
and [actual caller fixtures](../tests/spec/check_host_production_source.py) confirm
used/maximum zero with 256 physical rows, and guard missing-spare copies when
headers differ and no resize occurs. Those fixtures use controlled builder/object
outcomes; full real-helper/host/UI reachability and any separate repair remain
open. No queue limit or runtime validation is newly enforced.

## A full packet roster can consume unshipped minerals — fixed

`FBuildObject` reports the missing packet slot when neither merging nor
allocation can succeed. `Produce` keeps the stock and resources available
for later orders when that launch fails. An automatic order remains queued
and prevents the queue-completion notice until work can succeed (#148).

## Unsupported production orders can spend minerals or stall the queue — fixed

`GetProductionCosts` supplies zero costs for unsupported order kinds and
reserved planetary items during hosting. `FBuildObject` rejects them and
out-of-range design slots, so the next valid entry can run (#162).

## Rejected ship orders can charge the colony — fixed

`GetProductionCosts` quotes no new costs during hosting for a ship order
that `FBuildObject` will cancel for a missing starbase or unavailable design.
The colony keeps those minerals and resources (#150).

## Terraforming selects a zero-distance endpoint — fixed

`FCanTerraformLppl` now clamps its endpoints to 1–99 before checking whether
they move the climate. `IBestTerraform` can score the remaining candidates
without dividing by zero. Paid terraforming can improve another axis when
the preferred value on one axis is beyond the climate limit (#159).

<a id="genesis-stock-write-back--located-on-main"></a>

## Genesis stock write-back — fixed

`FBuildObject` now clears both the planet's minerals and the working balances
that `Produce` uses for subsequent construction. The Genesis Device's reset
survives to the published turn, and the following production order can spend
only the new stock (#157).

## Forecast helper side effects — located on main

`produce.c`: `EstimateItemProdSched` copies the planet/queue but neither clears
`gd.fGeneratingTurn` nor pushes/restores simulation RNG state. Its apply=true
`EstMineralsMined` call can draw from `Random(100)` during generation. For AR
local mining, `mine.c` additionally traverses the live global fleet array and
clears eligible remote miners' `fHereAllTurn` after recursive mining, even when
generation is false. The copied planet does not isolate those fleets.

The estimator also calls `CBuildProdItem` with calculation-only FALSE; when
generation is true, completed alchemy can emit a player message. Returning a
quote therefore does not establish global RNG/fleet/message purity.

[Forecast contracts](../spec/M09-production-forecast.md#local-copying-does-not-establish-global-purity)
and [source-extracted fixtures](../tests/spec/check_production_forecast_source.py)
execute actual estimator, mining, builder and RNG bodies with controlled
resource/capacity/pricing inputs and projected fleet/order storage. They confirm
live fleet marking, native seed changes/draw calls and generation-time messages;
a 9,216-case mining eligibility matrix checks the flag predicate and first-null
stop. Full UI/AI caller-context qualification, original-binary comparison and
any separately scoped behavior decision remain open. No runtime repair or
regression-baseline change was made by the specification review.

## Unsupported game-version diagnostics — fixed on main

`file.c`: `FOpenFile` tested for exact version 2.85 before attempting its
older/newer version classification, so the two version messages were
unreachable. It now classifies valid BOF version numbers first and accepts
only 2.85; malformed BOF framing and non-BOF headers remain corrupt-file
errors, including after read-error recovery. `test_save.c` checks older, newer,
malformed and current-format host files. File records and simulation behavior
are unchanged.

## Native heap alignment and byte-addressed storage — fixed on main

`memory.c`: ordinary allocation payloads now satisfy `max_align_t`, including
free-list reuse, reset and realloc growth. The battle heap keeps its original
two-byte boundaries, which its record traversal requires. Allocation rounding
checks capacity before narrowing to the heap's 16-bit counters.
`WriteFleet`, `DoCyberPackets` and `FEnumPktAttack` now access unaligned record
and AI-workspace scalars through the existing byte-safe helpers.
`GenerateWorld` copies the three starting mineral counts into aligned storage
before assigning leftover race points. Record widths and serialized layouts
are unchanged.

## Message compose state during title refresh — fixed on main

`UpdateMsgTitle` used to rebuild the message composer when the game's dirty
flag changed. This could clear the draft and reset its recipient to Everybody.
The composer title displays the draft position. Its fields are loaded when
entering compose mode or moving between drafts.

## Ctrl+A in the message editor submits orders — fixed

`IStarsMain` checked the frame's Save and Submit shortcut before handing the
key to the message editor. During composition Ctrl+A now reaches the editor,
where it selects the draft text (#185).

## Tutorial Generate crashes in optimized builds — fixed

`CommandHandler` read its current tick before the first assignment and then
restored a cursor it had never saved. The recorded tutorial turn now starts its
progress gauge at zero, uses elapsed ticks and restores the saved cursor (#193).

## Report text sorting can reorder rows on refresh — fixed

`ICompReport` narrowed full-width string comparison results to 16 bits, which
could reverse their sign and shuffle report rows while viewing colony details.
Each text comparison now preserves its sign before narrowing (#194).

## Host sentinel reads and empty records — fixed on main

`SetVisPFInit` and `FLookupPart` no longer index `rgplr` with the all-player
sentinel (-1). Host part lookup has no player race or technology restrictions.
`WriteRt` skips copying empty payloads, avoiding a null argument to `memmove`
when writing an empty EOF record. `PtToScan` replaces negative signed shifts
with multiplication, preserving scanner scaling and rounding.

## Record writer scratch overflow — fixed on develop

`save.cpp`, `WriteRt`: a separate length and payload pointer allowed more
than the 1024-byte scratch array to be copied before framing. A real 1025-byte
BOF test changed scratch bytes and encryption seeds and published a record,
without reporting failure. The readonly span API now rejects that request
through the existing write-error alert and StarsError before those effects.
Payloads of 1024 bytes retain their existing physical write and ten-bit header
wrapping; normal bytes, record widths and turn generation are unchanged.

## Scaled numeric label rounding — fixed on develop

`utilgen.cpp`, `PszFromLongK`: million rounding added 500000 in signed 32-bit
arithmetic before dividing and applying the 999M clamp. Debug builds displayed
2146983648 as `-2147M` and 2147483647 as `-2146M`; the optimized Release build
happened to produce the intended `999M`. The addition now uses a 64-bit
intermediate before returning to the same 32-bit value and clamp. Literal
boundary tests cover the last safe input, its successor and the signed maximum.
This changes only the overflowing numeric display, without turn generation or
file-format effects.

## Title bitmap lifetime — fixed on develop

`HdibLoadBigResource` allocates a writable `GMEM_FIXED` copy, but `TitleWndProc`
passed it to the no-op `FreeResource` before clearing its only application
reference. The copy remained allocated until runtime shutdown. Destruction now
uses `GlobalFree`. A native-port test checks the live allocation count before
creation and after repeated destruction. Rendering and host results are unchanged.

## Tutorial resource cleanup — fixed on develop

`FWriteTutorialMFile` passed immutable module resource bytes to `GlobalUnlock`,
which replaced the prior error with `ERROR_INVALID_HANDLE`; `FreeResource` did
nothing. Its failed-output path also left `vlpMemStream` active. The function
now clears the borrowed stream without heap-release calls. A resource-skip and
injected disk-full test cover the error state and subsequent stream selection.
Recorded tutorial bytes, save records and host results are unchanged.

## Fleet-name admission and replacement — fixed on develop

`LogChangeName` accepted names beyond the reader's 31-byte UTF-8 budget and
freed the current name before copying or allocating its replacement. A 32-byte
ASCII name could be written successfully and then rejected by log replay;
borrowed input could refer to freed storage, and allocation failure invalidated
the old owner. The function now takes a readonly text view, validates/stages
it before replacement and uses the existing typed resize service. The actual
UI and fixture callers check its success result. Rejected input and failed
name allocation/resize leave the fleet name and log unchanged. Tests cover
both allocation paths, malformed/overlong text, non-NUL slices, aliases, empty
clears and the maximum raw UTF-8 wire image. Valid compression budgets, record
widths and host results are unchanged; log-append failure effects remain as before.

## Catalog scratch aliases — fixed on develop

`PszGetCompressedString` decoded every lookup into the same state buffer.
Keeping a returned pointer across another lookup, or using two lookups in
one format call, could replace the first label. It now returns an initialized
256-byte array by value without allocation. All 512 production consumers and
the actual typed text providers use the owned result. Retained local pointers,
button trackers and popup menus have named owners; active popup text uses its
UI-owned buffer. `PszGetDestName` and `PszGetTaskName` return owned report labels
on every path so catalog pointers cannot escape through those services. The
obsolete catalog scratch/cache state is removed. An independent canonical-text
hash checks all 1,516 current IDs, including empty IDs, and ownership tests cover
consecutive/same-call lookups and retained report labels. Catalog bytes, record
layouts and turn results are unchanged.

## Player-name scratch aliases — fixed on develop

`PszPlayerName` returned `app.state.szWork` for every lookup. A later lookup
overwrote an earlier result, and `DrawHostDialog2` formatted into that same
storage while borrowing its player-name argument, losing the label. The
function now returns an initialized `std::array<char, 50>` by value without
allocating. All 33 production callers and the actual text witness provider use
the owned result. Message/drawing consumers retain local owners; the three
callers that append in shared work storage copy the name there explicitly.
Regression tests reproduce both former aliases and verify retained grammar,
UTF-8 and maximum stored-name text. Record layouts and turn results are unchanged.

## Saved-name staging capacity — fixed on develop

`WriteRtPlr`, `WriteRtShDef` and `WriteBattlePlan` copied fixed names with
unbounded string operations; the ship-design writer also accepted an output
cursor without its capacity. Unterminated in-memory names could read past their
field or overwrite staging storage. Names now require an in-field terminator,
valid UTF-8 and the existing 31-byte budget. Encoding and stream publication
are separate: `CbEncodeRtShDef` returns an optional byte count and leaves the
provided span unchanged on failure; failed encoding cannot publish a partial
design-change log. Capacity/sentinel and actual decoder tests cover empty,
compressed and maximum raw names. Valid wire bytes, compression budget and both
regression baselines remain unchanged. The legacy-import fixture writes its
CP1252 reference bytes independently of the UTF-8 application writer.

## Display-copy destination capacity — fixed on develop

`SetMsgTitle`, `ReadIniSettings`, report-field staging and drawing/name helpers
used `strcpy`/`strcat` without carrying destination capacities. Display and
fixed-label sites now copy or append complete UTF-8 prefixes into array or
explicit tail spans. The audit accounts for all 169 migrated sites and freezes
remaining raw-copy spellings while path, wire-storage and owned-result work
continues. Copy/append tests cover every short capacity, non-NUL source views,
overlap and unterminated destinations. Fitting text and both game baselines
remain unchanged; the separate temperature-label repair accounts for the live
report golden change.

## History-menu row capacity — fixed on develop

`ScoreXDlg` divides the shared work buffer into eight 40-byte history labels,
but its catalog append received all bytes remaining in the buffer. An oversized
column label could cross its row and the next row could overwrite its terminator.
Both the copy and catalog append now use the logical row span. The actual menu
builder is tested with long multibyte labels, row-end sentinels and the unused
tail of the work buffer. Fitting labels, save records and host results are unchanged.

## Progress Timeline popup ignores input on macOS — fixed

`PopupMenu` assigned the frame as owner even when the menu opened from a
modal dialog. The tracker now takes the invoking window as owner and
returns the selection directly. The macOS input filter follows window
ownership so the modal dialog's popup receives SDL events. The Progress
Timeline test selects charts with both the pointer and keyboard (#99).

## Load Exactly is missing from fleet report tasks — fixed

`PszGetTaskName` skipped amount formatting for `iActionLoadExact`, displaying
a dash. It now uses the same formatting as Unload Exactly. The report tests
check amounts in kT for cargo and mg for fuel (#102).

## Fleet report transport percentages include an extra percent sign — fixed

`PszGetTaskName` removed the dots from the catalog prompt but retained its
percent placeholder. The formatter now removes the full ` %...` suffix
before appending the selected percentage. The report tests cover both
Fill Up to and Wait for (#103).

## Fleet report skips the current fuel wait — fixed

`PszGetTaskName` checked the first four cargo slots for waits and skipped
fuel. It now uses `FDestIsWP0` to select the current transport waypoint.
The report tests check Task, Destination, and ETA for waits in all five
cargo slots followed by a patrol (#104).

## Progress Timeline popup ignores input on macOS — fixed on develop

`PopupMenu` assigned the frame as owner even when the menu opened from a
modal dialog. The macOS SDL input filter rejected events for the resulting
popup. The invoking window's root now owns the menu and the tracker returns
the selected command directly. The timeline workflow selects charts with
both the pointer and keyboard (#99).

## Scanner measuring tape ignores middle-button release — fixed on develop

`ScannerWndProc` starts the measuring tape for either middle-button down or
Shift+right-button down. `FGetRMouseMove` previously waited for a right-button
release in both cases. The tracker now receives the release message for the
button that started the drag. The scanner workflows open Research after
each type of drag to verify input is released (#101).

## Load Exactly is missing from fleet report tasks — fixed on develop

`PszGetTaskName` skipped amount formatting for `iActionLoadExact`, displaying
a dash. It now formats the amount in kT for cargo and mg for fuel using the
same path as Unload Exactly. The fleet export and report unit tests check the
task label and quantities (#102).

## Temperature-label encoding — fixed on develop

`PszCalcEnvVar` used `%c` with 186 for the `º` in a temperature unit,
producing a single CP1252 byte inside UTF-8 application text. Drawing and
bounded UTF-8 copies could reject or stop at that byte. It now emits UTF-8
`ºC`, preserving the character and every numeric value. All 101 temperature
values are checked for valid UTF-8, and live report goldens use the same bytes.
Save records and both turn-generation baselines remain unchanged.

## Formatter destination capacity — fixed on develop

`CchSprintf` and SDL `wsprintfA` passed a constant 1024-byte capacity to the
CRT even when a caller supplied a smaller array or a tail slice. Both now take
destination spans. The production-line and ETA helpers carry their caller's
capacity, and array-tail calls retain only the actual remaining capacity.
Undersized-output tests check adjacent sentinel bytes, empty and one-byte
destinations, and truncation within a multibyte UTF-8 code point. Output that
fits, saved records and host results are unchanged.

## Catalog-copy destination capacity — fixed on develop

`CchGetString` copied a catalog entry without receiving the destination size.
It now takes a span and truncates only between complete UTF-8 code points.
Caller helpers and injected text providers carry the same capacity. History
headings also handle empty copies and remove a whole final code point; mutable
`RightTextOut` array/span calls retain their replacement behavior, while borrowed
text remains untouched. Catalog bytes, file records and host results are unchanged.

## Habitat-page stack corruption — fixed on main

`raceui.c`: `DrawRace2` copied `idsCanExpect1DPlanetsWillHabitable`
(a 67-character template) into `szT[32]` before formatting it. Painting a
non-immune race’s habitat page overwrote the stack; Linux stack protection
reliably aborts this path. The function now formats directly from the text
table. `test_RaceWizardDlg2_paints_habitat` covers real dialog painting on
Windows and SDL. No save layout or turn-generation behavior changes.

## Technology Browser close lifecycle — fixed on main

`researchui.c`: `BrowserDlg` called `EndDialog` for a window made by
`CreateDialog`. The SDL wrapper rejected this modal-only operation, leaving
the browser open after its globals had been cleared. The Close handler now
uses `DestroyWindow`, as the browser's existing menu-toggle handler does.
The client integration test opens, closes by button, reopens and closes through
an SDL window-close event, checking handle destruction and owner availability.
Turn generation and saved data are unchanged.

## Technology Browser availability filter selection — fixed on main

`researchui.c`: `BrowserDlg` did not handle the availability checkbox command,
so enabling Show Only Available Technology left an unavailable component on
screen until navigation. It now resets an excluded selection through the
existing category-selection path and repaints the details. Available selections
and disabling the filter retain the current item. `win32_client_popup` covers
the All and Armor views with a loaded game. Turn generation and saved data are
unchanged.

## Continuing a game with native paths — fixed on main

`mdi.c`: `FOpenGame` dereferenced `strrchr(szBase, 92)` without checking it.
Linux paths and relative Windows filenames may contain no backslash, causing
a crash before game loading. It now checks the platform separator before
truncating the directory and uses that separator when restoring `szDirName`.
The client Continue Game test loads copied frozen fixtures using relative and
absolute Linux paths. File layouts and turn generation are unchanged.

## Saved panel expansion flags — fixed on main

`init.c`: `ReadIniTileSettings` stored `isupper` directly in the one-bit
`TILE.fPopped` field. The Linux C library returns a mask whose low bit is zero,
so saved uppercase (expanded) sections became collapsed. The parser now
normalizes classification to a boolean, retaining field widths and the
existing uppercase/lowercase settings format. Continue Game tests restore
expanded planet/fleet settings and assert the resulting flags.

## Player-exploitable bugs / features


### Chaff — located

`battle.c`: `FAttack`, `CTorpHit`, `FDamageTok`, `CheckTarget`.
`FAttack` scores targets using resource plus boranium value relative to remaining
defenses, subject to the battle plan's target classes. Cheap armed hulls can
therefore attract missile fire. `FDamageTok` limits kills to the supplied torpedo
count (`cKillMax`) and discards remaining damage once that count is exhausted.
Beam attacks pass no torpedo kill limit; gatling beams attack each eligible token
in range. This is the mechanic behind chaff, rather than a separate chaff rule.

### Split Fleet Dodge — located; exact retarget choice remains a candidate

`ship.c`: `FleetOrdersChangeTarget`, `Merge2Fleets`; `turn.c`: `MoveFleets`;
`battle.c`: `DoBattles`, `CplrBattle`.
Pursuit orders name one fleet ID, and combat operates on fleets at the same
location. Splitting and giving different destinations prevents one pursuer from
following every resulting fleet. `FleetOrdersChangeTarget` replaces references
to a removed fleet using a nearby object. The supplied claim that the largest
mass always becomes the target, and the JRC3/JRC4 changes, are not established
by this mapping.

**Retargeting across releases:** `ValidateWaypoints` picks a new target when a
pursued fleet is gone or changed, among fleets of the same owner where it was
last seen. 2.6j RC3 ("fleets that split up ... will all be chased down", in
[26JFIN.txt](26JFIN.txt)) first tries only fleets no other pursuer has taken,
spreading pursuers over the pieces. The jrc4 binary (`0008:497a`) dropped
that pass again: every pursuer takes the heaviest matching fleet. 2.8
follows jrc4 (`tests/unit/test_util.cpp`).

### Profitable Scrapping — different here

`turn3.c`: `SatisfyOrders` (give and scrap tasks); `util.c`: `UpdateShdefCost`;
`ship.c`: `GetTruePartCost`.
Transferred designs are marked `fGift`; recycling uses the scrapping player's
design costs and the normal location/Ultimate Recycling recovery multipliers.
However, this source divides gifted mineral and resource values by **four**
before recovery, rather than applying the supplied list's 30% cost reduction.
Race-dependent cost calculation is located, but profitable combinations under
this source's gift penalty have not been demonstrated.

### Battle Board Overload — located; capacity wording differs

`battle.c`: `DoBattles`, `CplrBattle`, `InitializeBoard`, `FDoCoolBattle`.
The board allocates 256 `TOK` entries. Admission in `CplrBattle` starts pruning
above **255** design tokens, assigns `255 / cplr` quotas, and then fills remaining
capacity. It admits or excludes whole fleets, marking excluded fleets
`fInclude = FALSE`, `fBombed`, and `fSkipped`. Cheap fleets encountered earlier
can consume the quota and leave valuable fleets outside the battle. The precise
fleet-number ordering claim needs a scenario test; the pruning loop itself
walks the location's fleet list.

### 0.2% Minimum Damage — located; denominator differs

`battle.c`: `FAttack`, `FDamageTok`; `structs.h`: `DV`.
Each weapon slot fires separately. Nonzero residual armor damage is converted
to per-ship damage and rounded upward to `pctDp`, with a minimum of one unit.
The calculation uses **500**, not 512, as the full-damage denominator: one unit
is exactly 0.2%. Many small salvos can accumulate disproportionately large
damage on a large token. Shield damage uses a separate calculation, and the
torpedo kill cap still applies. The supplied report describes this as an
architectural feature explicitly retained by the original developers.

### False Public Player Scores — fixed in 2.8

`turn.c`: `FGenerateTurn`, `DoOrders`; `turn3.c`: `SatisfyOrders`;
`turn2.c`: `Produce`, `UpdatePlayerScores`; `util.c`: `CalcPlayerScore`.
Production computes resources from planetary population during production;
the later score calculation calls `CResourcesAtPlanet` again on the final
planet state rather than using the production total. WP1 loading can therefore
lower the published resource score after resources were already produced;
WP0 unloading next year restores population before production.

**2.8:** confirmed by `tests/unit/test_turn2.cpp`: two freighters loading
50 kT of colonists at a homeworld after production cut the published
resources from 38 to 33. `Produce` now records each planet's population
and owner when it finishes, and `CalcPlayerScore` scores a planet with
the same owner at that population, for both its population points and its
resources. Planets that changed hands after production are scored as
before.

### North/South Minefield Immunity — fixed in 2.8

`utilgen.c`: `FIntersectCircleLine`; `turn.c`: `FTravelThroughMineFields`.
The intersection projection solves for `xI`, then derives `yI` by dividing by
`dx`. For a vertical route it instead sets `yI = ptL1.y`, so the perpendicular
projection collapses to the starting point. This can reject fields crossed
farther along a north/south route. The source supports a vertical intersection
bug, but does not justify a universal immunity when the starting point is
already inside a field. The list reports a JRC4 fix.

**2.8:** confirmed by `tests/unit/test_utilgen.cpp` (a vertical route through
a field's center found no intersection) and fixed: a vertical route's
closest point is level with the field's center (`yI = ptC.y`).

### East/West Speed Bump Minefield Immunity — not reproduced in 2.8

`turn.c`: `FTravelThroughMineFields`; `utilgen.c`: `FIntersectCircleLine`.
These contain route intersection, per-field-type safe speeds, hit rolls, and
movement truncation after a hit. The intersection code has a horizontal-route
calculation, and there is no obvious blanket horizontal speed-bump exemption.
The reported east/west-only defect is not yet isolated. The list reports a
JRC4 fix; do not equate this report with the vertical projection defect above.

**2.8:** `tests/unit/test_turn.cpp` sends a warp 9 fleet 81 ly east, west,
north and south through another player's speed bump field; it is stopped
in every direction. Whatever the report saw may have been the vertical
projection defect, fixed above, or something since changed.

### SS Pop Steal — fixed in 2.8

`turn3.c`: `SatisfyOrders`; `util.c`: `GetFleetScannerRange`;
`ship.c`: `ChgCargo`; `shipui.c`: `TransferStuff`.
Waypoint transport obtains theft permission from the scanner and sets
`fStealing`. In its load path, the colonist/fuel check merely sets `fDone = TRUE`
and then continues into cargo removal and loading; it does not reject the
colonist transfer from an enemy planet. This differs from the intended manual
transfer restrictions. The list reports a JRC4 fix and a caveat about zip orders
that include population loading.

**2.8:** confirmed by `tests/unit/test_turn3.cpp`: a freighter with a Robber
Baron scanner loaded 10 kT of colonists from an enemy homeworld by waypoint
order. The binary's string table has "attempted to shanghai colonists ...
The attempt was unsuccessful" and the matching fuel message, but never sends
them. Loading colonists or fuel while stealing now sends those messages and
loads nothing; stealing minerals is unchanged.

### [freepop] Hack — candidate; host validation is present

`ship.c`: `FEnumCalcJettison`, `ChgCargo`; `shipui.c`: `TransferStuff`;
`log.c`: `LogMakeValidXfer`, `FRunLogRecord` (cargo-transfer records);
`turn2.c`: `FQueueColonistDrop`, `DropColonists`.
Manual population on an uninhabited world is represented through pending drops
and transfer logs, rather than ordinary owned planetary population. This is the
path a forged client-side drop amount would attack. However, host log replay
tracks and consumes pending `COLDROP` amounts, and `ChgCargo` clamps withdrawals
against available cargo. A missing validation that reproduces the supplied
memory-editor exploit has not been identified. The report itself says the
exploit no longer appears to work in JRC4.

### Cheap Starbase — fixed in 2.8

`buildui.c`: `FCheckQueuedShip`, `SlotDlg`; `ship.c`: `CshQueued`,
`RemoveIshdefFromAllQueues`; `log.c`: `FRunLogRecord` (design changes);
`turn2.c`: `CBuildProdItem`; `produce.c`: `GetProductionCosts`.
Partial production stores a completion fraction (`PROD.pct`), and the next
build calculation applies it to the current design's cost. Queue-removal and
queued-design checks in `ship.c` require an existing starbase on the planet,
leaving the first base's partial work vulnerable to design edits. Host design
replacement checks existing design counts, not every partial queue investment.
This supports retaining cheap partial work when the design becomes expensive.
The delete-and-recreate UltraStation variant depends on builder-close timing
and remains unconfirmed.

**2.8:** confirmed by `tests/unit/test_log.cpp`: a starbase design half built
at a colony kept its 50% when the design was replaced. The host's replay
of a design change or deletion (`FRunLogRecord`) now clears the progress
of every queued item of that design on the player's planets, which also
covers the delete-and-recreate variant.

### Mineral Upload — fixed in 2.8

`ship.c`: `ChgCargo`; `shipui.c`: `TransferStuff`; `log.c`: `FRunLogRecord`;
`turn2.c`: `TransferToOthers`.
When the host replays a transfer to another player's fleet or planet,
`FRunLogRecord` removes the cargo from the source in its first pass and
delivers it in the second (its `StealCargo` path) through `ChgCargo`, which
caps receipt at the destination's free hold space. The undelivered
remainder is reported ("unable to transfer") but not refunded, so sending
minerals to a foreign fleet without room for them destroys them.

The deferred transfer list that `TransferToOthers` delivers (with its "the
remainder was lost in space" messages) is never filled: `FRunLogRecord`
only reaches the code that adds to it for a zero quantity, which it skips.
Transfers to other players are delivered during replay instead.

**2.8:** confirmed by `tests/unit/test_log.cpp`: 100 kT of ironium sent from
a homeworld to an AI ship with a 10 kT hold left the ship with 10 kT and
the planet 100 kT poorer. What doesn't fit now goes back to the source,
as the "unable to transfer" message says.

### Target List Overload — fixed in 2.8

`scan.c`: `ScannerWndProc`; `shipui.c`: `ClickInShipOrders`.
Both target-popup paths use `rgid[100]` and stop collecting entries at 100.
Objects beyond the popup limit cannot be chosen through those menus.
`scan.c`'s `FGetNextObjHere` provides a separate selection traversal, explaining
why viewing another fleet need not imply it can be selected as a popup target.

**2.8:** both popups list every fleet and thing at the location, and
`PopupMenu` accepts a choice past the hundredth item. This is client UI,
so there is no unit test; check it by right-clicking a location with more
than 100 fleets.

### Space Dock Armor Slot Buffer Overflow — fixed in 2.8

`util.c`: `UpdateShdefCost`; `parts.c`: armor and Space Dock definitions.
Armor-slot strength is first assigned to signed 16-bit `dpT`. With RS,
`dpT >>= 1` halves that already-truncated signed value before adding it to the
hull's armor. Superlatanium has enough strength for a large slot to overflow
that intermediate; the negative half then wraps when accumulated into hull
armor. The frozen `UpdateShdefCost` assembly confirms a signed `SAR` instruction.
This is integer overflow rather than an identified overwrite of a buffer.
The reported Space Dock/ISB combination supplies the large armor slot; ISB is
not an explicit condition in this arithmetic.

**2.8:** confirmed by `tests/unit/test_util.cpp`: an RS Space Dock with 24
Superlatanium had 51018 dp instead of 18250. `dpT` is now 32-bit.

### ISB Trumps IT Gate Scanning — fixed in 2.8

`save.c`: `SetVisPFPlanets`; `planet.c`: `StargateRangeFromLppl`;
`turn.c`: `FGenerateTurn` (starbase `lVisible` calculation).
IT gate scanning applies starbase visibility to squared gate range with
`(lRadius2 * lVis2) / 10000`. The multiplication uses a 32-bit intermediate
and can overflow before division for the reported 600/800ly ranges. ISB
cloaking makes `lVis2 < 10000`, activating this test. Unlimited-range gates
take the bypass path. Exact observed ranges still merit a scenario test, but
the range/visibility arithmetic explains why gate types behave differently.

**2.8:** the same product appears in all four cloaked-starbase checks
(`SetVisPFFleets`, two in `SetVisPFPlanets`, `SetVisPFThings`), so any
scanner range above about 463 ly could fail against a cloaked starbase, not
only gates. `tests/unit/test_save.cpp` showed a 600 ly penetrating scanner
100 ly away only obscuring a starbase with `lVisible` 9000 while seeing one
with 2500. The product is now 64-bit.

### Starbase Friendly Fire — fixed in 2.8 by the native repair

`battle.c`: `CplrBattle`; [WIN16-PARITY.md](WIN16-PARITY.md),
“Starbase attack mask index”.
In Win16, the starbase's attack-everyone and attack-one-player cases indexed
`rggrfAttack` with uninitialized `iplrCur`, allowing another player's mask or
memory beyond the array to be modified. The current `NATIVE` repair uses
`iplrStarbase`. Attack-mask propagation and reciprocal hostility remain in
`CplrBattle`, but the supplied precise highest/lowest-player friendly-fire
scenario has not been reproduced under the repaired code.

**2.8:** `tests/unit/test_battle.cpp` gives a starbase's default plan one
target player, with a friend of the owner and the target in orbit, for all
six ways to cast three players in those roles. The starbase attacks only
its target, and nobody attacks the friend or is attacked by it.

### Repair After Gating Loophole — fixed in 2.8

`ship2.c`: `FStargateJump`; `turn3.c`: `SatisfyOrders` (merge task);
`ship.c`: `Merge2Fleets`; `turn2.c`: `HealShips`; `turn.c`: `FGenerateTurn`.
Gating sets the traveling fleet's `fNoHeal`. WP1 merging precedes healing.
`Merge2Fleets` combines ships and damage into the destination fleet without
propagating the deleted source fleet's `fNoHeal`. `HealShips` tests the surviving
fleet's flag, so a stationary destination can repair the newly merged ships.

**2.8:** confirmed by `tests/unit/test_ship.cpp`: a damaged fleet marked
`fNoHeal` merged into another healed fully in `HealShips`. `Merge2Fleets`
now marks the surviving fleet `fNoHeal` when the merged fleet was.

### Mine Damage Dodge / Mine Damage Allocation — located

`turn.c`: `FTravelThroughMineFields`.
For fewer than five ships, the function calculates extra damage to meet the
minimum mine-hit damage. It walks design slots in ascending order and adds all
`dmgExtra` to the first eligible design, then clears it. Two single-engine
ships therefore place four shares on the first design and one on the second,
before shield reduction. Excess damage on a destroyed cheap design is not
redistributed; a tough first design can instead absorb it. Engine counts and
shield reduction affect actual results.

### Mine laying reports a new speed trap as an increase — fixed

`SatisfyOrders` kept the previous field type's notice when it enlarged a
standard field and then created a speed trap. Each mine type now selects its
notice independently. The test checks both notices and both field totals
when the same fleet lays two types of mines (#114).

### Exploding Minefield Dodge — fixed in 2.8

`turn2.c`: `ThingDecay`; `turn.c`: `FTravelThroughMineFields`.
`ThingDecay` clears fleet `fBombed` once, then processes detonating fields.
After calling the damage function it sets `fBombed` even if no damage occurred,
preventing later fields from hitting that fleet. The damage function excludes
the owner's Mini Mine Layer and Super Mine Layer hulls from its own explosions.
Consequently an immune encounter can consume the fleet's one explosion check.
The exact player-number ordering depends on the `lpThings` traversal order.

**2.8:** confirmed by `tests/unit/test_turn2.cpp`: a mine layer inside its
owner's detonating field and another player's took no damage. A fleet
immune to a detonation is no longer marked `fBombed`, so the next
detonating field still checks it. The same test found that any detonation
over a fleet crashed the native build (a NULL travel-distance read in
`FTravelThroughMineFields`), fixed separately.

### Colonization Module Check — fixed in 2.8

`turn3.c`: `SatisfyOrders` (colonize task); `ship2.c`: `FColonizer`;
`buildui.c`: `IDropPart`, `SlotDlg`.
The host colonization check tests a slot's `grhst` and `iItem` against the two
colonization modules without checking `cItem > 0`. An empty slot retaining its
module identity can therefore qualify. `FColonizer` is a separate hull-based
classification and is not proof that the host requires an installed module.

**2.8:** confirmed by `tests/unit/test_turn3.cpp`: a copy of the colony ship
with its module count set to 0 still colonized. The check now requires
`cItem > 0`.

### Simultaneous colonization casualties depend on seat order — fixed

`turn2.cpp`: `DropColonists` now includes every losing force when finding the
runner-up. Previously, a force could become runner-up only when a later force
overtook it for first place. The runner-up's combat strength determines the
winner's casualties. Tied strongest forces still leave no survivors (#119).

## Coding bugs

### Race File Corruption — fixed in 2.8

`raceui.c`: `RaceWizardDlg1`, `FSaveRace`; `race.c`: `IRaceChecksum`,
`FWasRaceFile` (race load check); `save.c`: `WriteRtPlr`; `file.c`: `ReadRtPlr`.
`IRaceChecksum` XORs the whole in-memory name buffers, including bytes
after the terminator. `RaceWizardDlg1`'s OK path reads the names with
`GetDlgItemText` without clearing the buffers (its radio-button path does
clear them), so a name shorter than the one it replaces leaves stale bytes
that are checksummed but not saved. `ReadRtPlr` zeroes the record on load,
and the checksum no longer matches. Only a save where the old name was
longer at the same position is affected. TotalHost rejects these files and
can rewrite their checksum; see [TOTALHOST.md](TOTALHOST.md).

**2.8:** confirmed by `tests/unit/test_race.cpp`: a race saved after "Bos"
was written over "Longnames" failed `FWasRaceFile`. `IRaceChecksum` now
checksums a copy with the names zeroed after their terminators, as
`ReadRtPlr` restores them. Files with a bad checksum still fail to load.

### Random Race — fixed in 2.8

`raceui.c`: `RaceWizardDlg1`, `RaceCreationWizard`; `create.c`: `GenerateWorld`,
`InitNewGamePlr`; `save.c`: `WriteRtPlr`.
The wizard selects predefined race templates, including Random, and stores
the resulting player data. `GenerateWorld` calls `CreateRandomRace` when
`ibitRaceAIPlayer` is set. Template/flag persistence is the relevant path, but
the reported failure to clear the random setting after deselection has not
been demonstrated. The supplied report also notes a failed reproduction.

**2.8:** confirmed by `tests/unit/test_race.cpp`. The Random template is
only `ibitRaceAIPlayer`. Leaving the wizard's first page copies the chosen
template into the race, but with Custom chosen it keeps the race being
edited, so a race that had been Random kept the bit through every later
page and was still replaced at game creation. Custom now clears the bit.

### 32k Ship Limit Per Fleet — fixed in 2.8

`structs.h`: `FLEET.rgcsh` (`int16_t[16]`); `ship.c`: `Merge2Fleets`,
`FleetTransferCargoBalance`; `ship2ui.c`: `MergeFleetsDlg`;
`turn3.c`: `SatisfyOrders` (merge task); `log.c`: `FRunLogRecord` (merge records).
`Merge2Fleets` adds ship counts directly into signed 16-bit elements without
a 32767 limit check. Counts crossing that boundary become negative, while many
generation loops only process positive counts. This locates the overflow;
the distinct manual-versus-waypoint recovery/loss outcomes require reproduction.
Other stated limits are represented by the 512-fleet checks, 16 ship-design
and 10 base-design slots, and battle token admission described above.
Minefield allocation allows 512 IDs per player (#121).

**2.8:** confirmed by `tests/unit/test_ship.cpp`. A waypoint merge of 32000
and 1000 ships of a design left -32536, and merging all fleets at a
location (`FFleetMergeAll`, the client's Merge and its log replay) clamped
the count to 32766 and lost the rest. `Merge2Fleets` now moves only the
ships that fit and leaves the others in their fleet; `FFleetMergeAll`
leaves out a fleet whose ships wouldn't fit. Moving ships between two
fleets in the client's transfer dialog was not changed.

### A wormhole prevents allocation of the last minefield slot — fixed

`LpthNew` rejected minefield ID 511 when a wormhole followed the first 511
fields in the object list. It now checks whether the candidate ID is
occupied before enforcing the nine-bit limit. The test checks that ID 511
is available with or without a wormhole and that a full set rejects another
field (#121).

### Race File Name Overrun — fixed in 2.9

`race.c`: `FWasRaceFile`; `create.c`: `GenNewGameFromFile`.
`FWasRaceFile` copies the race file's whole path into `szRaceFile`, a
16-byte buffer the race dialogs fill with a file name. Creating a universe
from a definition file (`-a`) names each race by path, so the copy runs
over the globals after it (`szPassLast`, the `-p` password, and the message
buffer in the 2.8 build). Nothing read them before they were set again, so
results did not change; a hardened `strcpy` (macOS) stops the program.

**2.9:** found running `stars-host -a` on macOS. `FWasRaceFile` keeps only
the file name, cut to fit at a complete UTF-8 boundary, as the race dialogs
store it. UI storage retains the full native suggestion after direct race loads.

### AR Starter Colonies — candidate

`turn3.c`: `SatisfyOrders` (AR colonization/base setup); `turn2.c`: `Produce`,
`CBuildProdItem`, `FBuildObject`; `produce.c`: `FinishProduction`,
`GetProductionCosts`; `produceui.c`: `ChangeProduction`.
These create and process the initial base and production queue, and implement
queue clearing. `Produce` distinguishes an absent queue from a nonempty one
and calculates research allocation while walking production. A completed
starter-base entry blocking surplus research is the reported failure to trace;
the exact persistent queue entry has not been confirmed.

### Failing to Close to Range 2 with Sappers and R2 Beams — candidate

`battle.c`: `DxyMoveTokTo`, `DzMoveRangeToConsider`, `ScoreGuessBattleDamage`,
`ScoreFromGiveAndTakeAndTactic`, `DpFromPtokBrcToBrc`.
Movement scores candidate positions using estimated outgoing/incoming damage.
`DpFromPtokBrcToBrc` caps sapper damage at the target's remaining shields and
combines it with other weapons' estimates. This is the relevant interaction
for a range-3 sapper score to flatten before range-2 beams become attractive.
The exact threshold and tie handling responsible for the reported refusal
to close have not been demonstrated.

### Font Problems on Non-English Windows — located configuration path

`init.c`: `ReadIniSettings`, `FCreateFonts`; `reportui.c`: `DrawScoreReport`;
`utilgenui.c`: `DiaganolTextOut`.
Font selection comes from INI settings and Windows font creation; score labels
use the rotated-text rendering path. A missing/localized face or substituted
font can change the labels' orientation and layout. Exact locale-specific
failures require running that Windows/font configuration.

### Netscape Email Attachment Corruption — external

No Netscape/MIME attachment handling is implemented in this repository.
`file.c`'s `FLoadGame`/`ReadRt` and `log.c`'s `FLoadLogFile` consume the binary
files after delivery and can encounter the corruption. The reported mail
client's text conversion happens outside Stars!; there is no game-source
function to identify as its cause.

### "Stuck" Bug — fixed in 2.8

`turn.c`: `MoveFleets`.
Fleet pursuit uses `lpflNext` to reference the target and makes multiple passes
using `fDone`, `dMoveLeft` and `dMoveUsed`. On reaching a pursued target during
a later pass, the pursuer sets `lpfl->lpflNext->fDone = TRUE`: it marks the
target done, even if that target has its own unfinished pursuit. This is the
mechanism by which an earlier-processed secondary pursuer can stop its main
pursuer. The reported ID ordering and own-race restriction need a scenario
test before being treated as universal constraints.

**2.8:** confirmed by `tests/unit/test_turn.cpp`: with A chasing B and B
chasing C, all starting together, B never left the start. A pursuer that
catches a fleet still on its own pursuit now keeps following it with the
rest of its move, and the caught fleet finishes its pursuit.

### WP0 Pop Reload Ignored — candidate

`ship.c`: `FEnumCalcJettison`; `shipui.c`: `TransferStuff`, `ClickInShipOrders`;
`log.c`: `LogMakeValidXfer`, `FRunLogRecord`;
`turn2.c`: `FQueueColonistDrop`, `DropColonists`;
`turn3.c`: `SatisfyOrders` (colonize task).
Manual unloading/reloading over an uninhabited planet uses pending population
drops and cargo log consolidation, while colonization is a waypoint task.
Host replay adjusts pending drops, then colonization consumes the fleet.
These are the paths to compare when the client reload is omitted from the
submitted log; the exact order-dependent omission is not yet isolated.

### Crash Stars Bug — unresolved

The supplied fleet-1/player-1/final-player/base-slot-10 setup does not yet map
to a proven invalid access. Candidate paths are `battle.c`'s `CplrBattle`,
`InitializeBoard`, `LpshdefFromTok`, `KillShips`, and `FDamageTok`, and
`turn.c`'s `FTravelThroughMineFields`, which remove ships and resolve base
designs during damage processing. Base tokens use ship-design indices offset
by 16 and resolve into ten-entry base arrays. This is an investigation starting
point, not an assertion that any particular function causes the reported crash.
The native attack-mask repair above is a separate known corruption site.

### Shields Displayed Incorrectly in VCR — candidate; owner handling exists

`vcr.c`: `SetVCRBoard`, `GetVCRStats`, `DrawVCR`; `battle.c`: `RegenShield`,
`LpshdefFromTok`; `util.c`: `DpShieldOfShdef`.
Playback subtracts logged shield damage and regenerates shields between rounds.
`RegenShield` calls `DpShieldOfShdef` with the token owner's `iplr`, and initial
tokens are restored from the recorded battle, so the blanket claim that all
playback shield values use the viewer's RS setting is not established here.
The differing later-round displays need reproduction and inspection of the
foreign-design/display path. Combat damage calculations are a separate path.

## Cosmetic bugs

### Battle VCR Point of View — candidate, overlaps the shield report

`vcr.c`: `VCRDlg`, `DrawVCR`, `GetVCRStats`; `buildui.c`: `DrawBuildSelHull`;
`util.c`: `UpdateShdefCost`, `GetFleetScannerRange`;
`ship2.c`: `PctCloakFromLpfl`; `popup.c`: `DrawPopup`.
The VCR opens ship-design inspection for its focused token. Several shared
design/stat calculations depend on global `idPlayer` (notably
`UpdateShdefCost` for RS armor), whereas fleet scanner and cloak calculations
also have owner-aware paths. These are the places to check for the reported
viewer-dependent RS armor/shields, SS cloaking and JOAT scanner displays.
The complete set of misleading values and the exact viewer-context handoff
have not been confirmed; this report does not imply combat itself uses the
viewer race's traits for foreign ships.

## Native SDL title encoding

Native creation and `WM_SETTEXT` previously passed CP1252 strings directly to
SDL's UTF-8 title API. The inspector's Euro-sign title exposed an X11 conversion
failure and two leaked text-property allocations. Main now uses UTF-8 for both
stored/returned text and SDL native titles, validating creation and title
changes. Scanner JSON export also validates and preserves the same bytes,
without the old CP1252 mapping. Tests cover title changes, Unicode snapshot
names, JSON escaping and malformed text rejection.

## Ship-design clone name bounds — fixed on develop

`MakeNewName` inspected the three bytes before a trailing terminator without
first checking the name length. Cloning an empty name, `)` or `1)` could read
before `HUL.szClass`. The actual sanitizer-built UI test reproduces a one-byte
stack-field underflow on the empty name. Its new fixed 32-byte view also stops
an unterminated field from reaching the pixel-fitting helper. Suffix recognition
uses ASCII digit bounds; valid UTF-8 continuation bytes never enter `isdigit`.
The existing ` (2)` append, single-digit stepping (including `9` to `0`), screen
fitting and saved field width remain. Native checkpoints are unchanged; this
does not change turn generation.
