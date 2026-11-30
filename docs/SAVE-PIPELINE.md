# Save pipeline and interchangeable formats

Implementation notes, 2026-11-16. Binary 2.85 remains the default. JSON schema 2 and CBOR
are explicit alternatives over the same owned documents, described in
[ADR 0003](adr/0003-interchangeable-save-formats.md). Fixed binary layouts and
UTF-8 byte limits from [ADR 0002](adr/0002-utf8-application-text.md) remain intact.
The existing binary/replay specification is [S01](../spec/S01-game-file-formats.md).

## Host state and player turns

[`FWriteDataFile`](../src/core/save.cpp) coordinates these operations in their
existing order:

1. `PrepareDataFile` selects host/player visibility, updates generated-turn
   patrol and tracking orders, retires empty fleets, and marks players/planets
   revealed by messages. It performs no record/file I/O. Visibility can consume
   gameplay RNG and preparation can emit messages; it is not a pure query or an
   operation that can safely be repeated merely to retry output.
2. Select the destination, append if requested and possible, otherwise create
   it. Creation/appending still writes a BOF and establishes the XOR stream.
   BOF salt creation also consumes randomness, so it stays after preparation.
3. `WriteBattles` visits eligible replays in order. For each replay,
   `PrepareBattleForSave` reveals its participants, designs, surviving fleets
   and planet; `WriteBattleRecords` then writes its binary chunks. Disclosure
   stays per replay, after opening, rather than moving all reveals ahead of
   file I/O. A failed replay write therefore does not reveal later replays.
4. `FWriteDataFileRecords` emits players, password metadata, messages, planets
   and production queues, ship designs, fleets/orders, starbase designs, scores,
   things, battle plans and EOF, in their established order.
5. Close on success, report failure through the existing path, and restore
   host visibility on the normal success/failure return paths.

The record writer uses copies for save-specific disclosure:

- `PlrForDataFile` retains the Claim Adjuster habitat-only full-record rule.
- `PlForDataFile` represents an obscured planet without a starbase, leaving the
  live planet unchanged even when the record write throws. Previously an
  exception could bypass restoration of the temporarily modified live planet.
- `FIncludeThingInDataFile` is shared by counting and emission, and
  `ThForDataFile` removes other players' discovery/travel masks and the Mystery
  Trader's cargo from player output. Host output retains those fields.

These temporary gameplay copies still contain undisclosed fields and borrowed
pointers. The owned document boundary described below captures only the fields
actually emitted by the codecs. JSON must use that boundary, never dump the
live `PLANET`/`FLEET` structures.

## Orders and history

[`FWriteLogFile`](../src/core/log.cpp) first validates and owns its filename,
then calls `PrepareLogFile` to capture changed production-template settings in
the command log. That preparation can set dirty state and invoke presentation
callbacks, so filename ownership remains ahead of it.

After creation, `WriteLogFileRecords` emits the header, recorded commands in
sequence, outgoing messages and EOF. The coordinator owns closing, failure
handling, clearing dirty state and setting the turn-number-write flag. A failed
write does not acknowledge the commands as saved. Command encoding and replay
through `FRunLogFile`/`FRunLogRecord` are unchanged.

History shares `FWriteHistoryRecords` between its existing coordinator and
owned capture. Race and universe producers use the same format-selection
boundary as host, turn, orders and history files. Game-family members participate
in recoverable transactions; race designs retain single-file publication. JSON and
CBOR stage the encoded document before individual-file publication. Turn
generation now pairs disk recovery with an in-memory checkpoint; ordinary editing
and standalone save preparation do not acquire a simulation checkpoint.

## Owned documents and the binary adapter

[`savedocument.h`](../src/core/savedocument.h) defines `SAVEDOCUMENT`: ordered
`SAVESEGMENT` values, each with a file-role/version header and ordered
`SAVERECORD` values. Records own all strings, arrays and payloads. Copying or
moving a document never retains pointers into game heaps. EOF records and
separate headers preserve appended turn segments, including each segment's salt.

The record body is a tagged variant. Players, designs, planets, fleets,
production queues, waypoints, battle plans, scores, things, names, history/log
headers and simple research/password commands have typed representations.
Optional detail distinguishes unavailable information from disclosed zeroes.
A player record with no detailed prefix contains no private technology or
password; a minimally observed planet has no environment, cargo or improvement
values. An undiscovered opponent can be absent entirely. Existing disclosure
rules, including the Claim Adjuster exception, remain authoritative.

The model intentionally retains binary-specific details needed for exact
round trips: compression choice, width masks, flags, and some packed scalar
fields. Full player prefixes reuse pointer-free `PLAYER` values; names and
relations are separately owned, and only the fixed prefix is encoded.
`SAVEEXTENDED` owns schema-checked named fields for commands, messages, complete
battle replays, AI history and universe metadata. `savefields.cpp` is the shared
bidirectional definition: signed ranges, bit widths, conditional fields and
array lengths are enforced identically for binary decoding and JSON input.
Waypoint task data distinguishes transport, mine-laying, patrol and gifts.
Battle and AI continuation chunks become complete logical arrays, with original
chunk lengths retained separately. Universe star packs are owned by their segment.

`SAVELEGACY285` remains a binary compatibility escape hatch for unsupported or
noncanonical records. A modeled decode is accepted only when re-encoding matches
all input bytes. JSON refuses an unmodeled payload rather than hiding binary
blobs in a purported text representation. AI history needs its owner's AI type;
standalone conversion resolves it from a companion turn/host file or accepts an
explicit `--ai-type=0..5`. JSON carries the layout kind itself.

| Entry point | Responsibility |
| --- | --- |
| `CaptureDataSave` | Prepare and capture a host or player snapshot; restore host visibility on exit. |
| `CaptureOrdersSave` | Prepare templates and copy the ordered command stream and outgoing messages. |
| `CaptureHistorySave` | Copy historical observations, dates, designs, filters, scores and AI chunks. |
| `ReadBinarySaveDocument` | Read an existing 2.85 file into owned segments without loading a game. |
| `WriteBinarySaveDocument` | Validate and emit a document to an already-open binary stream. |
| `FWriteBinarySaveDocument` | Low-level direct binary output; validate before creating the destination. |
| `ReadSaveDocument` | Detect binary/JSON/CBOR content and return an owned document. |
| `JsonFromSaveDocument` / `SaveDocumentFromJson` | Serialize schema 2 / validate JSON schemas 1 and 2 without opening files. |
| `CborFromSaveDocument` / `SaveDocumentFromCbor` | Encode/decode the same schema as tagged CBOR. |
| `FWriteSaveDocument` | Select binary, JSON or CBOR, stage, sync and atomically replace one destination. |

Capture uses scoped, thread-local `RecordIO` interception and does no file I/O.
Nested capture and exception exits restore the previous scope. Preparation and
BOF creation can mutate the game and consume RNG **once**; writing the returned
document repeats neither. Capture does not acknowledge orders as saved or clear
dirty state. Callers must complete their publication policy before doing so.

The existing streaming coordinators continue opening, disclosing, writing and
closing in their established order. `WriteRt` now captures an owned record and
passes it to the shared binary adapter. This exercises the new models in normal
saves while retaining per-record failure timing; coordinators do not silently
switch to preparing an entire document before opening the destination.

Binary framing and XOR remain in `WriteBinarySaveRecord`. Emission uses the
stored salt and does not consult live planets, fleets, designs or orders. It
still uses the application's file handle, file cipher state and text codec.
File helpers reject an already-open application stream. The reader validates
framing, version, segment consistency and EOF placement; it preserves opaque
payloads and is **not** a semantic game-file validator. Existing game loaders
continue validating and applying gameplay data.

Complete-document output rejects inconsistent body/tag combinations and
unrepresentable lengths. The low-level binary helper retains direct-write
semantics. The format-selecting `FWriteSaveDocument` stages either representation
beside its destination, preserves existing permissions, syncs and replaces it.
A failure before replacement leaves the destination intact; a directory-sync
failure after replacement cannot promise rollback.

## JSON schemas and validation

The root has `format: "sdl-stars"`, integer `schemaVersion: 1`, and `segments`.
Each segment has a named `header` and ordered `records`; universe segments also
have `stars` containing `dx`, `y` and `nameId`. Each record contains `type` and
`data`. Grouped battle/AI records can retain `binaryChunks`. Named data fields
represent values, not memory layouts or native pointers.

All currently emitted record families have models. Flags, binary width masks,
compression choices, reserved values and some lengths remain explicit so that
binary → JSON → binary preserves exact bytes, including ciphertext. This schema
is an interchange representation, not yet a minimal hand-authoring format.
The writer uses deterministic field ordering and UTF-8 text. Unknown schema
versions, record types and fields fail explicitly. Version 1 remains readable.
New output uses version 2, described below.

The parser rejects duplicate keys, malformed UTF-8/Unicode escapes, integer
overflow, noninteger numbers, inconsistent array sizes, missing conditional
fields and trailing content. Input/output is bounded to 64 MiB, nesting to 64
levels, and parsed values to two million. Record schemas enforce storage ranges;
document checks enforce envelopes, EOF placement, chunk lengths, player IDs,
duplicate snapshot identities, known hulls and host route references. Normal
game loaders still apply gameplay-specific validation; these structural checks
are not a replacement for all game rules.

## Editable schema 2 and CBOR

Version 2 retains the same root, segments and record types. Record `data` omits
counts and representation details that can be derived: design slot counts,
battle token/kill counts and lengths, AI history lengths/counts, message-filter
byte counts, ship/damage/transfer masks, message parameter widths, mineral/cargo
widths, string compression choices and universe name padding. Partial production
commands derive their byte length from the supplied prefix; their meaningful
production counts remain explicit.

Each record may have an `encoding` object containing original values keyed by
field paths. These hints are optional. Compatible masks, widths, compression and
padding preserve byte-exact conversion; edits automatically grow widths and
recalculate counts/lengths. Changed battle/AI lengths regenerate continuation
chunks. Unknown hint paths and unknown data fields fail validation. Gameplay
flags, disclosure levels, player totals and order counts remain explicit where
silently inferring them could change meaning.

CBOR uses the **same schema 2 value tree**, encoded according to
[RFC 8949](https://www.rfc-editor.org/rfc/rfc8949.html), with self-description tag
55799 (`d9 d9 f7`) for content detection. The supported profile has definite-length
text-keyed maps, arrays, UTF-8 strings, signed 64-bit integers, booleans and null.
It rejects floats, byte strings, other tags, indefinite lengths, duplicate keys
and trailing bytes. It shares the JSON size/depth limits. CBOR is a compact
storage representation; JSON remains the editable representation.

## Recoverable family transactions

`NATIVEFAMILY` in `src/platform/filefamily.cpp` holds a cross-process family lock
and a durable undo journal under `save-transactions/<basename>/transaction`.
Before writing, it copies the existing `.xy`, `.hst`, `.mN`, `.xN` and `.hN`
files and matching members in `backup`, `backupN` and `backup.NNN` directories.
Other families and unrelated sidecars are excluded. The ready marker is written
only after the snapshot is synced. Successful publication syncs the resulting
members and marks the transaction committed before removing the journal.

An unsuccessful save restores the previous family, including deleted files and
backups, and removes newly created members. The next cooperating opener recovers
an interrupted process before reading any family members. Rollback is idempotent;
an interrupted rollback retains its snapshot until restoration is complete.
Nested writers share the outer transaction; an unsuccessful nested writer prevents
its commit. A competing process fails cleanly while the family is locked.
Failed new-game creation or host generation stops the command batch with exit status 2; successful
turns retain the existing exit status 1. The desktop stops automatic repetition
and reloads the restored player turn.

New-game creation and turn generation each use one outer transaction. Normal
player saving uses `FWritePlayerFiles` to commit orders and history together and
retains dirty state if either fails. Individual streaming saves and explicit
conversions also transact their destination family. Loaders and inspection take
the same lock; inspection returns a stable image. Game export and library copying
hold the source lock and do not copy transaction-control directories.

These guarantees apply to cooperating application readers/writers. The ordinary
flat filenames are retained for existing tools: an external tool that ignores
the lock can observe intermediate files. This is recoverable multi-file saving,
not a filesystem primitive that atomically replaces several directory entries.
It does not roll back simulation state or its RNG in memory. After failed turn
generation, reload the restored host state before retrying. Durability ultimately
depends on the filesystem honoring sync and rename operations.

## Selecting and converting formats

The desktop and host accept `--save-format=json`, `--save-format=cbor` or
`--save-format=binary`. Binary is the default when no preference is configured.
File-family extensions remain
`.xy`, `.hst`, `.mN`, `.xN`, `.hN` and `.rN`; readers detect the contents.

The desktop's **File → Save Format** menu persists `binary`, `json` or `cbor`
in `[Files] SaveFormat` in `stars.ini`. The host reads it with `--ini stars.ini`.
`--save-format=binary|json|cbor` overrides the preference for that invocation.
Changing the preference affects subsequent writes and does not batch-convert
existing files.

```sh
stars-host --save-format=json -s12345 -a game.def
stars-host --save-format=json -g10 game.hst
stars-host --save-format=binary -g game.hst
stars-host --convert-save game.hst game.json --save-format=json
stars-host --convert-save game.json game.cbor --save-format=cbor
stars-host --convert-save game.cbor restored.hst --save-format=binary
```

Conversion reads the complete source before publishing the destination, so the
same input/output path is supported. It does not regenerate BOF salts or consume
gameplay RNG. The converter accepts current 2.85 binary files; older race imports
remain the race importer's responsibility. Unsupported legacy game files remain
unsupported.

JSON/CBOR input is validated into owned records and universe coordinates. A
record cursor applies one payload at a time through the existing gameplay
loaders, preserving their disclosure and replay rules without constructing a
framed/encrypted binary image. Chunked AI and battle records expose their original
continuation boundaries. Logical offsets support existing rewind, last-EOF,
header marking and appended-turn operations; seeks into a record are rejected.
Embedded binary order replay keeps its separate bounded memory cursor.

Structured output accumulates owned records, then normalizes and validates the
complete document at explicit close before encoding and durable staging. It does
not open a temporary binary stream. A failed/incomplete write is not acknowledged
as saved. Read/write streams retain the original source handle and sharing policy
until the replacement boundary. The original handle is released
immediately before rename for Windows compatibility; this is not a cross-process
compare-and-swap transaction.

Managed-library inspection retains an isolated binary-envelope adapter for
listing, import, race inspection and generated-file verification. This supports
the independent binary inspector; gameplay loading does not use that adapter. Existing binary inspection remains
available independently of the game library.

A mixed family can contain all three formats. New writes follow the selected format;
marking or appending an existing JSON/CBOR file preserves its format. A full family
conversion requires converting each member. Each conversion is transactional; runtime multi-file operations use the outer
transactions described above.

## Evidence

[`test_save.cpp`](../tests/unit/test_save.cpp) covers:

- Capture without file operations, followed by game destruction and identical
  binary output; repeated writes leave gameplay RNG unchanged.
- Host and player snapshots loading through the production readers; history
  retaining observation dates and captured orders replaying in sequence.
- Exact read/write round trips, including real appended turn files.
- Typed main records, omitted private fields, independent copies, moved
  documents, owned compatibility bytes and nested/failed capture restoration.
- Invalid version/body/length rejection before destination truncation and a
  missing EOF returning no partial document.
- Existing preparation, generated-order changes, obscured-planet failure
  behavior, per-battle disclosure and orders acknowledgement checks.

Existing golden tests also cover UTF-8 limits, exact encrypted records, cipher
seed consumption and battle continuation boundaries. Full native and host
regressions compare saved files and subsequent turns with the unchanged baseline.

Additional tests cover partial human production-template commands, raw and
compressed player messages, injected writer failure without acknowledging orders,
JSON Unicode and parser rejection, anonymous image
inspection, AI history, full game creation and turn generation, appended JSON
turns, failed publication preserving a good destination, and switching back to
binary while retaining JSON companions.

[`save_formats.py`](../tests/scaffold/save_formats.py) supplies repeatable corpus
round trips and JSON/CBOR-backed executions of the existing full regression suite.
See [the regression guide](../tests/scaffold/REGRESSION.md#interchangeable-save-formats).
Verified on macOS with the SDL Debug and headless Release builds:

| Check | Result |
| --- | --- |
| Desktop units | 18 programs passed, including 39 save tests |
| Host checks | 35 passed |
| SDL tutorial checkpoint | Passed |
| Independent file-inspection contract | Passed |
| Native binary regression | 519 matches; 31 unused-storage warning comparisons |
| Host binary regression | 519 matches; 25 unused-storage warning comparisons |
| JSON gameplay regression | 519 matches; 25 unused-storage warning comparisons |
| CBOR gameplay regression | 519 matches; 25 unused-storage warning comparisons |
| Binary → JSON → CBOR → binary corpus | 655 byte-exact matches in both representations; zero failures |
| Family fault tests | Rollback, nested failure, locking, process interruption and failed turn retry passed |
| Preference and export workflow | Passed |

All four regression runs had zero differences/errors and no skipped reference
inputs. Final reports are in `dist/scaffold/regression/followups-*-comparison.json`
and `save-followups-complete-roundtrips.json`. No new compiler warnings were emitted.
Frozen original fixtures and the native baseline are unchanged. Windows and
Linux execution were not performed locally.

## In-memory turn recovery

`APPGAMEVALUES` contains copyable session values, including RNG, counts, selection,
batch state and heap roots. `APPGAMESTATE` owns open streams and family transactions
separately. `NATIVEGAMECHECKPOINT` captures values and every initialized arena byte
before `FGenerateTurn` destroys/reloads the current game.

While the checkpoint is active, freeing an original block defers its release.
Growing one allocates a replacement and retains its old address. On failure the
family transaction first restores disk files; the checkpoint then closes pending
streams, frees working allocations, restores original arena bytes and moves back
session values. Rollback allocates nothing. Successful family commit also commits
the memory checkpoint and releases retired originals. No serialized native
pointers or disk record layouts change. Peak memory during generation includes
one snapshot of the pre-turn heaps and any original blocks retained after growth.

Tests force a late host publication failure for binary, JSON and CBOR, compare
heap bytes, roots, game state and both RNG streams, and retry immediately. A
separate allocator test covers original-block growth, deferred freeing, new
blocks, rollback and commit. The checkpoint restores simulation state, not native
windows closed during hosting; desktop callers retain their normal view-opening
workflow. External editors still need to close a game or honor its lock.

The two remaining implementation items—direct document gameplay loading and
in-memory recovery after failed turn generation—are implemented. Windows and
Linux qualification remain separate from local macOS verification.

### Direct loading and rollback verification (2026-11-16)

- macOS SDL Debug and headless Release builds passed without new warnings.
- All 35 host checks and 25 selected desktop checks passed, including all 41 save
  cases, the tutorial smoke checkpoint, file workflow and UI resource contract.
- Final native, host, JSON and CBOR regressions each matched all 519 checkpoints,
  with zero differences/errors and no skipped reference inputs. Native reported
  33 unused-storage warnings; the other three reported 25 each. Baselines stayed
  unchanged. Reports: `dist/scaffold/regression/final-direct-*-comparison.json`.
- Both structured formats preserved all 655 corpus files exactly when converted
  back to binary: `dist/scaffold/regression/direct-roundtrips.json`.
- Windows and Linux execution are left for separate qualification.
