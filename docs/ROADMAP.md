# Roadmap

The hosted-game workflow exercises generation of missing player turns after a host-only import (#83).

The [C++ control layer](CPP-CONTROLS.md) now supports standard controls, custom
game controls and parent-owned event routing. Battle-plan dialogs, production
list drawing and the technology browser use it. The [controls goal](CPP-CONTROLS-GOAL.md)
adds labels, containers, radio groups, numeric input, scrolling, tabs and nested
stack/grid layouts. The battle-plan name dialog uses automatic layout and the
planet pane uses the scrolling container. Battle Lab adoption remains with its
concurrent owner; broader screen migration is separate follow-up work.

Runtime bitfield removal now covers 246 fields in 27 game/UI structures.
Boolean flags and ordinary unsigned values have explicit original-range checks;
file codecs retain their existing record sizes. Frozen field contracts, catalog
images, queue-layout witnesses and large-planet-array rollback tests cover the
migration. The 106 storage-dependent bitfields and pre-existing packed-word
accessors remain a separate follow-up; see
[the validation guide](../tests/unit/README.md#bitfield-removal-checkpoint).

The [save pipeline](SAVE-PIPELINE.md) now separates pre-output visibility and
generated-order preparation from data-file orchestration, per-battle disclosure
from replay framing, and orders-template preparation from command emission.
Disclosure copies prevent failed obscured-planet writes from leaving the live
starbase hidden. Owned documents now capture host/player state, orders and
history, and can read/write format 2.85 independently of live game storage.
Commands, messages, complete battle replays, AI history, races and universe
files now have semantic models. Editable JSON schema 2, CBOR and binary 2.85 share
those models, with explicit format selection, automatic input detection and
recoverable family transactions covering normal saves, generation and backups.
Managed-library inspection accepts all three formats. The desktop persists its
format preference, JSON derives encoding bookkeeping, and schema 1 remains
readable. Binary remains the default and its layout and gameplay are unchanged.

The [Battle Lab](BATTLE-LAB.md) now has a visual fleet grid and a roster of up
to 16 players with teams. Restricted ship design, resource budgets, seeded
battles and VCR replay use the production combat engine. Adding and editing
ships reuses the game's designer. A persistent JSON library stores independent
ship designs and named battle setups using the shared JSON and native file
services. Fleet generation now previews up to three armed designs with size,
combat style, hull mix and economy choices; it respects race, technology, budget
and battle/replay capacity. Repeatable batches now snapshot inputs and run a
bounded seed schedule, report survivor/resource-loss distributions and replay
individual trials. Fleet programs and design overrides use ordered conditions
and native combat actions, with per-round decision traces. Ladder, function-block
and text editors share the same validated rule model, including AND/OR/NOT,
enemy range, weapon reach, explicit states and round timers. Schema 3 reads
versions 1/2 and adds named independent programs plus paired A/B reports with
input snapshots, stop/resume, readable export and build-checked replay.
Decisions appear beside the VCR with rule highlighting and state observations.
The [programmable tactics goal](BATTLE-LAB-GOAL.md) records all five increments
and their verification. Arbitrary block wiring and normal-game integration
remain separate work; normal games retain their existing battle orders.
Multiline edit painting now synchronizes scrollbar ranges without invalidating
itself, avoiding repaint loops that starved timers and stale text-view frames.
The component palette now preserves its recessed border during immediate
selection/focus redraws. Right-clicking a component icon or label opens the
production part-information panel, including in the workbench; scrolled rows
are hit-tested by their displayed rectangles and blank space is ignored.
Mouse tracking now dispatches pending paints so dirty child scrollbars cannot
block the designer's drag preview. The headless test checks the presented
preview during a held drag and the scrollbar in the first submitted frame at
1x and simulated Retina 2x. Initial display now invalidates and paints the full
visible control tree, including nested scrollbars. A headless pixel regression
reproduces a black scrollbar when initialization cleared its paint request and
verifies that first exposure repaints it. Native macOS visual confirmation of
the reported case remains outstanding. Designer drags now use a temporary child
above the palette instead of copying pixels into the dialog background. Tests
wait for capture and presented frames, check both palette and open-area overlap
at 1x/2x, and check preview removal after the drop.
List wheel scrolling now retains fractional input and moves by pixels, with
matching paint, hit-test and drag-preview coordinates for partially visible
component rows. Tall tiles use text-list scroll speed. Automated SDL event and
pixel checks cover the change.
Desktop feedback confirms smooth Magic Mouse movement. The SDL input wrapper
now also preserves natural-scrolling deltas instead of reversing them again;
regressions cover both axes and the resulting partial-row list movement.
The designer now focuses its component list on opening; its movement labels
and the VCR share UTF-8 fraction strings accepted by the typed formatter.
Cocoa modal sessions preserve the window's previous level. A native designer
test checks the normal window level; screenshot-preview ordering still needs
interactive macOS confirmation.

Owned libraries now expose [C++20 named modules](CPP-MODULES.md). Production
C++, generated tables and ordinary consumers import them while the AppKit/SDK
bridges and independent layout probes retain textual declarations. Module
interfaces preserve C++ linkage and the existing record layouts. CMake requires
module-capable compilers and Ninja; this is a behavior-neutral migration.

The five macOS compatibility failures reproduced during module qualification
are fixed: `TrackMenu` retains command IDs, `FCompatModalInputTarget` accepts
modal-owned combo popups, and `FExportLibraryOrders` keeps the complete chooser
filter. Popup, Continue, designer, new-game and file-workflow tests now pass.
A direct SDL modal-input test covers owned popups and blocked outside input;
the file-workflow harness fails promptly on unexpected message boxes. Desktop
resource inventory coverage now includes macOS and Windows SDL, with 37 dialogs
and 331 controls after printing removal. These fixes do not change host results.

The [C++ library organization plan](LIBRARIES.md) gives the desktop UI a
production library and centralizes desktop linking while retaining the
SDL-free core/host and existing platform libraries. This is a behavior-neutral
build reorganization. The second pass makes game, desktop and resource header
dependencies explicit and checks that core/host compilation stays free of
desktop include paths. The third pass extracts ZIP transport into
`stars_archive`, independent of game sessions and SDL, with standalone archive
interoperability tests. The fourth pass moves managed-library metadata and file
copying into `stars_library_storage`, with standalone metadata fixtures and the
existing copy-failure witness. The fifth pass extracts game-file envelope and
framing inspection into `stars_file_inspection`, sharing record types/codecs
without linking simulation or SDL. The sixth pass moves managed-tree deletion
and staging cleanup into the existing storage library, preserving their
different failure/cleanup semantics and removing unused session arguments.
Deeper gameplay-module extraction remains future work.

The [library coverage review](LIBRARY-TEST-COVERAGE.md) now includes a fix for
`FZipLibraryDirectory` deleting unowned paths during failure cleanup. Export
tracks successful temporary-file creation separately from the candidate name;
regressions cover exhausted candidates, an occupied directory and a truncated
candidate matching the existing archive. Further archive failure/path tests
raise combined extracted-library branch coverage to 83.67% on macOS.

The retained tab-control implementation is now `compat/win32/src/tab.cpp` and
compiles into the ordinary SDL wrapper under strict C++20. Its obsolete raw
window fields are replaced by scoped control state and owned strings; it is
not registered as a normal application control yet. A linked test covers
insertion, selection, input/notifications, painting and reentrant destruction.
Both compiler-policy checks now pass, removing the earlier `tab.c` failures.

The `2.6jrc3` tag is the faithful reconstruction, original bugs included, and
the `2.6j` branch keeps it. 2.8 is released (tag `v2.8.0`, branch `2.8` for
patch releases). 2.9 is released (tag `v2.9.0`); `main` is the 2.9 line,
and its builds count toward 2.9.1.

B02 now scopes file/memory registry locks with the existing acquire/release spin
policy. A native-operation fault test reproduces the previous retry deadlock;
scoped unlocking, nested dispatch and primary-failure cleanup tests pass.
The pending-error service also preserves an exception already unwinding rather
than storing a later callback failure from its cleanup. Core and real-window
fault cases distinguish this from standalone cleanup failure delivery.
Native file selection and resource-backed modal dialogs now scope window,
owner/focus and chooser-buffer cleanup. A chooser-adapter fault reproduces the
old disabled-owner/stale-counter state and verifies restoration, cancellation
and cleanup-failure delivery without opening a native picker.
Popup teardown failure now prevents a queued command or selected-ID return;
actual failure/capture tests also retain ordinary successful command delivery.
Message-box, popup-tracking, folder and dialog-factory cleanup scopes are
implemented. Modeless initialization failure now destroys the partial window
before checked C++ delivery instead of publishing an unreachable live handle.
Presentation batching now balances its counters on failure/destruction; refresh
and live-resize flags restore during unwinding. The SDL watcher contains foreign
callback failures and stops drawing after failed layout or paint. Lists, combos
and toolbars now retire their window ownership immediately while active callback
frames retain borrowed control storage; scoped flags restore before those leases
end. Failed owner-disable callbacks now stop dialog/file-chooser/message-box
initialization, and combo opening rolls back its own failed popup while retaining
a reentrant replacement. Profile read/write locks and partial buffers/temporary
files now unwind safely; injected read/load/save failures preserve the existing
destination and permit retry. B02 local qualification and all 16 Linux/Windows
checks pass for `d5de69e`. B03 adds const text/path/format/menu inputs and
call-scoped UTF-8/output/byte views, retaining mutable scratch buffers and the
legacy text-drawing output mode. Its full local matrix and all 16 Linux/Windows
checks pass for `b799348`.

## C++ migration completion

Milestone B is qualified and merged in [PR #66](https://github.com/madebyjeffrey/sdl-stars/pull/66).
[Milestone C](CPP-MILESTONE-C.md) is complete and qualified. C01–C03 are merged;
C04/C05 through C10 and follow-up fixes #79–#80 are merged into `develop` at
`58c5e707` through the dependent PR stack #72–#77 and a final direct merge.
Owned implementations have honest C++20/Objective-C++20 extensions, actual
namespaces/direct UI calls, typed effects and explicit state consumers. Temporary
routing, source extraction, state aliases and SDK language adapters are removed.
C08 timer dispatch preserves each dequeued owner's context when a thread timer
is rearmed before both messages are dispatched. All local and final manual
Linux/Windows contract gates pass; the two full platform jobs remain opt-in for
automatic CI. Eighteen native SDK behavior/automation probes remain explicit
diagnostics tracked in issue #78. The toolbar probe is requalified as a gate;
documented post-migration fixes are recorded in the [SDK findings](CPP-C09-SDK-FINDINGS.md).
Game/file behavior and baselines are unchanged.
[Final qualification](CPP-C10-QUALIFICATION.md) and the
[implementation ledger](CPP-C-IMPLEMENTATION.md) record the evidence and review order.

## C++ migration

Milestone A of the [native C++ migration plan](CPP-MIGRATION.md) is implemented
in [PR #64](https://github.com/madebyjeffrey/sdl-stars/pull/64) against `develop`
(ticket #63). Owned production, generated catalogs,
wrapper/native adapters and ordinary harnesses use C++20/Objective-C++20.
Application headers have native C++ linkage and compile independently with
standard headers in either order. Independent C storage and SDK references remain
separate. The compilation audit reads sources and compiler manifests explicitly
as UTF-8 so Windows locale settings do not affect qualification. Milestone B
(ownership, wire codecs, state and ISO C++ storage) is implemented in one
[PR #66](https://github.com/madebyjeffrey/sdl-stars/pull/66), tracked by
[#65](https://github.com/madebyjeffrey/sdl-stars/issues/65). Owned production uses
strict ISO C++20; typed stable arenas retain the original allocation geometry.
One application session owns game/UI state, RNG, heaps and native streams.
Final platform qualification is recorded in the implementation ledger.

Native `leaks` checks now exercise image/font/print ownership and allocation
failure. `LpNewFontRaster` no longer triggers a second, unowned configuration
through default substitution on Fontconfig 2.17+; older versions retain their
original entry point. See the [B implementation ledger](CPP-B-IMPLEMENTATION.md).

The platform environment adapter now uses an explicit lookup helper instead of
a `getenv` macro, preserving Windows SDL/POSIX CRT behavior without poisoning
C++ standard-library declarations. Its private header joins the independent
include-order compilation gate. Workflow harnesses that formerly inherited the
macro call the helper explicitly so their Windows Unicode path/name fixtures
continue to exercise UTF-8 rather than the CRT code page.

The prerequisite steps below record the earlier migration checkpoints.

The first migration step compiled the game, UI and host as GNU C++17 under
existing source filenames, keeping a C ABI for the C11 wrapper, generated tables
and harnesses. Fixed-width integer aliases remain unchanged; C/C++ layout checks
cover 259 type, alias and record-prefix measurements. On Apple-silicon macOS,
52 desktop checks and 17 host checks pass. Full desktop and host regressions each
match all 519 files through turn 150, with 21 accepted unused-storage warnings,
zero differences/errors and no skipped inputs. The available SDL tutorial smoke
checkpoint passes; full tutorial coverage remains incomplete.

The second step replaces all 24 jump-recovery sites with typed exceptions,
scoped cleanup and contained callbacks. On Apple-silicon macOS, all 54 desktop
checks and 18 host checks pass; full desktop/host regressions each match 519
files, with 25 accepted unused-storage warnings and no differences/errors or
skipped inputs. Four additional warnings are confined to unused storage in
`oneai6` host/player files at turns 100 and 150. The third step replaces application-owned file operations with a shared C++17
stream/filesystem service and opaque C interfaces. Native adapters remain only
for exclusive creation, sharing, exact modes, durable writes and live-handle
identity/truncation. Both full regressions again match 519 files, with the same
25 accepted unused-storage warnings, zero differences/errors and no skipped
inputs. Checks pass 55/55 for desktop and 19/19 for host, including the layout
contract and available tutorial checkpoint. Linux/Windows CI qualification is
recorded in the stacked PRs. No baseline or record layout changes.
The fourth step replaces `STARS_CONSTANTS` and the C++ integer aliases with
explicit fixed-underlying enums, preserving signedness, widths and constant
names. At that checkpoint C11 declarations retained integer aliases, and a cross-language
ABI test covered all 145 stored enum types in addition to the existing layout comparison;
full verification is recorded in the fourth stacked PR.
See [native-port constraints](NATIVE-PORT.md).

The callback recovery follow-up fixes unowned timer/window errors during modal
operations: `GetMessageA` stops on pending failures, including failures while
peeking SDL events, so existing dialog, message-box, picker and menu cleanup runs
before C++ delivery. Fault coverage checks that later dialog commands do not run
and that the owner is re-enabled for both thread-timer and owner-window failures.
This does not change turn generation or the native regression baseline.

The shared enum-ABI and file-service test targets are registered once when
ordinary tests, SDK reference tests or both are enabled. The manual Windows job
configures ordinary/SDK-only/both/neither in separate fresh directories, covering
the former duplicate-target failure. It runs the full ordinary registry and all
SDK probes, retaining the exact diagnostic classification in
[maintained policy](CPP-POLICY.md). Game results and original vector assertions
are unchanged.

[Milestone D](CPP-MILESTONE-D.md) ([issue #71](https://github.com/madebyjeffrey/sdl-stars/issues/71))
implements a C++ file-selection interface behind the SDL Win32 wrapper. It
retains the Win32 open/save entry points as adapters, moves the picker backends
to a typed request/result handoff, and migrates the current UI callers. D01–D05
are implemented; D06 platform qualification remains. The [earlier D
analysis](CPP-MILESTONE-D-ANALYSIS.md) remains an assessment of broader
domain-encapsulation candidates, which are outside this milestone.

## Initial C++ follow-up review snapshot

This static review captured `develop` at `b6491ed2` on 2026-10-31. It is a
historical snapshot; the active implementation status and current remaining work
are maintained in the live cleanup plan below. At the snapshot, owned production
had no function-like macros; its 167 definitions were 165 include guards and two
configuration definitions.

| Order | Remaining work | Evidence and completion boundary |
| --- | --- | --- |
| 1 | Preserve actual output capacity in formatting and string-copy APIs. | [CchSprintf](../src/platform/native.cpp), [wsprintfA](../compat/win32/src/services.cpp) use a hardcoded 1024-byte bound; [CchGetString](../src/core/utilgen.cpp) has no destination bound. Introduce bounded spans/array overloads, retain legacy formatting and complete UTF-8 code points, and characterize affected small-buffer callers. |
| 2 | Replace six packaged help value macros and extend the inventory to generated headers. | [helpgen.py](../compat/win32/helpgen.py) extracts help_contexts.h from the guide archive. Its archive/bundle size/CRC, SHA and contents values can be typed constants; [help.cpp](../compat/win32/src/help.cpp) needs the SHA/newline concatenation adjusted. Version/resource macros have actual RC/parser consumers and remain supported. |
| 3 | Give file selection a typed request/result and owned transient storage. | [Milestone D](CPP-MILESTONE-D.md) owns the [backend handoff](../compat/win32/src/filedialog_backend.h), shared policy, platform adapters and real open/save callers. Preserve cancellation/error/owner/CWD behavior. |
| 4 | Retire obsolete embedded-resource release ceremony from application callers. | [logui.cpp](../src/ui/logui.cpp) and [mdi.cpp](../src/ui/mdi.cpp) still unlock/free embedded resources; [FreeResource](../compat/win32/src/resource.cpp) is a no-op. Check last-error effects before deletion and keep compatibility entry points where required by contract tests. |
| 5 | Remove remaining procedure-instance indirection. | [FARPROC](../compat/win32/include/wincompat_types.h) aliases DLGPROC; [buildui.cpp](../src/ui/buildui.cpp) and other dialogs retain temporary callback variables after thunk removal. Pass callbacks directly where possible while preserving required debug-symbol names. |
| 6 | Make scratch-text borrowing and invalidation explicit. | [PszGetCompressedString](../src/core/strings.cpp) and [PszPlayerName](../src/core/util.cpp) return mutable reusable session buffers. Document lifetime, then introduce const views or caller-owned output where appropriate; a view alone does not extend lifetime. |

The snapshot's secondary style work included NULL, C-style casts, typedef struct,
C headers and bytewise initialization. Current status is recorded in L01–L08
below. Retain fixed storage widths, wire codecs, stable arena lifetimes, qsort16
ordering and genuine foreign APIs. C11-only specification cases consolidated
after C remain historical evidence under [the specification policy](../spec/README.md#consolidated-evidence-after-the-c-migration)
and are outside the live production cleanup.

## Live C++ cleanup implementation plan

Status: active; user authorized the full plan and implementation on 2026-10-31.
Parent: develop at 315ad21d. The active goal is to eliminate avoidable C-style
constructs from owned production and its API, including generated production
headers and implementations. The [live inventory and implementation ledger](CPP-LIVE-CLEANUP.json)
records every initial null/typedef/header/allocation/initialization/copy/varargs
site, stage status, deliberate low-level boundaries and verification receipts.
The six review items above are part of this work.

| Stage | Deliverable and completion gate | Status |
| --- | --- | --- |
| L01 | Replace NULL with nullptr at pointer sites and zero at numeric sites; replace typedef declarations with struct/using declarations while preserving every debug name and type identity. Update owned generators. Audit C++ headers and standard-library qualification. | Complete |
| L02 | Replace C-style casts with the appropriate explicit C++ conversion or remove redundant casts. Preserve narrowing, signedness and pointer/resource tagging. Enable compiler enforcement after reviewing platform-only and Objective-C bridge boundaries. | Complete |
| L03 | Replace ordinary object/array byte initialization with typed initialization or fill. Retain explicit byte initialization only where a wire image, padding-sensitive comparison, arena lifetime or binary payload requires exact physical bytes, with per-site reasons. | Complete |
| L04 | Migrate manual temporary allocation/cleanup to concrete owners and containers across core/platform/UI/wrapper. Preserve allocator choice, allocation-failure delivery, stable arena addresses, reentrancy and transfer boundaries; keep raw allocation only inside justified allocator/foreign-service implementations. | Complete |
| L05 | Make every application text destination bounded; migrate strcpy/strcat, catalog copies, scratch borrowing and variadic formatting/scanning interfaces to typed operations. Preserve the existing percent-format grammar, numeric widths, UTF-8 byte budgets, partial effects and valid output bytes. Characterize undersized destinations and give any correctness repair its own commit. | Complete: application formatting/scanning is typed; player, catalog, report, object, environment, production, message and version getters return owned text. The live copy inventory records 306 migrations and zero remaining raw C copy spellings. Returning to title carries the extensionless family through bounded UTF-8 staging. Generated startup host paths are rejected before overflowing the local file-dialog buffer. The scanner location label now has complete component capacity. Race-file paths now remain owned across I/O and password callbacks. Blank new-game titles now fit their own UTF-8 field without changing the basename. Loader/orders inputs now use admitted whole snapshots and bounded player-slot parsing. Definition filenames now use owned snapshots before logging mutates shared buffers. Report file paths now carry capacity for the complete basename and extension. Turn-backup paths now use complete owned strings and no longer append extensions to the shared basename. Message formats/parameters now use readonly bounded views across 87 production calls. Bounded-destination, remaining const-input, post-migration scratch/borrowed-return and wrapper-formatting reviews are complete. Closure verification passes on macOS: SDL Debug build, 18 desktop and 29 host unit tests, both 519-checkpoint regressions with no differences/errors, and tutorial smoke. Evidence: `CPP-LIVE-L05-REPORT.md`, `CPP-LIVE-OWNED-TEXT.json` and `CPP-LIVE-TEXT-COPIES.json`. |
| L06 | Replace untyped buffer/length and integer-mode service interfaces with spans, enums/options and named result values; migrate actual callers and typed test providers, then remove superseded application overloads. Complete typed file-selection handoff using the scoped Milestone D contracts. Keep SDK records inside native adapters. | Active: ship-design encoding takes a byte span and returns an optional count; unused player output storage removed. User-string codecs and both name readers use spans/optional counts with 32 existing callers plus characterization tests migrated. File-open access/sharing/options and token/missing results are typed, including the SDL OpenFile adapter. Native/token byte I/O uses spans/optional counts; seek origins are scoped enums. Record read/write helpers carry physical spans through 68 existing calls and reference checks. WriteRt/RECORDIO payloads are readonly spans with scratch-capacity validation. Element streams derive widths/counts from typed spans; library/profile providers use concrete byte spans. Native stream opens and library/profile providers use scoped binary modes. Metadata, size, path-kind and file identity are returned values with scoped link policy. Canonical/current-directory/file-URI results are owned strings; bounded path queries carry spans and optional counts. Whole binary lines and directory entries are owned strings; bounded line reads use spans/counts and the actual profile provider follows that contract. Temporary creation takes readonly templates and returns owned candidate/stream results; actual profile template/create providers are typed. OutputFileString now accepts a sized text view and forwards the full byte count. Memory sources now carry readonly bounded cursors; tutorial resource results and actual skipping/export loops use checked spans. CParseNumbers now uses readonly text, int32 spans and optional counts. Batch filename lines now share bounded views and strict path validation. Batch bytes are session-owned with full optional token sizes and bounded indices. All CbFileSize callers now consume optional full-width counts and reject failed EOF/copy queries. Definition lines now use readonly bounded views and local owned bytes; obsolete definition cursor/tail state is removed. Legacy-race password prompts now return optional owned 16-byte values across desktop, host and actual providers. Library-name modal and suggestion destinations now carry fixed spans. Message format text and parameter words now use readonly views with all 87 production calls and three actual providers migrated. Production estimates, production/fleet ETA labels and task labels now return named values instead of six numeric output pointers across 17 production calls. The mutating pixel fitter now carries actual destination spans through all four callers and returns a Boolean. File-selection Milestone D D01 inventory and D02 request/result design are complete. D03 shared selection policy/Win32 adapter, D04 typed backend handoff and D05 caller migrations are implemented. Every current src/ui picker uses the typed operation; obsolete FNativeOpen/SaveFileName UI wrappers and DesktopChoiceIO hooks are removed. Current macOS Debug and desktop/host unit tests, tutorial smoke test, and native/host regressions pass; each regression has 519 matches, 25 existing warnings, and zero differences or skipped inputs. Commit e6da4794 removes redundant Linux portal label copies; Linux native portal tests and Windows SDK qualification remain pending. The focused main-open, race-save, new-game, race-library, host-games, ZIP-export and orders-import caller workflows pass with typed chooser providers. New-game and race-library workflows cover external game/race import-source selection and the race edit-modal cancel path. The broader `win32_client_fileworkflow_dummy` timeout from 2026-11-04 was traced on 2026-11-16 to a truncated orders-export filter in `FExportLibraryOrders`; the corrected full workflow now passes, and unexpected message boxes fail promptly. Linux portal and Windows SDK backend qualification remain open. Release qualification and final D qualification remain open. The initial L06 register and its original 29 private conversions are complete; the full source inventory, continued scans, supplemental UI point sweep, and fixed-array/output review found 41 additional private candidates, including `CreateSalvage`, the fixed 16-entry `FAddLibraryGameListItem` input, and the `StartPrint` title pointer/count helper. All 41 additional candidates have verified conversions: batch 47 returns the `SaveRaceState` snapshot by value; batch 48 carries the AI production queue through fixed 64-entry spans; batch 49 carries `InitProduction` and its provider through optional fixed spans; and batch 50 changes `StartPrint` to an optional string view behind the unchanged Win32 adapter. The 2026-11-04 post-conversion inventory rechecked 323 owned source/header files plus `compat/win32/src/installed_data.h.in`, excluded 60 upstream `free-api` files, and found no further unregistered private candidate. It screened 112 erased-pointer token occurrences into the existing SDK, callback, heap, wire-view, CRT, and object-representation boundaries. The 2026-11-04 broader current-tree interface scan is complete; it registered two focused conversions still pending (`FEncodeRtFleet` status/written count and `PopupMenu` active count over spans). Current-source Windows/Linux qualification remains open. |
| L07 | Generate typed help and product-version constants; remove obsolete callback-instance aliases/temporaries and embedded-resource unlock/free ceremony from callers after checking last-error effects. Resource compiler inputs, platform selection and genuine foreign ABI spellings retain their concrete roles. | Complete: eight version values are C++ constants; the installed data path is a generated C++ constant rather than a compile-definition macro; six resource macros remain private to stars.rc, and `NOMINMAX` remains required around `windows.h`. |
| L08 | Reconcile the whole inventory, account for every retained primitive by a current technical reason, enforce completed rules in maintained audits, qualify final Debug/Release, desktop/host/tests/tutorial/regressions and review the final diff. Publish focused commits and mark the active goal complete only after all stages are done. | Pending |

Keep each commit focused. No entity hierarchy, game-rule change, catalog change,
file-format change or ID renumbering is part of this plan. Fixed element/record
widths, wire bytes, UTF-8 boundaries, RNG consumption, qsort16 tie order and
binary64 operation boundaries remain contracts. Representation-sensitive code
may use C++ byte operations; replacing correct binary operations solely to reduce
a token count is not an exit criterion. Each retained site needs an explicit
current implementation reason in the ledger.

After each code batch, build macos-sdl-debug, run full native regression, game
unit tests and available SDL tutorial checkpoints. Core/shared batches also run
full host regression and host units. Exercise affected linked witnesses,
callback/ownership/fault tests and interface/record/resource checks. The final
batch runs the full desktop collection and relevant Release checks. Preserve the
baseline exactly for neutral work; report the first unexpected diff. Update
source/spec evidence if a signature or source reader changes, and run the formal
closure and audit when canonical rules change. Platform qualification is recorded
as actually run; missing Linux/Windows evidence is not inferred from macOS.

## SDL desktop consolidation

The desktop product uses SDL3 through `compat/win32` on every platform. The native
Win32 client build is retired; the host remains independent of SDL. Desktop
presets, unit tests, regression entry points and release packaging use `stars-sdl`.
Windows SDK comparison tests remain opt-in, with no second product UI. Retired
native-client branches are removed from the shared UI sources; OS-specific
filesystem and argument services remain in the platform layer.
Windows now uses Unicode native open/save dialogs through an isolated SDK bridge;
Linux portal and macOS AppKit pickers retain their existing backends. Headless
tests select the constructed picker with `STARS_FILE_DIALOG_BACKEND=compat`.

Desktop identity uses the approved `res/icons/stars-app.png` artwork through SDL,
the Windows executable's `stars-app.ico`, and Linux launcher icons. Original
small game icons remain separate. macOS uses an inset version of the approved
artwork in SDL and the ICNS so the application-switcher highlight stays visible.
`make mac-bundle` now builds a signed arm64
`Stars!.app` with the approved ICNS, offline help and relocatable runtime
libraries. Signing discovers a usable keychain identity on every build and
verifies nested signatures; see [macOS bundling](MACOS-BUNDLE.md). Finder and
Terminal launches of a relocated development-signed bundle are verified.
Developer ID distribution/notarization, document associations and older macOS
runtime qualification remain outstanding. The host stays a separate CLI.

Source reorganization is complete: `src/core`, `src/ui`, `src/host` and
`src/platform` retain the original filenames. CMake, generators and source-reading
test tools follow these paths. The retired Wine/AutoHotkey tutorial and native
new-game scripts are archived in `tests/reference/win32-tutorial`; active SDL
workflows remain in `tests/compat`. Generated build trees are confined to `dist/`. Local cleanup removed 23 verified
untracked CMake trees and the empty backup directory, and archived 154 old scratch
files plus 11 scratch/install directories under `dist/archive/pre-sdl-consolidation`.
Current qualification logs are grouped under `dist/verification/sdl-migration`.
Actual Windows native open/save creation, owned modality and cancellation are
verified. `GetCursorPos` now accepts the Windows SDL driver, repairing desktop
cursor queries; driver/coordinate contracts have a regression test. Manual selection/overwrite/scaling and fresh Linux/macOS execution remain
outstanding. Windows Merge cycle reaches year 2413/page 42, then fails at stage
216/instruction 332 during the Mini-Miner engine drag; the default smoke passes.
Active unit/desktop tests and optional regression tracing now use private C
adapters instead of GNU linker wrapping. macOS Debug enables the unit suite.
The C adapter contract is compiler-independent; full MSVC product qualification
still requires replacing the existing MinGW-only build gate/flags and validating
the dependencies. Full Apple-silicon desktop and host regressions both match
all 519 comparisons through turn 150.

Linux SDL unit, regression and tutorial CI install the desktop backend
development dependencies from the SDL development guide; the earlier package
list stopped fetched SDL configuration at XCURSOR. Windows SDL unit and release
CI explicitly select UCRT64 Python so CMake uses the installed MSYS2 PyYAML
package rather than the runner interpreter.

Deferred frame maximize/minimize commands now show normally on the SDL dummy
driver, which cannot implement those native window operations. This keeps
headless client and tutorial workflows visible. Child composition and position
checks finish pending tree paints before inspecting the presented image,
matching batched presentation. Scanner drag checks also complete the tree
paint pass for each simulated input tick before counting its presented frame.

Combo selection callbacks can return focus to the frame without cancelling
the accepted row; a re-entry regression test covers that path. Instruction
updates no longer reactivate an already visible tutor, preserving focus in
the player's current control. New-game cancellation checks cover the live wizard
page returned by the library-name dialog before verifying the restored title and
game state after cancelling the wizard itself.

Full SDL tutorial coverage remains outstanding. Historical Win32 milestones below describe the wrapper's API work,
not an additional maintained desktop backend.

## 2.9

Split the game into separate builds so the host can run on Linux:

- **Core:** turn generation and file I/O, with no Windows UI dependencies.
  Done: the game files (`STARS_CORE_SOURCES`) include only `common.h` and
  reach the player only through `ui.h`.
- **UI:** the SDL client using the Win32 wrapper on top of the core. Done: the `*ui.c` files and
  the other UI files (`STARS_UI_SOURCES`) include `win.h`.
- **Host:** a command-line build of the core (`-g`, `-a` and the like) for
  Windows and Linux. Done: `stars-host` (`host.c`, `hostui.c`), released for
  x86-64 Linux; the MinGW build also makes `stars-host.exe`.

To keep in mind:

- The Linux host must generate the same turns as the Windows build. The
  native regression baseline is the test: the Linux host's run must match
  it. Watch the floating operation boundaries (`double`), `qsort16` tie order and
  the RNG first.
- Each build shows its platform in its version name (done; see
  [VERSIONING.md](VERSIONING.md)).

- The file format is 2.85 for UTF-8 text; record widths remain fixed.

Verified: `stars-host` matches the native baseline under Wine and on x86-64
macOS (`make regression-host`), and its `-v` check file matches
`stars.exe`'s. CI runs the regression and the native unit tests (`make
test-host`) on x86-64 Linux.

The dumps (`-dm`, `-dp`, `-df`, which TotalHost's movie scripts use) are
game code too (`report.c`, with the report window in `reportui.c`):
`stars-host` writes them, byte for byte as `stars.exe` does, and
`test_report` checks them against golden files on both builds. With `--ini`
it reads the `stars.ini` settings a host uses, so TotalHost can run it
instead of `stars.exe` under Wine ([TOTALHOST.md](TOTALHOST.md)).

The release workflow publishes `stars-host-linux-x64.tar.gz`, linked
statically, beside `stars.exe`. 2.9.0 is released (tag `v2.9.0`).

The 2.8 reproduce-first items (5.3 below) still apply; fix them on `main`
and cherry-pick to `2.8`.

## Linux desktop compatibility

The native product workflow matrix now covers direct three-page game creation,
ship/starbase hulls and component drag/remove/reinsert, design accept/cancel/delete,
and actual Save/MRU reload alongside the existing fleet, research, production,
reports and map checks. See [gameplay qualification](GAMEPLAY-QUALIFICATION.md).
The full tutorial and real desktop/hardware qualification remain separate.

The Wayland graphics leak is traced to Mesa's runtime assembler retaining its
empty executable heap across library unload. A private, pinned dependency patch
releases the heap on its last free; lifetime/SDL/native Wayland sanitizer tests
verify the repair. See [Mesa qualification](MESA-GRAPHICS-LEAK.md). System drivers
remain unchanged; hardware and desktop acceptance still require qualification.

The first SDL3 milestone is available through the `sdl-debug` and
`sdl-release` presets: `stars-compat-smoke` exercises two independent
windows, CPU surfaces, GPU presentation and a software fallback. It does
not yet run the game UI. Milestone 2 adds scoped Win32 compatibility
headers, the original `stars-ui-compat-check` target (now the production
`stars_ui` library) to compile the existing UI on Linux, and
ABI assertions shared with a real MinGW SDK reference test. The first Free
API adaptation adds C11 rectangle operations and tick counts. The next
milestone adds top-level window creation and message dispatch, verified by
`stars-compat-windows` with two independent windows. See
[window milestone](WIN32-WINDOWS.md). Basic GDI painting, pens/brushes,
fixed-font text and a resize/close drawing test are now available through
`stars-compat-paint`; see [painting milestone](WIN32-PAINTING.md). Memory DCs,
compatible bitmaps and ROP3 bitmap blits are now implemented and checked
against Windows; see [bitmap milestone](WIN32-BITMAPS.md). Uncompressed DIB
conversion and all 38 bitmap resources now work and share pixel tests with
Windows; see [DIB milestone](WIN32-DIBS.md). Fixed/movable heap handles and
window/thread timers now pass shared native/Windows tests; see
[memory/timer milestone](WIN32-MEMORY-TIMERS.md). Narrow UI formatting, strings,
arithmetic and CRT helpers now pass SDK comparisons; see
[UI services](WIN32-SERVICES.md). Profile settings and legacy file adapters now
pass shared tests; see [files/profiles](WIN32-FILES-PROFILES.md). Bundled
proportional/styled/rotated fonts and text layout now work; see
[fonts/text](WIN32-FONTS.md). Copied application clipping regions and
excluded holes now work across drawing paths; see [regions](WIN32-REGIONS.md).
Logical origins, ROP2 operations and copied pattern brushes now work; see
[drawing state](WIN32-DRAWING-STATE.md). Ellipses and cosmetic dash/dot
lines and rectangles now work; see [geometry](WIN32-GEOMETRY.md).
Logical child windows, nested composition, coordinate conversion, IDs, focus
and enable state now work; see [child windows](WIN32-CHILDREN.md). Menu data, mutation and submenu ownership now work; see [menus](WIN32-MENUS.md). Window menu attachment and interactive popup menus now support returning the selected command ID; see [popup menus](WIN32-POPUPS.md). Menu resource loading and accelerator dispatch now work; see [UI resources](WIN32-UI-RESOURCES.md). Visible menu bars and dropdown routing now work; see [menu bars](WIN32-MENU-BARS.md). Icons/cursors now load and draw with preserved AND/XOR masks and hotspots; see [icons and cursors](WIN32-ICONS-CURSORS.md).
Logical palettes and palette-indexed drawing now work on the true-color backend;
see [palettes](WIN32-PALETTES.md). Interactive modal message boxes and asynchronous
SDL audio alerts now work; library management opts out of message-box sounds for
its window and owned dialogs. See [message boxes](WIN32-MESSAGE-BOXES.md). Modal open/save
pickers now preserve Stars wildcard filters and filename contracts; see
[file dialogs](WIN32-FILE-DIALOGS.md). Printing has been removed from the desktop client; see [printing removal](WIN32-PRINTING.md). The original help archive now has a checked native reader and a CMake-generated HTML guide with 414 topics, formatted text/tables and all 133 images; all 413 numeric contexts, 1,498 text links and 28 image hotspots resolve. The generated guide is registered for recursive cleanup so Ninja's built-in
`help` target cannot collide with a nonempty asset directory; a build/clean/rebuild
contract covers stale assets and repeated cleans. The `WinHelp` adapter now has tests for all 413 contexts; the user confirmed offline browser launch, with offline content checks still remaining; see [help](WIN32-HELP.md). Win32 subset coverage is **178/178 (100%)**, with six CRT helpers counted
separately. This is basic inventory coverage, not complete Win32 conformance.
The native `stars-sdl` preview now links the shared client; title-screen painting,
New Game/wizard cancellation and process cleanup have integration tests.
The splash image and buttons are painted before the first native show, with
an integration check at that boundary.
The intro now opens as a centered, decorated desktop window with an 800x600
client area, bounded by the desktop work area. Its startup, failed-load and
return-to-title paths share the same creation function. The SDL presets now link all 14 game unit-test programs against the client UI.
The in-game File menu exposes the return path as "Return to Main Screen",
preserving save/discard/cancel handling and the macOS Command+W shortcut.
The Games list has one row per managed game. A separate Player dropdown lists
that game's available turns and their individual years, defaults to the
remembered player when possible, and follows game selection and refreshes.
Continue focuses the dropdown without selecting a replacement if its remembered
player is unavailable. The player controls are hidden in Host Games.
Continue uses a short button caption with its game/player details below the selector.
The race wizard retains one native window, completed frame and owner attachment
across page transitions, replacing the frame after the next page is painted.
All six pages use a wider, taller layout with more room between controls and navigation. The
first page's wider name fields clear the advantage points panel without changing
name limits. Trait columns and the custom habitat/economy rows also have more
space. A default-width request now selects both frame dimensions, and native SDL menu
popups retain their owner relationship. `FOpenGame` now accepts Linux paths;
Continue Game resumes the latest managed session, identifies its player and
year, and selects that same game when its remembered player is unavailable.
Tests use managed fixtures with relative and absolute recent-file paths, and
exercise player switching with Save, Don’t Save, Save & Submit and cancellation.
Return to Library saves orders and history in a single game-family
transaction. A failed save rolls back partial files and retains the dirty
player session and prior submission state. The real-client workflow verifies
Save and Save & Submit retries after blocked destinations and a late history
write failure (#95).
Managed game creation and reopening (#5) now share `libraryui.c`: desktop
creation chooses a unique portable name, all generated files stay within that
managed folder, and the startup Games list reopens committed entries after
restart. SDL supplies platform application-data roots (including XDG on Linux);
metadata and test storage remain separate from legacy records.
New Game releases its reserved name after a failed universe or host write.
The client verifies same-title retry, reopening the separate existing game,
and preservation of a journal with recoverable files (#96).
Startup shows the library directly, without prompting to import recent files or
copying them automatically. Existing migration-choice settings are ignored;
explicit Import and external-file opening retain their managed-copy workflows.
Startup tests cover fresh, accepted and declined legacy migration preferences
and require one visible library window with the gameplay frame hidden.
Managed-library labels, prompts, errors and chooser filters use the generated
text catalog, including shared Games, Duplicate and Delete labels. Lookup
callers retain dialog bodies before decoding captions into the shared buffer.
A failed ZIP export preserves occupied temporary names and existing archives.
Game ZIP transfers stage complete families through the shared importer and
exporter, reject malformed or escaping archives, and preserve saved orders and
backups. ZIP export resolves pending orders through the same prompt as folders. The suspended
second startup implementation has been removed, so SDL is the sole entry point.
Folder and ZIP transfers preserve all backup names produced by `CreateBackupDir`:
`backup`, short-numbered `backupN` and three-digit `backup.NNN`. Round-trip
coverage checks each naming variant through import and both export destinations.
Universe discovery accepts `.xy` without regard to extension capitalization,
matching selected-file imports. Real-client tests import and reopen uppercase
and mixed-case families from folders and ZIPs while preserving the sources.
Host Games now has a separate library view, accepts host-only universe/host
imports, and imports ordinary player orders after matching game identity, turn
and generation, including checking that the submitted player exists in the
selected universe. The existing desktop host generates directly from the managed
orders files, with the command-line host and simulation behavior unchanged.
Export, duplicate and rename use the visible Games or Host Games selection,
including host-only libraries, and refresh both lists after changing a game.
The Games action row keeps each button clear of neighboring pointer targets.
Managed-game duplicate and rename preserve all backup naming variants and nested
sidecar folders while renaming the matching binary file family throughout the
copied tree. Real-client coverage checks their contents after both operations.
Duplicate and rename reject linked paths and Windows reparse points; cleanup
never descends through a directory link into files outside the managed tree.
Staging rejects case-insensitive collisions between renamed family members and
sidecars, including backup contents, before either action can publish a game.
The Games-list double-click shares the Open action rather than falling through
to another library command; the real-client workflow verifies that dispatch.
Reopening a duplicated or renamed game reads metadata from its game folder and
retains the exchange basename while updating the remembered player and time.
Game import preserves the external file family while validating and publishing a private copy (#82).

Existing managed games accept a first standalone turn for any player present
in their stored universe, including host-only games, without replacing companion
orders or history. Invalid player slots and failed publication leave the game intact.
Existing managed games accept later standalone player turns by game identity,
prompt for a destination when duplicate managed copies match, and preserve the
previous turn and orders if staged installation fails. Identical turns are
no-ops; successful later-turn updates retire only that player's old orders.
Changed same-year and older turns offer Cancel, Replace, and Import as Separate
Copy. Replace backs up the affected player's turn, orders and history before
publication; Separate Copy retains the selected game's complete file family
under a unique name. Cancellation and failed publication preserve existing data;
a successful restore retry reports that preserved state.
Resource-template and combo contracts include the conflicting-turn dialog.
The expanded Linux create/import workflow shares the other desktop platforms'
200-second test budget, with extra time for X11 window-manager cleanup.
Managed-game deletion confirms its library name and full file scope, removes
only that game's folder, and clears its recent entries without silently
promoting another game into Continue, including after restart. The real-client workflow covers cancel,
failure, and confirmed removal with isolated managed and source files.
Orders export keeps chooser paths and fallback library names separate from
formatting destinations, avoiding overlapping-buffer failures on Linux.
It confirms replacement of the final numbered destination after extension
correction; rejecting replacement preserves existing exports and pending work.
Library alerts retain their message separately from the compressed-string
caption buffer, so name rejection and storage failure checks also work under GCC.
Windows library roots use SDL UTF-8 environment paths even when the CRT code
page cannot represent the settings folder.
Windows library membership and managed race selection accept both native
separators and the wrapper picker's forward-slash paths. Orders export,
library metadata updates and loaded-game export use the same membership rule.
Explicit recent-file imports validate the selected source before enumerating its
family, reports missing filenames, and handles relative entries independently.
Mixed desktop Open and recent-file actions dispatch by the BOF file type to
the game or race importer; race customization edits only the managed copy.
Desktop startup passes its explicit game path to import and reopens managed
game paths directly, without a second file selection.
New Game keeps full library filenames per custom race and scopes each race
edit to its own destination; predefined customizations receive a new managed
filename instead of overwriting the last imported design.
New games derive their library names from the wizard's game title. A unique
name saves directly; a collision offers a numbered revision or a return to
the wizard to rename it. Filename adjustments preserve the stored title and
complete UTF-8 characters, and the existing game/backup path limits still apply.
Complete game-folder export preserves player files, host state and backups.
Destinations must fit the loader's full game and backup paths; overlong paths
are rejected before copying rather than publishing a truncated game family.
Canceling the export folder chooser preserves unsaved orders; save resolution
happens only after a destination has been chosen.
The real-client export workflow covers both players' saved orders and history,
submitted status, backup contents, export/load and reimport/load round trips,
collisions, cancellation with dirty orders and filesystem failures, using
isolated library storage. Import framing accepts both the empty end records
written for orders/history and the two-byte trailers, while rejecting trailing
bytes.
The title screen now provides the separate Race Designs library: New and Edit
save through the race wizard, and Import preserves valid race files in a
uniquely named `.rN` entry. New Race and predefined-race customization start
in the wizard without a filename prompt. Finishing derives a portable name from
the wizard and reuses identical designs; changed designs offer Update Existing,
Save New Version or Cancel. Prior versions survive new-version creation,
cancellation and failed publication. The save confirmation uses literal quotes
around the design name, following the text table's verbatim format. Integration
covers these paths, Unicode
names, case-insensitive version families, reload, import, duplicate and export.
New Game opens the three-page setup directly without the old basic dialog or
Advanced label. Start Tutorial is a separate starting-screen button. The player
roster offers predefined races, Race Library designs and computer players;
external race files enter through the library's Import action. Roster menu checks
cover full UTF-8 filenames, literal ampersands, replacing all sixteen cached
designs, predefined customization and isolated updates to saved versions.
Native cancellation checks require a single library window after the wizard
closes; native owned windows detach before destruction so Cocoa leaves the hidden
game frame hidden. Other library name prompts center over their visible owner.
The native file-workflow harness keeps its timer active through race-import naming
and runs with a portable chooser on each SDL platform as well as the Linux
portal. It covers protected save/reload, checksum preservation
and duplicate-name rejection. Duplicate, ordinary export and confirmed deletion
are now available from the selected design. The
initial top-level size notification now initializes pane layout, and the
modeless Technology Browser closes correctly by button and native close request.
Its availability filter now resets excluded selections and preserves available
ones in the current category.
A separate `sdl-sanitize` preset now instruments project code; unsigned race-bit masks are
repaired. Ordinary heap alignment, host-sentinel access, unaligned scalar stores,
empty-record copying and negative scanner shifts are repaired. The memory batch
passes 91/91 fatal ASan/UBSan/LSan tests without suppressions and both full
regressions match all 519 comparisons (87 unused-storage warnings).
`DrawRace2` habitat-page stack corruption is fixed and tested; dialogs paint
before native exposure to avoid an initial black frame. SDL input tests traverse
the race wizard to the habitat page. Real-desktop qualification remains; see
[client](WIN32-CLIENT.md).
Positioning, sibling ordering, no-redraw behavior and minimum/maximum
size callbacks now work; see [positioning](WIN32-POSITIONING.md). Mouse capture
now routes child and cross-root input; see [capture](WIN32-CAPTURE.md). Queue-based
keyboard state, asynchronous queries, point hit testing, UTF-8 input, wheel
delivery and double-click messages now work; see [input](WIN32-INPUT.md). Push/check/radio
buttons, group boxes, text labels and dialog-item helpers now work. Stars now
uses `ToolbarWindow32` with common-control commands, split/dropdown buttons and
anchored tooltips; Windows uses `comctl32`. See [toolbars](WIN32-TOOLBARS.md). Radio
selection dots are round, toolbar menus anchor below their triggers, and tooltips
use control-relative placement with an owned native tooltip role; see
[controls](WIN32-CONTROLS.md).
`CheckDlgButton` now rejects missing child controls and invalid dialog handles;
the shared SDL/SDK vector requires failure for both. Valid button updates keep
their existing success result.
`ClickToolbar` now follows the native dropdown return contract: handled menus
return `TBDDRET_DEFAULT`; unhandled or `TREATPRESSED` mouse dropdowns retain
capture and send the ordinary command on release. The game's handler reports
its menus as handled. Shared vectors check all three results against native
Windows and SDL, without reading undocumented notification fields.
Basic narrow edit fields now support selection, limits,
read-only/password behavior and input; see [edit fields](WIN32-EDIT.md). Complete
edit conformance remains. Fixed-height string lists, multiple-selection messages
and owner drawing now work; see [list boxes](WIN32-LISTS.md). Additional list
conformance remains. Editable and fixed-height string/owner-drawn combos now work;
see [combo boxes](WIN32-COMBOS.md). All 34 canonical dialogs now create. Basic modal/modeless dialog lifecycles
now work; see [dialogs](WIN32-DIALOGS.md). All 34 dialog templates
now load and parse; see [dialog templates](WIN32-DIALOG-TEMPLATES.md).
Display/work-area metrics, point-array mapping and window identity now work;
see [desktop services](WIN32-DESKTOP.md). Active top-level window queries now
distinguish keyboard focus from desktop activation; see [activation](WIN32-ACTIVATION.md).
Minimize/maximize queries, child state transitions and saved normal placement
now work; see [window state](WIN32-STATE.md). Root attention requests now use SDL
without changing focus; see [attention](WIN32-ATTENTION.md). Standard/control
scroll positions and ranges now work. Child scrollbar drawing, arrow/page clicks,
thumb dragging, keyboard requests and held-arrow/page repeat now work; standard
nonclient bars, client reflow and page-size thumb sizing now work. Drag updates
present the completed map and thumb once; standard bar position changes no longer
force full map invalidation, and window pixel scrolling uses overlap-safe row copies.
The shared corner of both bars uses Windows 95 button-face gray. See [scroll controls](WIN32-SCROLL-CONTROLS.md).
Edit controls now support clipboard/undo, line queries, Ctrl-word navigation and
multiline Up/Down. Lists now support Shift ranges, Ctrl caret/toggle behavior,
mouse drag/autoscroll and incremental search. Multiline wrapping, formatting rectangles, edit scrolling, caret/context menus,
basic IME preedit, visible list bars, horizontal extents and Ctrl-drag now work.
Broader control conformance remains; see [control qualification](WIN32-CONTROL-QUALIFICATION.md).
A built-in [window inspector](WIN32-INSPECTION.md) exposes logical IDs,
parent/owner relationships, state and JSON snapshots for in-process automation.
Styles and control kinds now expand into symbolic names. The local headers add
934 SDK-checked constants; declarations do not imply runtime support. See
[constants](WIN32-CONSTANTS.md).
The `--headless` launch mode and headless CTest presets now run the same UI
invisibly and sequentially; see [headless testing](SDL3-HEADLESS.md).
A game-aware map inspector now enumerates copied player-client object IDs, names,
coordinates, filter/selection flags and supports selection/reveal with stale-key
checks. Drawn objects are exposed separately from HWNDs. The
[native tutorial runner](NATIVE-TUTORIAL-RUNNER.md) now drives a bounded
startup/rejection/map-order smoke and bounded year-2400/2401 scenarios through
real SDL input and copied inspection data. They check research, fleet orders and
the 20-factory production task before generation to year 2402/page 7. Further
bounded scenarios check three scouting routes and a remote-mining order through
page 11, and summary-popup/cargo/colonization actions through generation to
year 2403/page 13. Logistics actions cover message filtering, automatic production,
cargo, transport presets and waypoint deletion through year 2404/page 17
(17/80 visited, 21.25%; sixteen pages completed). Colonizer production covers
Stalwart Defender waypoint deletion and Santa Maria queue insertion through
year 2405/page 19 (19/80 visited, 23.75%; eighteen completed). Further scenarios
cover cargo-gauge loading, scanner view buttons and Shaggy Dog colonization
through year 2406/page 21, then QuikLoad/copy/QuikDrop, repeat orders and colonizer
production through year 2407/page 23 (23/80 visited, 28.75%; twenty-two completed).
Expansion covers Red Storm orders, larger production queues, mine filtering and
enemy design-popup inspection through year 2408/page 26 (26/80 visited, 32.5%;
twenty-five completed). Fleet splitting checks ship transfer, cargo loading,
Slime orders and Split All through page 27 (27/80 visited, 33.75%; twenty-six
completed), preserving ships, cargo and inherited orders. The research cycle
adds waypoint dragging, unloading filtering, planet/component popup identity
and research-budget checks through year 2409/page 30 (30/80 visited, 37.5%;
twenty-nine completed). Oxygen colonization covers message Goto actions,
Construction next-field selection, mining-message filtering, cargo and the
Oxygen/Mozart routes through year 2410/page 32 (32/80 visited, 40%; thirty-one
completed). Production templates add automatic factories/mines, nested preset
Import, Bloop Goto and colonizer/transport queue insertion; the new bounded
checkpoint reaches year 2411/page 34 (34/80 visited, 42.5%; thirty-three
completed). Battle cycle adds scrap/scout routes, colonization, troop unloading,
mine production, research, browser Close and VCR playback through a qualified
stop at year 2412/page 38 (38/80 visited, 47.5%; thirty-seven completed). Cross-build
qualification is recorded in the goal report. Subsequent native runner development
extends through Mini-Miner design, terraforming templates, Value sorting and merge
orders to year 2418/page 50 (50/80 visited, 62.5%). The extended checkpoint still
reports partial coverage; later workflows and final year 2437 remain outstanding.
See [NATIVE-TUTORIAL-RUNNER.md](NATIVE-TUTORIAL-RUNNER.md) for current verification.
The default longest scenario checks every earlier
checkpoint; replaying earlier stop-only profiles is opt-in.
Mining uses a 900×700 frame;
the task combo is clipped by its parent at 640×480, which remains an open layout
issue. The native resource generator
now includes the three recorded tutorial data resources, previously omitted.
Full 80-page execution and later checkpoint evidence remain pending.
`ScrollWindow` now moves client pixels, pending damage and whole-client children;
paint regions preserve holes and support partial validation. See
[content scrolling](WIN32-SCROLL-WINDOW.md). Compatibility window
targets now open on native Wayland with owner-local geometry and native popup
roles. Private Weston Debug tests cover integer scaling and software/OpenGL
presentation; the SDL-only LSan report, real hardware/compositor acceptance and
macOS execution remain unqualified. See [desktop qualification](DESKTOP-QUALIFICATION.md). See
[Free API adoption and coverage](FREE-API-ADOPTION.md),
[compatibility headers](../compat/win32/README.md) and
[SDL3 development](SDL3-DEVELOPMENT.md) for dependencies, CLion setup and
smoke checks, and the [implementation plan](LINUX-SDL3-WIN32-PLAN.md) for
remaining work.

### Linux client follow-up priorities

The broader goal is paused. Current work completes gameplay workflows, UI polish
and packaging (milestones 3, 8 and 9), after the private Mesa leak repair; tutorial
expansion is paused.
Message wheel navigation and a scrollable planet/fleet viewport are implemented;
see [UI polish](UI-POLISH.md) for qualification.
The previously selected scope is milestones 1, 2, 3, 4, 7, 8 and 9. Track
completion and evidence in [Linux client goal](LINUX-CLIENT-GOAL.md).
Self-contained offline help acceptance is implemented; see
[help acceptance](OFFLINE-HELP-ACCEPTANCE.md). Printing has been removed.
Flatpak and the relocatable CMake runtime layout are now built and locally
qualified: both launch and close normally outside the checkout on private X11.
See [packaging](LINUX-PACKAGING.md) for commands, permissions and remaining
desktop/help/GPU-driver qualification.


- **Open/save dialog overhaul:** use native platform pickers (Linux libdbus
  FileChooser portal, Unicode Windows dialogs (implemented), macOS AppKit behind defines).
  Retain the custom picker for deterministic headless tests; improve its layout and usability,
  directory navigation, file/filter presentation, filename editing, keyboard
  interaction and error/overwrite feedback. Qualify non-ASCII filenames and
  scaling. Preserve Stars' wildcard filters and open/save filename contracts;
  cover actual game/race open and save flows with sequential headless tests and
  desktop checks. See [file dialogs](WIN32-FILE-DIALOGS.md).
- **Printing removed:** the desktop client no longer exports PDFs or submits
  printer jobs. Its backend, UI and dedicated tests have been removed.
- **Control qualification:** owner-drawn lists now send focus actions, including
  the empty-list focus indicator used by Stars. Shared SDK checks cover nonempty
  focus and notification ordering; native checks cover empty painting and
  callback mutation/destruction. Single-selection owner-drawn rows also send
  synchronous selection actions, including keyboard changes. Multi-selection
  action sequences, broader drawing state, notification and undo edges remain. Edit undo now groups adjacent Backspace/Delete operations
  and retains history when insertion is rejected at the text limit; shared SDK
  tests cover these boundaries. Upper/lower edit styles now normalize initial
  and programmatically set text too. Empty/read-only undo now preserves SDK
  return, selection, history and notification contracts. Text-changing undo/redo
  now sets modified state and selects restored ranges with SDK notification
  ordering. See [control qualification](WIN32-CONTROL-QUALIFICATION.md).

Loaded-game workflow tests now cover research commit/reopen/restore and
production edit/cancel/commit/reopen, battle-plan checkbox/tactic changes and
player-relation radio changes through hierarchy inspection and SDL input.
Ship-design copy/cancel/accept, rename/cancel/accept and deletion checks also
pass headless/private-X11 qualification. They exposed default OK/Cancel commands
prematurely ending the modal; default handling now leaves termination to the
application. A dedicated fleet profile checks Merge list selection, Cancel
without fleet changes and acceptance preserving aggregate ships/cargo/fuel.
The fleet profile also checks Repeat Orders persistence/restoration and Split
transfer/Cancel/OK with conserved ship/cargo/fuel totals. Hull/component editing,
starbase design, broader cargo transfers and route editing remain outstanding.
Planet/fleet mineral transfer now has Cancel/accept/reverse checks, and waypoint
task changes have commit/reselection/restoration checks. Four built-in transport
presets now have real popup-input assertions, and scanner Shift-click append,
destination dragging and waypoint-list deletion restore the original order.
Multiple route legs, Ctrl gestures and customized presets remain unqualified. Combined workflow
qualification exposed paint starvation from empty scrollbar geometry; the
handler now validates pending paint even for zero-width/height controls.
The private message viewer now settles after opening a long message.
Window placement compares the full extent, including scrollbar space, and
an edit repaint updates scrollbar ranges without requesting another edit
paint. The SDL edit test covers unchanged placement, scroll position, and
paint completion (#97).
Low-height fleet-panel reachability still needs layout qualification. Split
qualification exposed misaligned packed-button rectangles; drawing and tracking
now copy those rectangles before native access without widening records.
Relations are tested by temporarily switching the copied human/AI fixture to
multiplayer mode in memory; loading a multiplayer save remains unqualified.
They exposed and guard against modal default handling overwriting an application
cancellation result; see [goal evidence](LINUX-CLIENT-GOAL.md). Broader gameplay
workflows and the native tutorial remain outstanding.

These priorities remain subject to the completion evidence in the goal tracker. Basic API coverage stays
178/178 (100%); the work improves behavior and user experience.

## Unicode portability

UTF-8 text is implemented throughout the new client and host, including
catalog/data generation, resources, controls, rendering, clipboard and settings.
Format 2.85 explicitly identifies UTF-8 saves. Older game, turn, history and
orders files remain unsupported; 2.49–2.84 race designs are the bounded import
exception. Protected legacy races require a replacement password before save
or direct New Game use. Managed import persists the converted UTF-8 names and
replacement password in format 2.85 even when optional customization is cancelled;
it retains the original source file unchanged. Native paths must round-trip losslessly, and fixed text
fields retain byte budgets. See
[encoding contracts](UNICODE-BOUNDARIES.md) and
[ADR 0002](adr/0002-utf8-application-text.md). Translation, shaping,
bidirectional layout and grapheme editing remain separate work.

Race-library load, edit, import, duplicate and export stop on cancelled or
rejected race reads, preserving the current design, destination and source files.

Password creation and changes use the same 15-byte UTF-8 limit as login and
the command line. Oversized user input is rejected as a whole with a re-entry
warning, while ordinary text fields retain their truncation behavior.
Generated fleet names, clipped pane titles and bounded wrapper labels preserve
complete code points as well; byte counts remain the public API convention.
Message-format expansion is bounded by its existing 256-byte buffer; printf
output truncated at its 1024-byte contract also ends at a code-point boundary.
Name readers use the actual record extent, including orders; compressed bytes
are never retried as raw text. Player-message readers validate decoded UTF-8
and raw terminators before retaining a message.
Editing a retained raw message compares its absolute byte count, preserving
unchanged uncompressible UTF-8 messages without an out-of-bounds comparison.
Rejected battle-plan text leaves the existing plan and plan count unchanged.
The battle-plan writer reserves the extra raw-name marker byte, allowing
31-byte uncompressible UTF-8 names to round trip without a stack overrun.
Wrapper text setters and file/print inputs reject malformed UTF-8, including
resolved picker directories whose native bytes are unsupported.
Scanner JSON exports validate and preserve UTF-8 names directly; no legacy
byte-to-Unicode mapping remains in their encoder.
Universe definitions validate their whole text and native file size before
parsing, retain the 16000-byte limit and accept an optional UTF-8 BOM.

## 2.8 (released)

Work proceeded in this order:

1. Native regression baseline and 2.8 repository rules (done).
2. Product versioning from git tags and build numbers (done).
3. Reverting the Win16 parity emulation, one commit each (done).
4. Replacing the `win16defines.h` shims with native Win32 code, one group at
   a time, behavior-neutral (done; what the port still needs is in
   `native.h`/`native.c` and `nativeui.h`/`nativeui.c`).
5. Original bug fixes from [KNOWN-BUGS.md](KNOWN-BUGS.md) (below).

## 5. Bug fixes

Every fix follows the same steps, in one commit:

1. Add a unit test that reproduces the bug and fails on the current code.
   This is what turns a "located" mechanism into a confirmed bug.
2. Fix it. The test passes.
3. Regenerate the native regression baseline for any scenario that moves
   (`tests/scaffold/REGRESSION.md`, "Update the native baseline") and name
   the moved scenarios and first turn in the commit message.
4. Add a `CHANGELOG.md` entry (mark it **host results** if turn generation
   changes), update the bug's entry in [KNOWN-BUGS.md](KNOWN-BUGS.md), and
   update its row below.

Fixes apply whenever a 2.8 host generates the turn; there is no rules option.
File records don't change, so a 2.8 host can take over a 2.6j game; 2.8
writes file version 2.84, which 2.6j refuses.

The balance items in [KNOWN-BUGS.md](KNOWN-BUGS.md) (chaff, battle board
overload, 0.2% minimum damage, profitable scrapping, mine damage allocation)
are legitimate strategy and stay as they are. Split fleet dodge keeps the
jrc4 retargeting (done). False public scores was on this list; it is fixed
as an exploit.

### 5.1 Unit test harness (done)

Ported the acutest setup from the earlier `stars-decompile` effort; see
[tests/unit/README.md](../tests/unit/README.md). The game sources build once
as the `stars_core` and `stars_ui` object libraries, linked into `stars.exe`
and into one acutest executable per `tests/unit/test_<file>.c`. CTest runs
the tests under Wine (`make test-unit`, and the unit-test CI workflow); 2.9
also builds those that need no windows natively (`make test-host`). Acutest
runs each test in its own process, so tests start from fresh globals.

- Function tests call one function with crafted inputs.
- Turn tests use `stars_test.h` to create a tiny game (optionally with AI
  players), load the host file and generate turns.
- The native-port checks moved into `test_native_ports.c`.

Turn-test setup helpers so far: `LpplStarsTestHomeworld`,
`LpflStarsTestAddFleet` and `FStarsTestSaveHost`. Add planet, minefield
and order helpers as fixes need them.

### 5.2 Confirmed in code: test, then fix

`EnsureMacintiStarbaseDesigns` now receives the full ten-slot recycle table.
The 80-turn host CLI workflow exercises the slots that bounds-checked builds
previously rejected.

The publication file-limit campaign allows up to five minutes to generate
its 700-turn fixture on disk, with a separate CTest limit that covers setup
and the rollback and retry checks (#184).

| Bug | Mechanism | Test | Status |
| --- | --- | --- | --- |
| Cybertron starbase defenders | `ai4.c` `DoCyberAiTurn`: after `CheckAiShdefStatus(14, 15, …, &iLatestSBDefender, …)` the recycle clear tests and clears `iLatestDestroyer` again | turn | fixed (`test_ai4.c`) |
| North/South minefield immunity | `FIntersectCircleLine`: for a vertical route `yI = ptL1.y` instead of `ptC.y` | function | fixed (`test_utilgen.c`) |
| Space Dock armor overflow | `UpdateShdefCost`: armor slot strength overflows signed 16-bit `dpT` before the RS halving | function | fixed (`test_util.c`) |
| ISB vs IT gate scanning | `SetVisPFFleets`, `SetVisPFPlanets`, `SetVisPFThings`: `lRadius2 * lVis2` overflows 32 bits before `/ 10000` | function | fixed (`test_save.c`) |
| Repair after gating | `Merge2Fleets` drops the merged fleet's `fNoHeal` before `HealShips` | function | fixed (`test_ship.c`) |
| Exploding minefield dodge | `ThingDecay` sets `fBombed` even when the fleet was immune | function | fixed (`test_turn2.c`) |
| Colonization module check | `SatisfyOrders` colonize task doesn't test `cItem > 0` | turn | fixed (`test_turn3.c`) |
| 32k ships per fleet | `Merge2Fleets` adds into `int16_t rgcsh` without a limit; `FFleetMergeAll` clamps to 32766 and loses ships | function | fixed (`test_ship.c`) |
| "Stuck" pursuit | `MoveFleets` marks the pursued fleet `fDone` though it has its own pursuit | function | fixed (`test_turn.c`) |
| SS pop steal | `SatisfyOrders` transport load sets `fDone` but still loads colonists or fuel it may only steal; the binary never uses its "attempted to shanghai colonists" and "attempted to steal fuel" messages (0x124, 0x125) | turn | fixed (`test_turn3.c`) |
| Mineral upload | `FRunLogRecord` destroys cargo another player's fleet can't hold after taking it from the source | function | fixed (`test_log.c`) |
| Claim Adjuster turn files | `FWriteDataFile` raises every included player's record to full detail for a CA player so it carries their habitat (`DrawMineSurvey` ally planet values), which also sends their tech, research, traits, production template and relations | turn | fixed (`test_save.c`) |
| Target list overload | `ScannerWndProc`, `ClickInShipOrders` popups stop at 100 entries | UI | fixed (no unit test) |
| Race file corruption | `RaceWizardDlg1` reads the names without clearing their buffers, `IRaceChecksum` covers the stale bytes after the terminator, and `ReadRtPlr` zeroes them on load | function | fixed (`test_race.c`) |
| Turn-file knowledge leaks | `FWriteDataFile` writes whole `THING` records, so a player's file carries other players' bits in the Mystery Trader, minefield and wormhole masks and the trader's part (see [TOTALHOST.md](TOTALHOST.md)) | function | fixed (`test_save.c`) |
| False public scores | `CalcPlayerScore` reads populations after waypoint 1 cargo moves, not as they produced | turn | fixed (`test_turn2.c`) |
| Genesis stock write-back | `FBuildObject` clears the planet and the working production minerals at rebirth | production | [fixed](KNOWN-BUGS.md#genesis-stock-write-back--fixed) (#157) |

### 5.3 Needs reproduction first

Build the reported setup as a turn test. If it misbehaves, find the cause
and move the bug to 5.2. If it doesn't, record that in
[KNOWN-BUGS.md](KNOWN-BUGS.md). The release notes in
[26JFIN.txt](26JFIN.txt) list the original developers' fixes through 2.6j
(2.6 and 2.7 shared code: one was the CD release with battle sounds, the
other the serial-unlocked shareware), which can point at causes.

| Bug | Starting point (see KNOWN-BUGS.md) | Status |
| --- | --- | --- |
| Race habitat growth hit test | Growth arrows now bypass the three-axis immunity lookup in `IrcRaceDlgHitTest`. | [Fixed and covered by the SDL race dialog test](KNOWN-BUGS.md#race-habitat-growth-hit-test--fixed). |
| Production editor queue sanitization | `InitProduction` overlapping `memcpy` and diverging logical/physical row cursors; [mechanism and evidence](KNOWN-BUGS.md#production-editor-queue-sanitization--located-on-main) | current source fixtures confirm the defined cursor case and flag overlap before executing it; full UI trigger, original comparison and repair open |
| Planet queue capacity wrap | `FLookupPlanet` count+2 growth narrows the maximum header, then `FDupPlanet` can allocate too little for active rows; [mechanism and evidence](KNOWN-BUGS.md#planet-queue-capacity-wrap--located-on-main) | guarded source write/read chain confirms counts 254/255 and undersized requests; actual host partial prepend also confirms 255-row header wrapping/missing spare; full allocator/UI reachability, original comparison and separately scoped repair open |
| Forecast helper side effects | `EstimateItemProdSched` inherits generating/RNG context and apply=true mining touches live AR remote miners; actual builder can emit alchemy messages; [mechanisms](KNOWN-BUGS.md#forecast-helper-side-effects--located-on-main) | source fixtures confirm native RNG/fleet/message effects; full UI/AI contexts, original comparison and separately scoped behavior decision open |
| East/West speed bump immunity | `FTravelThroughMineFields`, `FIntersectCircleLine` horizontal case | not reproduced (`test_turn.c`) |
| Cheap starbase (UltraStation variant) | `PROD.pct` against edited designs | fixed (`test_log.c`): a design change or deletion clears queued progress |
| [freepop] hack | `COLDROP` replay in `FRunLogRecord` | open |
| Random race | `RaceWizardDlg1` template persistence | fixed (`test_race.c`) |
| AR starter colonies | starter-base queue entry in `Produce` | open |
| Sappers fail to close to range 2 | `DpFromPtokBrcToBrc` move scoring | open |
| WP0 pop reload ignored | pending drops vs colonize task | open |
| Crash Stars | base-design indices in battle and minefield damage; TotalHost's warning points at a fleet refuelling at the last player's 10th base design ([TOTALHOST.md](TOTALHOST.md)). `FuelFleets` indexes base designs correctly, and the AI's `isb + 2` upgrade check in `aiutil.c` stays within the ten slots | open |
| Starbase friendly fire | `CplrBattle` attack masks (already changed by the native repair) | not reproduced in 2.8 (`test_battle.c`) |
| VCR shields and point of view | `RegenShield`, `UpdateShdefCost` use of `idPlayer` | open |
| Stargate mineral transmutation | the 2.70i notes list "Fixed mineral transmutation bug when unloading for stargate jumps"; 26JFIN.txt's copy of that list omits it. Check `FStargateJump`'s cargo unloading. `MoveFleets` unloads each mineral into the same type on the source planet before the jump, and `FStargateJump` doesn't touch cargo | open |

Font problems on non-English Windows and the Netscape attachment corruption
are outside the game code and are not planned.

## Other

- **Tutorial drawing artifact:** an automated tutorial run sometimes drew
  black squares on selected planets, around turn 26 (year 2426). The
  pre-cleanup build did it too, and it hasn't been reproduced by hand. A
  full run after the step 4 cleanup didn't show it; close this after a few
  more clean runs. The likely draw sites are the selected-planet marker in
  `scan.c` `DrawScanner` (an 11×11 `SRCAND` mask, then an `SRCPAINT` color
  blit) and the starbase and stargate indicators (a 5×5 `BLACKNESS`
  `PatBlt`, then a `PATCOPY` fill). Tracking it down needs screenshot
  capture in the tutorial runner. macOS Wine's GDI capture returns blank
  images, so use another capture method or a Linux/Xvfb run.
- **Mouse wheel and panning:** the wheel zooms the scanner at the cursor,
  scrolls the report tables and goes to the window under the cursor, and
  left-drag pans the scanner. Message-pane wheel navigation and scrolling
  expanded planet/fleet sections are also implemented and tested; see
  [UI polish](UI-POLISH.md).


The year-2411 native tutorial development found and repaired an owner-drawn
combo repaint loop: read-only row queries invalidated its popup while painting,
starving timers. The combo regression now checks query-driven drawing leaves
no pending popup damage. Qualification passes 103 fatal sanitizer tests,
51 Windows unit/reference tests, the full 519-match native regression and all
four Release tutorial profiles; see the [goal report](LINUX-CLIENT-GOAL.md).
No game baseline changes.

The initial Unicode filename/password boundary work is superseded on main by
UTF-8 throughout and format 2.85. See [encoding contracts](UNICODE-BOUNDARIES.md).
Legacy settings migration is deliberately omitted; fresh UTF-8 settings are
used. Shaping and Windows/Linux/macOS platform qualification remain separate
from the encoding contract.

The SDL wrapper now also builds natively on Windows x64 through MSYS2 UCRT64,
with separate SDK and wrapper symbols, Unicode filesystem services and portable
DLL packaging; see [Windows SDL3](WINDOWS-SDL3.md). Windows ARM64/32-bit and
MSVC qualification, native chooser/printer integration and a public Rust FFI
remain open. Save layouts and the native regression baseline stay unchanged.
The SDL Windows headless checks include actual New Game save-picker workflows;
the separate SDK reference suite
still has native desktop failures, including the Unicode caption/password
probe in `test_native_fileui`. Their results are recorded in the Windows SDL
build guide rather than treated as passing Windows SDK qualification.
