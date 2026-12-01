# C++ library test coverage review

## Assessment and scope

The extracted library implementations have strong happy-path and format-boundary
coverage, but line coverage substantially overstates their failure-path coverage.
The initial review increased measured branch coverage from **70.20% to 79.29%**
without changing production behavior. A follow-up fixes the ZIP temporary-file
ownership defect found during that review and raises coverage to **83.67%**.

This review covers the C++ library organization described in [LIBRARIES.md](LIBRARIES.md),
the tests supporting it, and the surrounding desktop/host verification. Rust
`beyond` is outside the scope. The initial additions were test harnesses,
independent fixtures and CI configuration. The follow-up changes archive failure
cleanup; game-file formats and turn-generation behavior remain unchanged.

Measurements were taken on macOS arm64 with Apple Clang 21.0.0
(`clang-2100.4.1.1`). HEAD was `1a6b1250`, **plus the pending library extraction
passes and tests**. HEAD alone cannot reproduce this working tree. The
[machine-readable receipt](LIBRARY-TEST-COVERAGE.json) records source hashes,
per-file counts and unit-case counts.

**Later policy cleanup:** the retained tab control has now been migrated to
`compat/win32/src/tab.cpp` and is compiled by the normal wrapper target. Both
compiler-policy checks pass on the actual tree, and the host suite passes
32/32. The earlier `tab.c` failures recorded below are historical. The new
`win32_tab` contract passes normally and under ASan/UBSan; the other previously
reported UI/PDF/leak limitations have not been requalified by this migration.

## ZIP ownership fix and additional coverage

`FZipLibraryDirectory` now records whether its exclusive temporary-file creation
succeeded. Failure cleanup uses that ownership flag, so a candidate pathname
alone never authorizes deletion. The flag is set before allocation or writing;
owned temporaries are still cleaned up on failure and successful publication
retains the existing behavior.

The new exhaustion regression was run before the fix and failed with
`Export deleted unowned temporary file exhausted.zip.tmp.999`. A separate
pre-fix reproduction confirmed that a 511-byte destination pathname could be
deleted when the temporary candidate truncated to the destination itself.
Both now preserve their original bytes. The contract also protects an empty
directory occupying the first candidate, which the old cleanup could remove.

Additional branch tests cover terminal `.`/`..` components, invalid directory
entries, destination/path formatting limits, short central headers and names,
unused compressed input after a valid DEFLATE stream, missing output roots,
occupied output directories and dangling links. POSIX cases exercise recursive
source-path overflow and FIFO rejection after creating an owned temporary,
checking source/destination preservation and removal of that temporary. Long
native paths, links and FIFOs are conditional on POSIX; the collision-exhaustion
and occupied-directory regressions are portable.

| Metric | After initial review | After ZIP fix and extra tests |
|---|---:|---:|
| Archive branch outcomes | 244 / 320 (76.25%) | 270 / 320 (84.38%) |
| Combined branch outcomes | 471 / 594 (79.29%) | 497 / 594 (83.67%) |
| Combined code regions | 671 / 721 (93.07%) | 680 / 721 (94.31%) |
| Combined lines | 529 / 547 (96.71%) | 531 / 549 (96.72%) |
| Executed functions | 37 / 37 | 37 / 37 |

The fix adds two mapped lines. Branch/region denominators remain unchanged;
26 additional branch outcomes are exercised, including the revised ownership
predicate. The same three standalone contracts and four ordinary harness
executables were measured in fresh `profiles-zip-fix` output, without mixing
old object-code mappings or deliberate pre-fix reproductions into the profile.
The JSON receipt retains the original measurements and adds a `zip_fix` entry
with the updated production hashes and metrics.

The following sections retain the initial review's measurements and broader
suite results for comparison. Follow-up verification is recorded separately
at the end of this report.

## Initial review: measured coverage

The denominator is exactly these four production translation units, compiled by
their ordinary CMake targets. Three standalone CTest contracts were run; the
storage contract also invokes the linked copy witness. Instrumentation used
Clang source-based coverage, with separate before/after profile directories and
all four harness executables supplied to `llvm-cov`.

| Production file | Lines before | Lines after | Branch outcomes before | Branch outcomes after |
|---|---:|---:|---:|---:|
| `src/platform/libraryzip.cpp` | 94.43% | 95.08% | 65.94% | 76.25% |
| `src/platform/library_storage.cpp` | 96.45% | 98.22% | 75.31% | 82.72% |
| `src/platform/library_file_io.cpp` | 100.00% | 100.00% | 100.00% | 100.00% |
| `src/core/libraryinspect.cpp` | 100.00% | 100.00% | 74.55% | 82.73% |
| **Combined** | **95.80%** | **96.71%** | **70.20%** | **79.29%** |

| Metric | Before | After | Change |
|---|---:|---:|---:|
| Covered lines | 524 / 547 | 529 / 547 | +5 |
| Covered branch outcomes | 417 / 594 | 471 / 594 | +54; +9.09 percentage points |
| Covered code regions | 647 / 721 | 671 / 721 | +24; 89.74% to 93.07% |
| Executed functions | 37 / 37 | 37 / 37 | Unchanged |

LLVM's function count includes its mapped helpers/lambdas; it is not the number
of exported library APIs. Branch counts are instrumented branch outcomes, not
independent requirements or test cases. Short-circuit predicates contribute
multiple outcomes. No coverage exclusions were added to improve the percentages.

These are **not whole-project coverage figures**. They exclude UI orchestration,
the simulation, common filesystem implementations, generated data and third-party
dependencies. The full regression, desktop workflows and sanitizer runs were
separate from the measured profiles. The deliberate failing ZIP collision
reproduction was also excluded. No project-wide percentage is inferred from
this sample.

## Tests added and the behaviors they protect

### Archive transport

`tests/compat/test_archive.py` uses Python's independent `zipfile` writer/reader
as its interoperability oracle. It calls the actual `stars_archive` library
through `tests/compat/archive.cpp`.

This pass adds:

- Twenty isolated ZIP field mutations: split-disk declarations, disk entry count,
  central-directory range/signature, comment length, empty/oversize names,
  unsupported compression, reparse attributes, local offset/signature/flags/
  method/name length/extra-field range, compressed-data range, stored-size
  disagreement and embedded NUL.
- The 4,096-entry accepted boundary and 4,097-entry rejection. These use empty
  directories, avoiding thousands of payload files.
- The 512 MiB declared aggregate limit, using nine directory records declaring
  64 MiB each. This exercises accounting and rejection without expanding or
  allocating a 512 MiB payload. It is not a memory-pressure test.
- A maximum-length 65,535-byte ZIP comment and an independent extra field,
  exercising tail-based EOCD discovery and extra-field skipping.
- Corrupt DEFLATE blocks, inconsistent expanded size and shortened compressed
  size, asserting failure before a payload file is published.
- A blocked parent directory, missing archive, empty/non-ZIP data and trailing
  bytes. Existing content must survive failed extraction.
- Successful export after a temporary-name collision, asserting that the
  pre-existing temporary file survives.

Existing tests already cover stored/deflated interoperability, binary and empty
files, nested Unicode paths, CRC failures, encrypted entries, legacy/unflagged
non-ASCII names, malformed UTF-8, per-entry size rejection, path traversal,
symlink entries, existing-file refusal and failed export publication.

The aggregate-limit test explicitly checks partial staging state: eight
directories can exist before rejection. Archive extraction is not a transaction;
its caller is responsible for cleaning staging on failure.

### File envelope inspection

`tests/compat/test_file_inspection.py` constructs records with Python `struct`,
independently of the production codec, and also reads four real native-baseline
files without modifying them. The harness links `stars_file_inspection`, without
simulation objects or SDL.

This pass adds:

- Every byte truncation of a complete turn-file fixture, including a missing EOF
  and a half header.
- Wrong BOF record kind and major version, in addition to the existing minor
  version, signature, game identity, player and type checks.
- Valid universe files with zero and 999 planet entries; 1,000 remains rejected.
- Wrong GAME payload size, wrong EOF kind/length and an undersized universe.
- Accepted zero-length and 1,023-byte unknown records when correctly framed.
  This documents that inspection does not validate gameplay payload semantics.
- Direct public header/BOF reader checks at every input length from zero to the
  exact wire size. The harness checks the stream position and closes it,
  verifying that these helpers leave ownership with their caller.

Existing tests cover host, player turn, orders, history and universe envelopes;
optional turn/generation requests; multi-turn trailer selection; record overruns;
trailing data; empty EOF variants; and native fixture compatibility.

### Metadata, copying and cleanup

`tests/compat/test_library_storage.py` exercises `stars_library_storage` using
real temporary directories. Faults use existing typed providers, without
private production clones or reliance on OS permission settings.

This pass adds:

- Exact-fit and one-byte-too-small metadata output spans, including a UTF-8 name
  whose byte count differs from its character count; empty exchange spans;
  schema-1 fallback truncation checks.
- A final line without a newline, a 254-byte name, embedded NUL fields, an
  overlong name and incomplete metadata.
- Truncating-copy short writes and failed closes, checking that failed targets
  are removed and the original source survives. An occupied target directory
  checks failure to open the destination without destroying its contents.
- Nested provider scopes, checking restoration of the outer short-write
  provider and then the native provider after scope exit.
- Nested deletion failure propagation, failure to remove an empty root, and
  metadata path-format overflow.

The existing linked copy witness contributes 48 cases: 15 real-stream boundary
cases and 33 read/write/close/cleanup receipt combinations. Its 8,192-byte block
boundaries and exclusive-create preservation checks complement the new
truncating-copy checks. Existing cleanup tests cover missing roots, nested and
hidden files, Unicode paths, shallow versus recursive cleanup, retry after
failure, and POSIX links including dangling links and cycles.

## Repository-wide test inventory and its limits

The current macOS desktop build registers **157 CTest entries**. Labels overlap;
their counts must not be added as independent tests.

| Layer | Inventory | What it establishes | Important limit |
|---|---|---|---|
| Desktop game unit tests | 18 programs, 200 enumerated Acutest cases | Crafted function inputs and selected turn/game-state behaviors | No measured whole-core branch coverage |
| Host tests | 32 CTest entries, including 16 game unit programs | SDL-free composition and portable contracts | Includes build-policy checks; not 32 gameplay scenarios |
| Linked witnesses | 26 desktop CTest entries | Production controllers/algorithms against independent expected results | Provider-scripted cases do not prove native I/O or crash durability |
| Compatibility/ownership tests | 75 `compat`, 88 `ownership`, 29 `leaks` labels | Wrapper semantics and resource ownership | Overlapping labels; native macOS leak checks are not Linux LSan |
| Client workflows | 38 `client`-labelled entries | Startup, dialogs, library workflows, rendering and other client contracts | Includes overlap with other labels; several workflows currently fail |
| Native regression | Nine scenarios through turn 150, 519 compared files | Deterministic simulation/save compatibility | One seed; checkpoint files are not independent scenarios |
| Host regression | Same scenarios and baseline | Headless behavior agrees with the native baseline | Shares fixtures and much production code with desktop |
| Tutorial | One available smoke CTest entry | Implemented SDL tutorial checkpoints | Full 80-page tutorial execution remains unfinished |
| Wire/build checks | Three wire and 12 desktop build labels | Record/layout/compiler/interface constraints | Static checks supplement, rather than replace, execution |

The 200 desktop unit cases are distributed as follows:

| Program area | Cases | Program area | Cases |
|---|---:|---|---:|
| AI4 | 1 | Battle | 4 |
| Encoding | 16 | Exceptions | 13 |
| Log | 21 | Memory | 11 |
| Native files | 4 | Native file UI | 11 |
| Native ports | 16 | Race | 13 |
| Report | 5 | Save | 26 |
| Ship | 8 | Turn | 11 |
| Turn2 | 3 | Turn3 | 4 |
| Util | 15 | Utilgen | 18 |

Case counts indicate inventory, not adequacy: a single turn test can exercise
many subsystems, while dozens of fault permutations may cover one narrow
controller. In particular, the publication witness scripts helper receipts;
it does not establish recursive copy correctness, admission rules, native
filesystem behavior, UI behavior or crash recovery by itself.

## Validation results

All **128 non-leak desktop CTest entries** were exercised across the broad run
and follow-up: **120 passed and eight failed**. The 29 native leak-tool entries
could not be qualified in this environment. This is not a green full-suite run.

- macOS SDL Debug build: passed, with no new compiler warnings.
- Standalone contracts: all three passed in the coverage, desktop and host builds.
- Local ASan/UBSan build: all three contracts passed against the ordinary
  instrumented production targets. `halt_on_error=1` was used; leak detection
  was disabled for this macOS run. This is not an LSan qualification.
- Full native and host regressions: each matched 519 files across nine scenarios
  through turn 150, with 25 existing unused-storage warnings, zero differences/
  errors and zero skipped inputs. No baselines were regenerated.
- Host CTest: 30/32 passed. Both failures reject the existing tracked,
  unbuilt `compat/win32/src/tab.c`: `test_cpp_compilation_manifest` and
  `test_cpp_test_routing_policy`.
- All 18 desktop unit programs (200 cases), all 26 linked witnesses, the five
  focused library workflows (export/import, import safety, deletion, race library
  and host library), and the available tutorial smoke test passed. The unit and
  tutorial selections also passed their explicit `make test-unit tutorial` run.
- The first native regression invocation could not write the default Go cache;
  rerunning with `GOCACHE` under `dist/` completed successfully.

| Failed desktop check | Observed failure | Classification/evidence |
|---|---|---|
| `test_cpp_compilation_manifest` | Owned source with migration extension: `compat/win32/src/tab.c` | Existing tracked, unbuilt file; same host failure |
| `test_cpp_test_routing_policy` | Its positive manifest check rejects the same `tab.c` | Same underlying policy failure; negative probes themselves passed |
| `win32_sdl_resource_popup` | Line 147: expected result 101 and enter/exit/init command counts | Repeated sequentially; identical failure on saved pre-pass-four build |
| `win32_client_continue_dummy` | Gameplay workflow 7, step 2, battle-plan tactic dropdown | Repeated sequentially; identical failure on saved pre-pass-four build |
| `win32_client_designer_dummy` | Gameplay workflow 20, step 5 | Repeated sequentially; identical failure on saved pre-pass-four build |
| `win32_client_newgame_dummy` | Reaches the same workflow 7, step 2 failure after earlier workflow checks | Reproduced in this run; pre-pass reproduction already recorded in library passes four/five |
| `win32_client_fileworkflow_dummy` | Python subprocess timeout after 75 seconds | Repeated sequentially; same timeout on saved pre-pass-four build; root cause not diagnosed |
| `win32_print_map` | `pdfinfo` executable missing | Application reported successful map printing; PDF page/pixel verification could not complete |

The saved pre-pass-four build uses the earlier source snapshot plus its required
archive files. It provides evidence that those failures precede the subsequent
storage/inspection/cleanup extraction passes, not proof of their exact root
causes. In particular, the file-workflow timeout is not dismissed as harmless.

The initial broad run used `-j 4`. Popup, Continue, designer and file-workflow
failures persisted when run with `-j 1`. The previously unrun serial profile
check passed; the serial print-map check exposed the missing PDF dependency.

Two macOS `leaks` checks timed out after reporting
`Couldn't get task port ... immediately after launch`; their underlying audio
and message-box harnesses printed success. The full run was interrupted when
the same tool limitation was continuing into another leak check. The remaining
leak checks were not completed. This reports the limitation without treating
ordinary harness success as proof of leak freedom. Local ASan/UBSan results
remain separate from that failed native leak-tool qualification.

## Fixed defect: failed ZIP export could delete another writer's temporary file

**Status: fixed in the ownership follow-up described above.** The following
records the original defect and its reproduction.

In `FZipLibraryDirectory`, the old cleanup scope removed `szTemp` whenever export
failed and the buffer was nonempty. The buffer contained the last candidate name,
even when exclusive creation never succeeded. If all 1,000 candidates existed,
the function returned failure but deleted candidate 999, which it did not own.
This logic predated the coverage additions.

Confirmed in a fresh process and temporary directory:

1. Create an empty source directory and an existing destination archive.
2. Create `out.zip.tmp.0` through `out.zip.tmp.999`, each containing a marker.
3. Invoke `stars-test-archive zip SOURCE out.zip`.
4. Observe result `0`, preserved destination archive, and missing
   `out.zip.tmp.999`. The other 999 temporary files remain.

The accepted-collision success test passed, demonstrating why checking only
successful retries missed the ownership failure. The failing pre-fix reproduction
was not folded into the initial passing coverage numbers or encoded as acceptable
behavior. The follow-up implements the ownership check and now asserts that
**all** occupied candidates survive failure, while owned temporaries are still
removed after entry-writing or publication failure. The intentional cleanup
change is recorded in `CHANGELOG.md`; it does not change game simulation or
saved record layouts.

## Remaining coverage gaps, in priority order

1. **Real archive I/O failures.** Short reads after a size probe, short writes,
   failed closes/seeks, output-open failures after path preparation, allocation
   failure and zlib initialization failure are not all deterministically tested.
   The archive implementation uses native services directly. A narrowly scoped
   effect interface or filesystem fault harness would make these testable
   without copying implementation code. Add preservation/cleanup assertions,
   not just return-code checks. Eighteen mapped lines remain unexecuted overall,
   fifteen in the archive source.
2. **Metadata write/close failure and durability.** Existing tests cover blocked
   temp creation and failed replacement, but not disk-full/short-write/close
   failures of the metadata stream. Fixed `.library.tmp` naming assumes
   serialized callers. Power loss, concurrent writers and durable directory
   publication have not been qualified by these tests.
3. **Filesystem changes during an operation.** A source disappearing after
   enumeration, directory enumeration failure during recursion, link replacement
   between inspection and use, and cross-volume behavior remain open. Link
   tests establish final-component behavior in controlled fixtures, not general
   path confinement or race resistance. Shallow cleanup intentionally retains
   its older best-effort behavior and must not be described as symlink-safe.
4. **Platform qualification.** These measurements and additions ran locally on
   macOS only. Windows reparse points, sharing rules, case folding and UTF-16
   conversion need Windows execution; Linux permissions and LSan need Linux
   execution. The workflow is updated, but no new remote CI result is claimed.
5. **Gameplay and UI breadth.** Fixed-seed regressions protect known outcomes,
   not all race options, player combinations or simulation branches. The full
   tutorial remains partial. Failing UI tests must be resolved before treating
   later steps in their scripts as covered.
6. **Parser exploration.** The new malformed fixtures are deterministic examples,
   not fuzzing or a proof that all hostile input is rejected. A bounded fuzz
   corpus for ZIP and record framing would complement the independent fixtures.
   Large declarations are tested, but multi-gigabyte actual archives, ZIP64,
   memory pressure and exporter count/offset limits are not exercised end to end.
7. **Provider isolation and assertion configuration.** Nested restoration is now
   tested for file copying; cross-thread isolation and exceptional unwinding of
   this particular provider are not covered by the new cases. The Python
   drivers use assertions and must not run with `python -O`/`PYTHONOPTIMIZE`.
   The normal CTest invocations use an unoptimized interpreter.

Some missing outcomes are defensive combinations precluded by earlier checks:
for example, `cbFile < 4` after a successful inspection already required at least
22 bytes, or repeated path formatting with a shorter suffix after a longer one
fit. Likewise, a fixed-size wire-reader buffer cannot exercise a codec's
wrong-buffer-size rejection. These should be reviewed rather than covered by
artificial tests or removed merely to increase a percentage. The remaining
97 branch outcomes after the follow-up are not claimed to be 97 independently
reachable defects.

## Continuous verification changes

The automatic resource-sanitizer job in `.github/workflows/unit.yml` now builds
and runs the archive, file-inspection and storage contracts, including the copy
witness. It uses ASan/UBSan/LSan on Linux. Previously these three standalone
contracts were absent from that job's explicit target/test selection. The host
unit and host regression jobs now explicitly install `zlib1g-dev`, required by
the standalone archive target rather than relying on the runner image.

The full Linux desktop and Windows SDL jobs are currently opt-in workflow jobs.
The host, resource-sanitizer and witness jobs have automatic triggers. This pass
does not change that platform scheduling policy or claim that the new workflow
has executed remotely.

## Reproducing the focused coverage measurement

From the repository root, with the usual build dependencies available, use a
fresh directory so profiles from unrelated executions cannot enter the result:

```sh
cmake --preset macos-host-debug -B dist/library-coverage-repeat \
  -DCMAKE_CXX_FLAGS='-fprofile-instr-generate -fcoverage-mapping' \
  -DCMAKE_EXE_LINKER_FLAGS=-fprofile-instr-generate
cmake --build dist/library-coverage-repeat --target \
  stars-test-archive stars-test-library-storage stars-test-file-inspection \
  stars-witness-library-copy -j 6
LLVM_PROFILE_FILE="$PWD/dist/library-coverage-repeat/profiles/%m-%p.profraw" \
  ctest --test-dir dist/library-coverage-repeat --output-on-failure \
  -R '^test_(archive|library_storage|file_inspection)_contract$'
xcrun llvm-profdata merge -sparse dist/library-coverage-repeat/profiles/*.profraw \
  -o dist/library-coverage-repeat/coverage.profdata
xcrun llvm-cov report dist/library-coverage-repeat/stars-test-archive \
  -object dist/library-coverage-repeat/stars-test-library-storage \
  -object dist/library-coverage-repeat/stars-test-file-inspection \
  -object dist/library-coverage-repeat/stars-witness-library-copy \
  -instr-profile=dist/library-coverage-repeat/coverage.profdata \
  src/platform/libraryzip.cpp src/platform/library_storage.cpp \
  src/platform/library_file_io.cpp src/core/libraryinspect.cpp
```

Use `llvm-cov show --show-branches=count` with the same binaries/profile/sources
for annotated missed branches, or `llvm-cov export` for machine-readable data.
On Linux, use a Clang toolchain and matching LLVM tools rather than `xcrun`.
Do not compare percentages across changed compiler mappings or source sets
without also examining their denominators.

Local detailed logs/profiles are under `dist/library-coverage/`; this
report and JSON receipt retain the compact results without storing generated
binaries or profiles in source control.

## ZIP ownership follow-up verification

- The new occupied-candidate regression failed against the old executable,
  specifically on deleted candidate 999. The separate long-path reproduction
  also demonstrated deletion of the pre-existing destination before the fix.
- The macOS SDL Debug build and `make test-unit tutorial` passed: 18 unit
  programs (200 enumerated cases) and the tutorial smoke checkpoint. No new
  compiler warnings were emitted in the rebuilt targets.
- All eight selected desktop checks passed: three standalone library contracts
  and five focused library workflows (export/import, safety, deletion, race
  library and host library).
- All three standalone contracts passed with ASan/UBSan enabled. As in the
  initial review, macOS leak detection was disabled; no new leak qualification
  or Windows/Linux execution is claimed.
- `make test-host` passed 30/32 checks. The only failures remain the two existing
  manifest/routing policy failures caused by tracked `compat/win32/src/tab.c`.
- Full native and host regression runs each matched 519 files over nine
  scenarios through turn 150, with 25 existing unused-storage warnings and
  zero differences/errors or skipped inputs. No scenario moved at any turn;
  game-file formats and the native baseline remain unchanged.
- Fresh coverage profiles confirm 497/594 branch outcomes (83.67%) for the four
  extracted implementations, with the archive improving to 270/320 (84.38%).
- The unrelated UI/PDF/leak limitations documented in the initial full review
  were not rerun for this focused fix and remain open.

Detailed follow-up logs are `dist/library-coverage/zip-fix-*.log`; the coverage
export and report are `zip-fix.json` and `zip-fix.txt` in the same directory.

## Retained tab-control C++ migration

The old unbuilt C file depended on tab fields and common-control declarations
that no longer existed. Migration therefore includes the required `TCITEMA`
and message declarations, private `COMPATTAB` state and the `tab.cpp` production
source in `stars_win32`. It does not register `SysTabControl32`, add tabs to game
dialogs, or change the host's SDL-free composition.

The implementation preserves its geometry, minimum tab width, text copying,
index-based selection, programmatic-selection notification behavior, mouse/key
notifications and clear/reuse behavior. Owned C++ strings replace manual
allocation and shifting; a retained control-state reference follows the
wrapper's existing reentrant callback lifetime pattern. Scoped GDI cleanup
balances device contexts, brushes and painting. The current wrapper reserves
control kind 3 for edits, so tabs use kind 8 to avoid edit-specific input routing.
No saved game layouts or turn-generation rules change.

The linked `win32_tab` test registers a test-only class using the production
procedure. It covers empty state, rejected insertions, clamped insertion indices,
copied text after the caller modifies its buffer, repeated vector growth, UTF-8
labels, valid/invalid selection, insertion before the current index, keyboard
bounds, mouse hit/miss/reselection, notification identity/counts, painting,
clear/reuse, and destruction from inside a selection notification. A weak
reference verifies that control state is released after reentrant teardown.

The macOS strict build, all 18 desktop unit programs, tutorial smoke checkpoint,
normal tab test, ASan/UBSan tab test and both compiler-policy checks pass. The
host suite passes 32/32. Native regression matches all 519 files with 25 existing
unused-storage warnings and no differences or skipped inputs. The native
baseline is unchanged. ASan leak detection remains disabled locally; the Linux
sanitizer workflow now includes `win32_tab` with leak detection enabled. No
remote CI or Windows run is claimed. Follow-up logs use the `tab-` prefix under
`dist/library-coverage/`.
