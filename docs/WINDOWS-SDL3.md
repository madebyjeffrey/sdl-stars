# Native Windows SDL3 build

The Windows x64 desktop and host use Visual Studio's bundled LLVM Clang 22 or
newer with the Microsoft ABI, C++ standard library, runtime and Windows SDK. CMake uses the
`clang` and `clang++` drivers and the matching `clang-scan-deps`. vcpkg
builds dependencies with the same LLVM installation in `clang-cl` mode.
The host builds independently of SDL.

## Set up the Visual Studio environment

Install Visual Studio or Build Tools with **Desktop development with C++**,
the Windows SDK and **C++ Clang tools for Windows**. Open an **x64 Developer
PowerShell**. Install native CMake 3.28+, Ninja 1.11+ and Python 3.12+ with
pip and venv. Visual Studio 2026 18.12.1 includes Clang 22.1.3. CMake selects
the compiler and dependency scanner from the active Visual Studio installation.

From the repository root, set up vcpkg for FreeType, Fontconfig and zlib.

```powershell
git clone https://github.com/microsoft/vcpkg.git dist/vcpkg
git -C dist/vcpkg checkout ed403b337098c6dab8fbdf4dfdba9ec89612eb27
& ./dist/vcpkg/bootstrap-vcpkg.bat -disableMetrics
$env:VCPKG_ROOT = (Resolve-Path dist/vcpkg).Path
```

Set `VCPKG_ROOT` again in each new developer shell. Use a new build directory
when switching compiler installations or moving the source checkout.

## Build and package

```powershell
cmake --preset windows-sdl-debug
cmake --build --preset windows-sdl-debug --parallel 4
ctest --preset windows-sdl-headless
./dist/windows-sdl-debug/bin/stars-sdl.exe
```

Use `./tools/build_windows.ps1` from the developer shell to build and stage
the portable Release package. Distribute the whole
`dist/windows-sdl-release-portable` directory so the executable can find its
offline help and other resources. Windows settings default to
`%LOCALAPPDATA%\stars\StarsUtf8.ini`. Set `STARS_SETTINGS_DIR` to isolate a
test run.

## Verification

The wrapper has native Windows tests for Unicode paths/settings, binary file
contents, distinct file identities, destination replacement and sparse files
larger than 4 GiB. Shared tests select the SDL backend with `STARS_UI_SDL`.
Linux X11/D-Bus and macOS integration tests retain
their existing platform-specific harnesses.

The regression runner now launches Windows `.exe` files directly on Windows;
on other systems it continues using Wine. Go is needed to build its save CLI:

```powershell
cd tests/savecli
go build -o ../../dist/stars-save.exe .
cd ../..
python tests/scaffold/regression.py prepare `
  --exe dist/windows-sdl-debug/bin/stars-host.exe `
  --work dist/scaffold/regression/windows-host-new
python tests/scaffold/regression.py run `
  --work dist/scaffold/regression/windows-host-new --cli dist/stars-save.exe
python tests/scaffold/regression.py compare `
  tests/scaffold/fixtures/regression/native `
  dist/scaffold/regression/windows-host-new --cli dist/stars-save.exe `
  --report dist/scaffold/regression/windows-host-new/comparison.json
```

Choose a new work directory each run. Substitute `stars.exe` to qualify the
original Windows client. The frozen original fixtures and native baseline do
not change for this port.

### Earlier UCRT64 qualification

- Native Windows x64 SDL Debug and Release builds succeed. The portable
  Release client loads with only Windows system directories on PATH and
  generates a turn from a copied game using `--headless`.
- The Windows SDL headless preset passes 25/25 checks, including actual
  New Game/save-picker coverage, startup,
  the race wizard, four saved-game workflows with Unicode paths and the
  bounded tutorial smoke scenario. This is not the complete tutorial walkthrough.
  The New Game test cancels the real picker, then saves Basic/Advanced games in
  ASCII and Unicode paths; it also exercises the native Windows video backend
  with the default renderer during local qualification.
- Full SDK-client and host regressions each return 519 matches (74 with
  unused-storage warnings), zero differences/errors, through turn 150.
- The separate SDK-backed MinGW suite passes 36/55 checks on this Windows
  desktop; 19 fail, including native dialog/control reference tests and the
  `test_native_fileui` caption/password assertions. The game unit executables
  pass 16/17. The edited `nativeui.c` preprocesses identically to HEAD for the
  SDK backend; these failures are not claimed fixed by the SDL port. The logs
  are `dist/mingw-tests.log` and `dist/windows-sdl-debug/final-sdl-tests.log`.

Compiler warnings were not introduced. Linux/macOS rebuilds and Windows GPU,
native chooser/printer and complete tutorial qualification remain separate work.

## Platform boundary and future Rust integration

The shared C++ filesystem implementation is in `src/platform/fileio.cpp`;
`native.cpp` retains the game-facing adapters. SDL UI sources include the wrapper's
`windows.h`; `fileio.cpp` includes real SDK declarations for its narrow native
file operations; `filedialog_windows_sdk.cpp` isolates the system Unicode
open/save dialog APIs, and `native_windows.cpp` isolates native process services.
Raw wrapper operations live in the C++ `win32::` namespace. Application-facing
`ui::` calls deliver captured callback errors after runtime cleanup. Wrapper
handle and record tags have separate namespace identities from SDK types;
`win32::MSG` also stays distinct from SDL's native Windows message hook. The
wrapper has native C++ linkage and does not use generated symbol-name macros.

A future Rust consumer would require an explicit foreign interface or DLL facade
that keeps CRT-owned objects private. Bindings must use the wrapper's opaque
handles, independently of the Windows crate's system handles. Fixed-width integer
fields and pointer-sized parameters already distinguish disk storage from the
process ABI. Keep allocations and frees on the owning side, and do not unwind
Rust panics through C callbacks. Rust bindings, a supported public game-core API,
an MSVC build and Windows ARM64/32-bit qualification are future work; this change
qualifies the UCRT64 x64 toolchain without claiming those targets work.

Windows open/save now defaults to native Unicode system dialogs through the
wrapper. Filter labels and titles convert from CP1252, paths convert between UTF-8
and UTF-16, and Stars retains extension/existence/overwrite validation. Native
browsing and cancellation preserve the process directory. A hook pumps wrapper
messages while the native modal dialog is open, cancelling on owner destruction
or pending quit. `STARS_FILE_DIALOG_BACKEND=compat` selects the constructed picker
for deterministic headless checks; `STARS_NATIVE_FILE_DIALOGS=OFF` builds only that
picker. Native desktop interaction remains to be qualified.


## SDL-only consolidation verification (2026-10-12)

Windows UCRT64 Debug and Release builds pass without compiler warnings. The SDL
suite passes 44/44 checks, including all 17 game unit programs, native chooser
SDK contracts and wrapper modal/cancellation/owner-destruction/quit flows. Native
chooser tests intercept system selection; interactive desktop acceptance remains
pending. The SDL tutorial smoke passes and retains its partial-coverage status.
The independent Windows host suite passes 15/15 programs. Full SDL-client and host
regressions each match all 519 comparisons through turn 150, with 69 unused-storage
warnings and no differences/errors; no baselines changed.

The runtime installs with DLLs and offline help. With only Windows system
directories on PATH, the installed client and host report their versions and
produce identical verification check files. Optional SDK reference targets build
separately without rebuilding a native desktop client. Linux/macOS execution and
full SDL tutorial qualification remain pending.


## Final source-layout and native-picker checks (2026-10-12)

The normal `windows-sdl-debug`, `windows-sdl-release` and `host-release` presets
build the organized source tree without compiler warnings. Windows headless
checks pass 44/44; host unit programs pass 15/15. Both final regressions match
519 comparisons through turn 150, with 69 unused-storage warnings each and no
differences/errors. The portable runtime launches with only system directories
on PATH, and its client/host verification check files match. Flatpak tracked-source
export succeeds with the new layout. Logs are under
`dist/verification/sdl-migration/`.

`stars-compat-filedialog-desktop` is an opt-in real Windows desktop check. It
creates actual owned system open and save pickers, confirms owner disable/restore
and hook pumping, cancels both, and checks unchanged output/filter/CWD. It passes
on this Windows desktop; headless CI does not run it. Manual file selection,
overwrite and desktop scaling acceptance remain separate from this cancellation
check and the deterministic Unicode/filter SDK tests.

The additional Merge cycle tutorial attempt reaches year 2413/page 42 after
413 actions, then times out at stage 216/instruction 332 while inserting the
Long Hump 6 engine into the Mini-Miner design. This is a failing qualification,
not a walkthrough pass. The default tutorial smoke passes. Artifacts are in
`dist/windows-sdl-debug/test-client/tutorial-merge-cycle-dummy/`; full tutorial
coverage and fresh Linux/macOS execution remain pending.


The subsequent `GetCursorPos` repair passes all 44 headless checks and both full
519-comparison regressions (69 unused-storage warnings each, zero differences or
errors). The opt-in `stars-compat-cursor-desktop` check compares the wrapper's
actual Windows SDL cursor query with the system cursor without moving it; it
passes. Cursor-specific evidence is in the `cursor-*` logs under
`dist/verification/sdl-migration/`. The page-42 tutorial qualification failure is
still recorded separately; this cursor repair does not claim to resolve it.
