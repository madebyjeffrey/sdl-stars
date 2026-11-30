# C++20 named modules

Owned production C++ sources, generated data/resources and ordinary test
consumers import named modules. Implementation archives remain separate from
the interface archives (`stars_module_*`), so importing game records does not
link the simulation and importing platform services does not expose SDL.

## Interfaces

| Module | Declarations |
| --- | --- |
| `stars.foundation` | Ownership, byte views, locking, typed values and wire primitives |
| `stars.ui_types` | Shared opaque wrapper handles and UI numeric values |
| `stars.errors` | Recovery scopes and foreign-callback context |
| `stars.encoding` | UTF-8 validation and conversion |
| `stars.format` | Typed formatting |
| `stars.filesystem` | Streams, paths, publication, file sessions and process arguments |
| `stars.native` | Native platform contract used by game and wrapper |
| `stars.archive` | ZIP transport |
| `stars.library_storage` | Managed-library metadata and copies |
| `stars.core` | Game records, codecs, session, rule declarations and game-to-UI contract |
| `stars.file_inspection` | Game-file envelope inspection |
| `stars.battlelab` | Battle experiments, restricted designs, validation and owned replay results |
| `stars.win32` | Owned SDL Win32 API and implementation support |
| `stars.controls` | Typed desktop controls, event routing, custom hosting and layout interfaces |
| `stars.ui` | Desktop UI declarations and state |

`cmake/modules.cmake` and `cmake/controls.cmake` define the dependency graph; `src/modules/*.cppm`
defines exports. `stars.core` is the declaration contract for `stars_core`,
not an alternative implementation of that library. The host implements the
same UI contract as the desktop without importing `stars.ui` or `stars.win32`.

## Linkage and retained headers

The interfaces use `export extern "C++"` to preserve the existing C++ linkage.
Implementation translation units import the interfaces and define those same
entities. They are importing translation units, not module implementation
units: adding `module stars.core;` would attach definitions to a different
module and break this linkage arrangement.

Canonical `.h` declarations remain the single source of truth. Module interfaces
include standard/third-party headers in their global fragment, then assemble
owned declarations under `STARS_MODULE_INTERFACE`. That macro suppresses repeated
system includes inside the exported declarations. Dependency headers in the
global fragment retain include guards; `export import` makes their module
interfaces available to consumers. Keep new external includes in the module's
global fragment as well as the guarded header include list.

Imports do not export preprocessor macros or make all standard-library names
visible. Consumers explicitly include the standard, SDL and operating-system
headers they use. Compile settings affecting module compatibility (including
signed char and floating-point contraction) propagate from interface targets.

Textual exceptions are intentional:

- Objective-C++ AppKit adapters and the isolated Windows file-dialog SDK bridge
  share declarations using ordinary headers. CMake does not scan Objective-C++
  imports; SDK code must not import the wrapper's conflicting handle types.
- Windows SDK C references and frozen historical references keep their languages
  and declarations. Shared vectors import the wrapper only under `STARS_UI_SDL`.
- Standalone header probes, the archived tutorial observer and the natural-record-
  layout witness remain textual. The last deliberately changes packing before
  reading declarations and must not import the production layout.
- Generated version/help metadata, private data fragments and CRT compatibility
  headers remain textual; they are not library interfaces.

Inline member definitions in `partviews_impl.h` follow the exported class
declarations outside the export block, because out-of-class member definitions
cannot themselves be exported. Record layouts and function names are unchanged.

## Toolchains and verification

Use CMake 3.28+, Ninja 1.11+, and upstream Clang 16+ with its dependency scanner
or GCC 14+. macOS requires Homebrew LLVM; see the setup instructions in the
root README. Ubuntu CI selects GCC 14 explicitly; Windows uses MSYS2 UCRT64.
Changing compiler installations requires a fresh CMake cache. BMIs are local
build artifacts, never checked-in or portable release assets.

Run the platform Debug build, compiler/module policy checks, SDL unit and
tutorial checks, host tests and both full regression suites. Preserve the native
baseline for this migration. A successful macOS run does not qualify Windows
or Linux execution; their configured CI jobs provide that evidence separately.

### Migration verification (2026-11-16)

Homebrew LLVM 23.1.5 built the macOS SDL Debug and host configurations. All 18
SDL unit tests, 33 host tests and the SDL tutorial checkpoint passed. Both full
regression suites reported 519 matches (25 with existing warnings), zero
differences/errors and no skipped reference inputs. No baseline was changed.

Five compatibility failures also reproduced in an unchanged `66ba0a5a` build
and in the user's Terminal run. Investigation identified and fixed three
pre-existing defects: `TrackMenu` truncated selected command IDs to Boolean,
`FCompatModalInputTarget` rejected modal-owned combo popups on macOS, and
`FExportLibraryOrders` used the extension length for its file-filter view.
Popup, Continue, designer, new-game and file-workflow checks now pass. A new
direct SDL input test covers modal popup selection and blocked outside input;
unexpected file-workflow message boxes now produce an immediate test failure.
The full non-leak compatibility/client/witness/build-policy run passed, as did
the final module-policy, modal-input and resource checks. The final registry
has 110 non-leak checks in that selection; the broad run executed 111 because
it also included a redundant combo registration removed during final review.
Both full regressions were rerun after the fixes with the same 519 matches and
zero differences; desktop/host unit tests and the tutorial checkpoint also pass.

Printing removal retired the PDF tests and dependency. Resource checks now
expect 42 dialogs and 427 controls (including the Battle Lab generator,
tactics/library, comparison, batch and trace dialogs); the complete inventory check also runs on macOS
and Windows SDL. The combo contract retains its existing ownership test.

macOS `leaks` could not obtain a task port in the execution sandbox. The user
reported the subsequent Terminal leak checks passed; this is external evidence,
not a sandbox-run pass, and predates these three fixes. Linux/GCC and Windows
execution still require their respective CI runs.
