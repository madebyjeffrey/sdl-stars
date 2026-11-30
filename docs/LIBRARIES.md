# C++ library organization

This records the first six library-organization passes, based
on `develop` at `36d14e09`. It covers the C++ desktop and command-line host.
The Rust projects under `beyond` are separate.

Status: implemented, with macOS verification results recorded below. The
[subsequent coverage review](LIBRARY-TEST-COVERAGE.md) measures the extracted
libraries, adds boundary/failure tests, and records broader UI failures and
environment limits; the full suite is not green.

The later tab-control migration retains the old implementation as strict C++20
in `compat/win32/src/tab.cpp`, compiled by `stars_win32` and exercised by
`win32_tab`. It remains unregistered in normal application use. Both policy
checks now pass on the actual working tree, and the host suite passes 32/32;
earlier `tab.c` failures below are historical verification records.

## First pass: production libraries

1. Give the desktop UI a production static-library target, `stars_ui`, owning
   the existing UI sources and generated tutorial text.
2. Introduce `stars_desktop`, an interface target that assembles the core,
   desktop UI and SDL wrapper. Applications and linked desktop tests consume
   this target instead of repeating its implementation dependencies.
3. Retain `stars_core` as an object library and the existing platform static
   libraries. Preserve the SDL-free host and all existing source filenames.
4. Update the compiler-policy inventory for the production UI target. Keep
   its rejection of private production test clones.
5. Build SDL Debug; run native and host regressions, desktop and host unit
   tests, tutorial checkpoints and build-policy checks. Record actual results.

## Target ownership

| Target | Kind | Responsibility and consumers |
| --- | --- | --- |
| `stars_core` | Object library | Game state, rules, AI, universe creation, turn generation, game-file handling, game catalogs and the game-facing `native.cpp` adapter. Used directly by the host and assembled into desktop consumers. |
| `stars_ui` | Static library | Desktop workflows, dialogs, scanner, editors, reports, tutorial and implementations of the interaction functions in `src/core/ui.h`. |
| `stars_battlelab` | Static library | Experiment validation and isolated combat sessions using the production core. Exports `stars.battlelab`; the workbench links it with `stars_desktop`, and host tests link it with `stars_core` and `hostui.cpp`. |
| `stars_win32` | Static library | SDL-backed controls, rendering, input, audio and native desktop integration. No game-rule ownership. |
| `stars_controls` | Static library | Typed references, notification routing, custom-control hosting and layout interfaces above the wrapper. No game-state dependency; see [C++ controls](CPP-CONTROLS.md). |
| `stars_archive` | Static library | ZIP import/export using filesystem, encoding and zlib services, without game sessions or SDL. Used privately by the UI and directly by standalone archive tests. |
| `stars_library_storage` | Static library | Managed-library metadata, file copying, tree deletion and import-stage cleanup, including existing I/O providers. Used privately by the UI and directly by standalone storage/copy tests. |
| `stars_file_inspection` | Static library | Game-file envelope and record-framing inspection, using shared record types/codecs and filesystem I/O without linking simulation or desktop code. |
| `stars_filesystem` | Static library | Native paths, file streams and durable publication. |
| `stars_encoding` | Static library | UTF-8 validation and encoding conversion. |
| `stars_format` | Static library | Native text formatting. |
| `stars_errors` | Static library | Error state and callback failure delivery shared by the game and runtime. |
| `stars_desktop` | Interface target | Complete desktop composition, including core object files and the UI's transitive runtime dependencies. |
| `stars_options` | Interface target | Shared compiler policy, sanitizers and error support. |
| `stars_game_headers` | Interface target | Core/platform header paths and generated game headers, with no desktop include paths. |
| `stars_ui_headers` | Interface target | Desktop header paths plus game, resource, wrapper and SDL declarations. |
| `stars_resource_headers` | Interface target | Resource and generated version header paths, also usable by independent Windows SDK reference targets. |

`stars-sdl` supplies the desktop entry point and links `stars_desktop`.
`stars-host` links `stars_core` and supplies `hostui.cpp`, with no SDL dependency.
Desktop tests use the same `stars_desktop` composition as the application;
wrapper-only tests continue to link `stars_win32`.

## Linking and interface limits

The core calls interaction functions supplied by the desktop or headless host,
while the desktop calls the core. Keeping core object files explicitly in each
final executable avoids a pair of mutually dependent static archives and
platform-specific archive rescanning. CMake interface links to an object
library carry usage requirements but do not carry its object files, so
`stars_desktop` explicitly forwards `$<TARGET_OBJECTS:stars_core>` as well.
Consumers link `stars_desktop` alone; they must not also add core objects.

The UI archive declares its compilation and runtime dependencies. Its private
wrapper implementation include path and ZIP implementation dependency stay
private. Existing game and wrapper headers remain exposed to desktop callers.

These passes do not narrow `common.h`, change `APPSESSION`, replace `ui.h`, or
claim an independently loadable game library. Header usage is now explicit,
but the game declarations themselves remain broad. A future core interface
should expose game operations and explicit interaction providers before a
shared-library ABI is introduced.

## Second pass: header dependencies

Plan:

1. Separate shared compiler policy (`stars_options`) from game header usage
   (`stars_game_headers`) and desktop header usage (`stars_ui_headers`).
2. Give resource consumers a wrapper-independent `stars_resource_headers`
   target so native Windows SDK reference builds retain their resource paths.
3. Compile core/platform header checks without any desktop header paths, even
   in SDL builds. Desktop header checks explicitly opt into the desktop set.
4. Audit core/host compiler commands to reject desktop paths and the SDL UI
   definition; exercise the rejection through the existing policy tests.
5. Rebuild and repeat the required runtime/regression checks. Keep all source
   functions, file contracts and baselines unchanged.

Status: implemented. Core and host consumers use `stars_game_headers`;
desktop consumers inherit `stars_ui_headers` from `stars_ui`. Resource paths
are declared independently so native SDK references never inherit the wrapper.
`stars-cpp-header-checks` now compiles only core/platform headers;
`stars-cpp-desktop-header-checks` compiles the desktop and wrapper headers.
Both retain the standard-header-before/after probes and inventory checks.

The compiler-manifest audit rejects desktop and resource include paths or
`STARS_UI_SDL` on core sources, host sources, `native.cpp` and core/platform
header probes. Negative policy cases exercise desktop paths, wrapper paths,
resource paths and the UI definition. This is a build dependency check, not
a claim that game interfaces are independent of all presentation concepts.

## Third pass: archive transport

Plan: move `libraryzip.cpp` and its standalone header into `src/platform`,
build them as `stars_archive`, remove `APPSESSION` from archive creation,
and share state-independent directory enumeration through `stars_filesystem`.
The game enumeration adapter retains its existing session-aware callbacks.
Native file convenience functions move to the filesystem module unchanged;
bounded formatting belongs to `nativeformat.h`.

Verify stored and deflated ZIP interoperability, UTF-8 names, nested and empty
files, rejected names and malformed records, overwrite refusal and failed
publication cleanup through a standalone archive consumer. Run the desktop
export/import workflow and the required unit/tutorial/regression checks.
Preserve archive limits, enumeration order, saved records and baselines.

Status: implemented and locally qualified. The archive header exposes only
UTF-8 path views and existing result codes. The filesystem library owns the
state-independent helpers; `native.h` includes their declarations for existing
game callers. `stars_archive` is built for desktop or test configurations;
a production host build without tests does not require zlib.

The archive consumer links only `stars_archive`, with no game or desktop
include paths. Compiler-manifest checks enforce that boundary and reject
private archive clones. Extraction still requires a caller-owned staging
directory and caller cleanup after failure; managed game validation and
publication remain desktop workflow responsibilities.

## Fourth pass: managed-library storage

Plan: move metadata reading/writing and file-copy operations from
`libraryui.cpp` into `src/platform/library_storage.cpp`, built as
`stars_library_storage`. Move `library_file_io.cpp` and its header alongside
them, preserving the existing production defaults and fault providers. Keep
dialogs, session state, game validation and collection workflows in the UI.

Preserve metadata schemas, output buffers, partial-failure behavior, stream
ownership and copy cleanup. Compile the existing copy witness directly against
the storage library, and check metadata with independent byte fixtures. Run
the desktop library workflows and the required regression/unit/tutorial checks.

Status: implemented; local verification is recorded below. All five extracted function
bodies are unchanged. The header records that metadata read outputs are usable
only on success, writes require validated names and serialized access to a
directory, and stream-copy calls consume both supplied streams. This pass does
not make the entire managed-library workflow independently reusable.

The production host without tests still does not build this library. Test
configurations build storage and copy consumers without core or desktop
headers; the compiler-policy checks enforce that constraint.

## Fifth pass: game-file inspection

Plan: move `FInspectImportFile` and its two wire-reading helpers out of
`libraryui.cpp` into `src/core/libraryinspect.cpp`, built as
`stars_file_inspection`. Move their result/request types and declarations into
`libraryinspect.h`, preserving names, types, read order and validation rules.
The desktop consumes this library privately; a standalone consumer exercises
the same implementation without core object files or SDL.

Status: implemented; local verification is recorded below. The inspector requires shared
game record declarations but neither an `APPSESSION` nor active game state.
It retains the existing request-dependent handling of multi-turn trailers.
The public header distinguishes structural inspection from semantic validation
of game payloads. The stream helpers borrow the caller's stream and advance
its position without closing it. Loading, decryption, game-rule validation and
generated-file checks remain with their existing owners.

Verify real native-baseline files and independently constructed records,
including optional metadata fields, wrong identity/type/version, truncated
records, bad EOFs, trailing bytes and XY length limits. Repeat the required
regression, unit and tutorial checks and the desktop library workflows.

## Sixth pass: deletion and staging cleanup

Plan: move managed-tree removal and the two existing import cleanup paths into
`stars_library_storage`, alongside metadata and copying. Remove their unused
`APPSESSION` arguments and use state-independent directory callbacks. Update
the publication provider and its linked witness together; leave confirmation,
recent-file bookkeeping and active-session decisions in the UI.

Status: implemented; local verification is recorded below. The original distinctions are
preserved: managed-tree deletion reports failures and may leave a partially
removed tree; shallow import cleanup is best effort and only attempts one
child level; recursive staging cleanup retains its existing callback-stop
semantics. Recursive deletion inspects final-component links before descent.
This does not add path-admission checks or strengthen cleanup guarantees.

Extend the standalone storage tests with nested/empty trees, Unicode names,
root and child links, dangling links, cycles, injected removal failures,
retry after failure, missing entries and path-format limits. POSIX link cases
run locally; Windows link creation still needs separate platform qualification.
Run the publication witness, desktop library workflows, full regressions,
unit tests and tutorial smoke checkpoint.

## Later extractions

Managed game/race collection operations are a candidate to extract from
`libraryui.cpp`, with dialogs retained in the UI. Record codecs are another
candidate, but full game loading also invokes game rules. Rules, simulation
and AI should remain together until their interfaces can express state,
ordering and RNG requirements without mutual library dependencies.

These are future candidates, not changes in this pass. Functional ownership
and its evidence remain in the [module map](../spec/README.md).

## First-pass verification

Local verification on 2026-11-15:

| Check | Result |
| --- | --- |
| `cmake --preset macos-sdl-debug` and matching build | Passed, including `libstars_ui.a` and all desktop consumers; no compiler warnings. |
| `make test-unit` | All 18 desktop unit programs passed. |
| `make tutorial` | Available SDL tutorial smoke checkpoint passed; full walkthrough coverage remains unfinished. |
| `make regression` | All nine scenarios through turn 150: 519 matches, 25 existing unused-storage warnings, zero differences/errors or skipped reference inputs. |
| `make regression-host` | Same 519 matches and 25 warnings; zero differences/errors or skipped reference inputs. |
| `make test-host` | 27 of 29 checks passed, including all 16 host unit programs. Two policy checks reject the pre-existing untracked `compat/win32/src/tab.c`. |
| Desktop `ctest -L 'build\|witness'` | 36 of 38 checks passed, including all 26 linked witnesses. The same two policy checks reject `tab.c`. |
| Isolated compiler-manifest and routing-policy checks | Both checks passed for desktop and host manifests using a copy of tracked source files, including this change. Untracked files were omitted from that copy; `tab.c` in the working tree was untouched. Manifest paths were relocated to the copy. |

The isolated desktop manifest accounts for 159 owned C++ sources and 164
standalone headers; the host manifest accounts for 61 sources and 87 headers.
The negative routing cases include the new `stars_ui` production name.
The working-tree policy failures remain visible rather than being waived.

Go's cache was redirected to `dist/go-build-cache` because the default user
cache was outside the writable sandbox. The host's Python environment reused
the already installed PyYAML 6.0.3 from the desktop environment because package
downloads were unavailable. These are build-local changes only.

No production function bodies, record layouts, catalog IDs or regression
baselines changed in this pass. Existing unrelated working-tree edits were
left in place. Linux and Windows builds have not been run locally.

## Second-pass verification

The macOS SDL Debug rebuild passed without compiler warnings. Effective
compiler commands confirm that core, host and core header probes lack desktop
include paths and `STARS_UI_SDL`; desktop probes explicitly receive both.

`make test-unit` again passed all 18 programs, and `make tutorial` passed the
available smoke checkpoint. `make regression` and `make regression-host` each
matched all 519 files across nine scenarios through turn 150, with the same
25 unused-storage warnings and no differences/errors or skipped inputs.

`make test-host` again passed 27 of 29 checks, including all 16 host unit
programs; the two policy failures still identify the untouched untracked
`tab.c`. Desktop build/witness checks passed 36 of 38, including all 26 linked
witnesses; the same two policy checks failed on `tab.c`.
Both expanded policy checks passed for desktop and host manifests
using the isolated tracked-source copy described above. No baseline changes
were made. Linux and Windows execution remain unqualified locally.

## Third-pass verification

Local verification on 2026-11-16:

| Check | Result |
| --- | --- |
| macOS SDL Debug configure/build | Passed, including the archive library and standalone consumer. |
| Standalone archive and filesystem contract tests | Both passed; ZIP tests use Python's independent reader/writer for stored and deflated entries, UTF-8 paths, malformed archives and failed-publication cleanup. |
| `make test-unit` and `make tutorial` | All 18 desktop unit programs and the available tutorial smoke checkpoint passed. |
| `win32_client_game_export_dummy` | Desktop export/import workflow passed. |
| `make regression` and `make regression-host` | Each matched 519 baseline files across nine scenarios through turn 150, with 25 existing unused-storage warnings and zero differences/errors or skipped inputs. |
| `make test-host` | 28 of 30 checks passed, including all 16 host unit programs and the archive/filesystem contracts. Two policy checks reject the existing `compat/win32/src/tab.c`, now tracked in commit `8f9d9774`. |
| Desktop compiler-manifest and routing-policy checks | Both fail on the same existing `tab.c`. |
| Isolated compiler-manifest and routing-policy checks | Both passed for desktop and host after copying current sources and relocating manifests, omitting only `tab.c`. The repository file was untouched. |
| Specification links and requirement IDs | 3,177 links/includes and 785 IDs checked without errors. |

The standalone archive executable links only system C/C++ libraries and zlib
on macOS. No save layouts, game behavior or regression baselines changed.
Linux and Windows execution remain unqualified locally.

## Fourth-pass verification

The macOS SDL Debug configure/build passed without compiler warnings. All five
extracted bodies match the pre-pass source exactly, apart from removing internal
linkage on the functions now called through the storage header. No save layouts,
game behavior or regression baselines were changed.

The standalone storage test passed in both desktop and host configurations.
Independent metadata fixtures cover schema 1 compatibility, schema 2 bytes and
UTF-8 names, invalid fields, insufficient output buffers, blocked temporary
creation and failed replacement. The existing copy witness retains all 48
read/write/close/cleanup cases. Its executable and the metadata consumer link
only system C/C++ libraries on macOS. The linked publication-controller witness
also passed with the extracted production storage implementation.

`make test-unit` passed all 18 desktop programs and `make tutorial` passed the
available smoke checkpoint. Native and host regressions each matched all 519
files across nine scenarios through turn 150, with the same 25 unused-storage
warnings and no differences/errors or skipped inputs. `make test-host` passed
29 of 31 tests; its two policy failures still identify the existing tracked
`compat/win32/src/tab.c`.

Five desktop workflows passed: game export/import, import safety, deletion,
race-library operations and host-library operations. The broader new-game test
failed at gameplay workflow 7, step 2 (the battle-plan tactic dropdown). A
separate build of pre-pass commit `1a6b1250`, supplemented only with its four
omitted archive source/test files, reproduces the same failure at the same
step. That failure predates this extraction; it remains unresolved here.

The expanded compiler-manifest and routing-policy checks pass for both desktop
and host manifests in a copy of the current sources omitting only `tab.c`;
the repository file is unchanged. The actual desktop checks retain the same
two failures. Specification checks cover 3,181 links/includes and 785 IDs with
no errors. Linux and Windows execution remain unqualified locally.

## Fifth-pass verification

The macOS SDL Debug configure/build passed without compiler warnings. The
three extracted function bodies match the pre-pass source exactly; only the
two wire-reader helpers changed from internal linkage to declarations shared
with existing UI callers. Record types, formats and regression baselines are
unchanged.

`test_file_inspection_contract` passed in desktop and host builds. It covers
real native-baseline `.xy`, `.hst`, `.m1` and `.m2` files; independently built
host/turn/orders/history/universe records; optional turn/generation fields;
multi-turn trailer selection; invalid BOF fields; truncated records; bad EOF
lengths; trailing bytes; and universe-size limits. The standalone executable
links only system C/C++ libraries on macOS, without simulation objects or SDL.

All 18 desktop unit programs and the available tutorial smoke checkpoint
passed. Native and host regressions each matched 519 files across nine
scenarios through turn 150, with 25 existing unused-storage warnings and zero
differences/errors or skipped inputs. The linked publication-controller
witness passed. `make test-host` passed 30 of 32 checks; its two policy failures
still identify the existing tracked `compat/win32/src/tab.c`.

The expanded compiler-manifest and routing-policy checks passed for desktop
and host manifests in an isolated copy omitting only `tab.c`; the repository
file was untouched. Specification checks covered 3,185 links/includes and
785 requirement IDs without errors. Linux and Windows execution remain
unqualified locally.

Game export/import, import safety, deletion, race-library and host-library
workflows all passed. The broader new-game test again reached the existing
battle-plan dropdown failure at gameplay workflow 7, step 2, reproduced on
the pre-extraction snapshot during pass four. Desktop policy checks still
fail on `tab.c`. No new failure was observed in this pass.

## Sixth-pass verification

The macOS SDL Debug build passed without compiler warnings. The move retains
path limits, inspection/removal order, callback-stop handling and failure flags;
session arguments are removed and directory callbacks now use the existing
state-independent enumerator. The publication provider and linked witness use
the same updated signature. No save layouts or regression baselines changed.

The expanded storage contract passed in desktop and host builds. It checks
nested/empty directories, Unicode names, files, missing roots, root/child links,
dangling links and cycles, failed removal with a retained file, successful
retry, shallow versus recursive cleanup, and formatting limits. Link cases ran
on macOS; Windows link creation is not covered by this run. Fault injection uses
the existing native publication provider, avoiding permission-dependent tests.
The linked publication-controller witness passed without changing its expected
control-flow traces.

All 18 desktop unit programs and the available tutorial smoke checkpoint passed.
Native and host regressions each matched 519 files across nine scenarios through
turn 150, with 25 existing unused-storage warnings and no differences/errors or
skipped inputs. `make test-host` passed 30 of 32 checks; the same two policy checks
reject the existing tracked `compat/win32/src/tab.c`. Both checks pass for desktop
and host manifests in an isolated copy omitting only that file; the repository
file is untouched. Specification checks cover 3,185 links/includes and 785 IDs
without errors. Linux and Windows execution remain unqualified locally.

All five targeted desktop workflows passed: game export/import, import safety,
managed-game deletion, race-library operations and host-library operations.
The desktop policy checks retain only the two `tab.c` failures. The broader
new-game/battle-plan failure recorded in passes four and five was not rerun in
this cleanup pass and remains unresolved.
