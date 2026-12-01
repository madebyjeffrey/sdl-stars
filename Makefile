.DEFAULT_GOAL := help
TURN_WORKFLOWS := $(addprefix test-turn-,accelerated alliances dense contested frontier league)
ENDURANCE_WORKFLOWS := test-turn-endurance-allied test-turn-endurance-competitive test-turn-endurance-stewardship
.PHONY: test-bitfields test-ui test-player-campaigns test-campaign-coverage test-turn-coverage endurance-build test-turn-endurance test-turn-endurance-parity $(ENDURANCE_WORKFLOWS) test-workflows test-host-workflows test-coverage $(TURN_WORKFLOWS)
.PHONY: help all version-header text-header data-header text-unreferenced python-env save-cli compile host test-unit test-host test-precision precision precision-turns scenario run fmt compile-check res resources regression regression-quick regression-host regression-export tutorial tutorial-reject mac-bundle docs docs-serve docs-check test-docs clean

DIST_DIR    ?= dist
CMAKE       ?= cmake
CLANG_FORMAT ?= clang-format
PYTHON      ?= python3
DOCS_PYTHON ?= $(PYTHON)
ifneq ($(MSYSTEM),)
PYTHON_VENV = $(DIST_DIR)/$(HOST_PRESET)/python-venv/bin/python.exe
else ifeq ($(OS),Windows_NT)
PYTHON_VENV = $(DIST_DIR)/$(HOST_PRESET)/python-venv/Scripts/python.exe
else
PYTHON_VENV = $(DIST_DIR)/$(HOST_PRESET)/python-venv/bin/python
endif
GO          ?= go
SAVE_CLI    := $(abspath $(DIST_DIR))/stars-save$(if $(filter Windows_NT,$(OS)),.exe,)
COVERAGE_SDL ?= $(DIST_DIR)/coverage-sdl
COVERAGE_HOST ?= $(DIST_DIR)/coverage-host
COVERAGE_PRODUCT ?= $(DIST_DIR)/coverage-product
COVERAGE_OUT ?= $(DIST_DIR)/coverage-run
FORMAT_FILES ?= $(wildcard src/core/*.cpp src/core/*.h src/ui/*.cpp src/ui/*.h src/host/*.cpp src/platform/*.cpp src/platform/*.h res/*.h tests/scaffold/*.cpp tests/scaffold/*.c tests/scaffold/*.h)
SEED        ?= 12345
# The native regression: a release build, its fixed-seed run, and the
# checked-in baseline it is compared against (tests/scaffold/REGRESSION.md).
REGRESSION_BUILD := $(DIST_DIR)/regression-build
REGRESSION_WORK  ?= $(DIST_DIR)/scaffold/regression/native
REGRESSION_REPORT := $(DIST_DIR)/scaffold/regression/comparison.json
BASELINE_DIR     := tests/scaffold/fixtures/regression/native
# Every scenario in the baseline, unless SCENARIOS names some.
SCENARIOS ?= $(shell $(PYTHON) -c "import json; print(' '.join(json.load(open('$(BASELINE_DIR)/run.json'))['scenarios']))")
THROUGH   ?= 150
REGRESSION_ARGS = $(foreach s,$(SCENARIOS),--scenario $(s)) --through $(THROUGH)
# Select the SDL product preset for this development machine.
ifeq ($(OS),Windows_NT)
CLIENT_PRESET ?= windows-sdl-debug
CLIENT_RELEASE_PRESET ?= windows-sdl-release
EXE_SUFFIX := .exe
else ifeq ($(shell uname -s),Darwin)
CLIENT_PRESET ?= macos-sdl-debug
CLIENT_RELEASE_PRESET ?= macos-sdl-release
EXE_SUFFIX :=
else
CLIENT_PRESET ?= sdl-debug
CLIENT_RELEASE_PRESET ?= sdl-release
EXE_SUFFIX :=
endif
HOST_PRESET ?= host-release
test-unit regression tutorial scenario: export SDL_VIDEODRIVER := dummy
test-unit regression tutorial scenario: export SDL_AUDIODRIVER := dummy
test-unit regression tutorial scenario: export STARS_SDL_RENDERER := software
test-unit regression tutorial scenario: export STARS_FILE_DIALOG_BACKEND := compat
HOST_WORK   ?= $(DIST_DIR)/scaffold/regression/host

help:
	@echo "Targets:"
	@echo "  save-cli             Build the standalone test save CLI"
	@echo "  compile              Build the SDL desktop client (CLIENT_PRESET=$(CLIENT_PRESET))"
	@echo "  host                 Build stars-host with the native compiler (HOST_PRESET=$(HOST_PRESET))"
	@echo "  test-ui              Run SDL desktop journeys, Battle Lab, and registered UI workflow checks"
	@echo "  test-campaign-coverage Measure campaign coverage against 80% lines and branches in each game area"
	@echo "  test-turn-coverage    Measure every outcome in the three turn-generation files"
	@echo "  test-player-campaigns Run the player and host campaign scenarios"
	@echo "  test-workflows       Run desktop, host CLI and alternate-universe turn workflows"
	@echo "  test-turn-endurance  Compare all 16 AI seats across 2,000 turns on SDL and CLI"
	@echo "  test-coverage        Measure instrumented builds against 90% lines and 80% branches (COVERAGE_OUT must be fresh)"
	@echo "  test-unit            Build and run the SDL game unit tests"
	@echo "  test-bitfields       Check frozen field behaviour, coverage and wire compatibility"
	@echo "  test-host            Build and run the unit tests that need no windows, natively"
	@echo "  precision            Measure extended versus double intermediates (PRECISION_ARGS to tune)"
	@echo "  precision-turns      Compare real turns from two temporary host builds (PRECISION_TURN_ARGS)"
	@echo "  test-precision       Check the precision experiment's coverage, witnesses and reports"
	@echo "  scenario             Build a test game into dist/scenarios/SCENARIO (no SCENARIO: list them)"
	@echo "  fmt                  Format C++ sources and headers (FORMAT_FILES=src/core/ai.cpp to limit)"
	@echo "  compile-check        Compile the SDL client and generated resources"
	@echo "  python-env           Configure the host preset and set up its Python venv"
	@echo "  text-header/data-header Generate text and game-data tables"
	@echo "  text-unreferenced    List text rows that no code names and no @range covers"
	@echo "  res / resources      Build the generated SDL resources"
	@echo "  regression           Run the native regression and compare it with the baseline"
	@echo "                       (SCENARIOS=\"noai smallai4\" and THROUGH=10 to limit)"
	@echo "  regression-quick     Run smallai4 through turn 10 and compare"
	@echo "  regression-host      Run the native regression with stars-host instead of stars-sdl"
	@echo "  regression-export    Replace the baseline with the last full regression run"
	@echo "  tutorial             Run the available SDL tutorial checkpoints (partial coverage)"
	@echo "  tutorial-reject      Verify early Generate is rejected"
	@echo "  mac-bundle           Build and sign Stars!.app using an auto-discovered keychain identity"
	@echo "  docs / docs-serve    Build or preview the specification handbook (DOCS_PYTHON with requirements-docs.txt)"
	@echo "  docs-check           Check rendered handbook links and assets"
	@echo "  test-docs            Check handbook publication and link boundaries"
	@echo "  clean                Remove $(DIST_DIR)/"

mac-bundle:
	$(CMAKE) --preset macos-bundle
	$(CMAKE) --build --preset macos-bundle

all: compile

docs:
	$(DOCS_PYTHON) tools/handbook.py build

docs-serve:
	$(DOCS_PYTHON) tools/handbook.py serve

docs-check:
	$(DOCS_PYTHON) tools/handbook.py check

test-docs:
	$(DOCS_PYTHON) -m unittest discover -s tests/docs -p 'test_*.py'

save-cli:
	@mkdir -p "$(DIST_DIR)"
	cd tests/savecli && $(GO) build -o "$(SAVE_CLI)" .

compile:
	$(CMAKE) --preset $(CLIENT_PRESET)
	$(CMAKE) --build --preset $(CLIENT_PRESET)

test-ui: compile
	cd "$(DIST_DIR)/$(CLIENT_PRESET)" && ctest --no-tests=error --output-on-failure -R "^(ui_harness_|battlelab_ui$$|win32_client_.*_dummy$$|win32_native_tutorial_.*dummy$$|win32_sdl_contract_ui_resources$$)" $(CTEST_ARGS)

test-player-campaigns: compile
	ctest --test-dir "$(DIST_DIR)/$(CLIENT_PRESET)" -L "^player-campaign$$" --no-tests=error --output-on-failure $(CTEST_ARGS)

# -k keeps the independent host, desktop and seeded-turn checks running after a failure.
test-workflows:
	$(MAKE) -k test-ui test-host-workflows $(TURN_WORKFLOWS) test-turn-endurance

test-host-workflows: compile
	ctest --test-dir "$(DIST_DIR)/$(CLIENT_PRESET)" -L host-workflow --no-tests=error --output-on-failure $(CTEST_ARGS)

test-coverage: save-cli
	$(PYTHON) tests/scaffold/coverage.py --test-build "$(COVERAGE_SDL)" --test-build "$(COVERAGE_HOST)" \
		--workflow-cli "$(SAVE_CLI)" --product "$(COVERAGE_PRODUCT)/bin/stars-sdl$(EXE_SUFFIX)" \
		--product "$(COVERAGE_PRODUCT)/bin/stars-host$(EXE_SUFFIX)" --product "$(COVERAGE_PRODUCT)/bin/stars-battle-lab$(EXE_SUFFIX)" \
		--min-lines 90 --min-branches 80 --jobs 3 --out "$(COVERAGE_OUT)" $(COVERAGE_ARGS)

test-campaign-coverage: CAMPAIGN_TARGETS := --min-lines 80 --min-branches 80
test-turn-coverage: CAMPAIGN_TARGETS := --turn-outcomes --min-lines 100 --min-branches 100
test-campaign-coverage test-turn-coverage: save-cli
	$(PYTHON) tests/scaffold/coverage.py --player-campaigns --test-build "$(COVERAGE_SDL)" \
		--workflow-cli "$(SAVE_CLI)" --product "$(COVERAGE_PRODUCT)/bin/stars-sdl$(EXE_SUFFIX)" \
		--product "$(COVERAGE_PRODUCT)/bin/stars-host$(EXE_SUFFIX)" --product "$(COVERAGE_PRODUCT)/bin/stars-battle-lab$(EXE_SUFFIX)" \
		$(CAMPAIGN_TARGETS) --jobs 2 --out "$(COVERAGE_OUT)" $(COVERAGE_ARGS)

test-turn-endurance:
	$(MAKE) -k $(ENDURANCE_WORKFLOWS) test-turn-endurance-parity

endurance-build:
	$(CMAKE) --preset $(CLIENT_RELEASE_PRESET) -B "$(REGRESSION_BUILD)"
	$(CMAKE) --build "$(REGRESSION_BUILD)" --target stars-host stars-sdl

$(ENDURANCE_WORKFLOWS): endurance-build save-cli
	$(PYTHON) tests/scaffold/endurance.py "$(REGRESSION_BUILD)/bin/stars-host$(EXE_SUFFIX)" \
		"$(REGRESSION_BUILD)/bin/stars-sdl$(EXE_SUFFIX)" "$(SAVE_CLI)" --mode "$(@:test-turn-endurance-%=%)" \
		$(if $(ENDURANCE_OUT),--work "$(ENDURANCE_OUT)/$(@:test-turn-endurance-%=%)")

test-turn-endurance-parity: endurance-build save-cli
	$(PYTHON) tests/scaffold/endurance.py "$(REGRESSION_BUILD)/bin/stars-host$(EXE_SUFFIX)" \
		"$(REGRESSION_BUILD)/bin/stars-sdl$(EXE_SUFFIX)" "$(SAVE_CLI)" --mode replay --replay-from 169 --through 170 --replay-runs 8 \
		$(if $(ENDURANCE_OUT),--work "$(ENDURANCE_OUT)/parity")

$(TURN_WORKFLOWS): compile save-cli
	$(PYTHON) tests/scaffold/turn_workflows.py "$(DIST_DIR)/$(CLIENT_PRESET)/bin/stars-host$(EXE_SUFFIX)" \
		"$(DIST_DIR)/$(CLIENT_PRESET)/bin/stars-sdl$(EXE_SUFFIX)" "$(SAVE_CLI)" "$(@:test-turn-%=%)"

test-unit: compile
	cd "$(DIST_DIR)/$(CLIENT_PRESET)" && ctest --output-on-failure --timeout 300 -R "^sdl_test_" $(CTEST_ARGS)

test-bitfields: compile
	cd "$(DIST_DIR)/$(CLIENT_PRESET)" && ctest --output-on-failure --timeout 300 -R "^(sdl_test_bitfields|test_bitfield_inventory|test_wire_codecs(_natural)?|test_record_layout)$$" $(CTEST_ARGS)

# The unit tests that need no windows, built with the host preset and run
# without Wine.
test-host: host
	cd "$(DIST_DIR)/$(HOST_PRESET)" && ctest --output-on-failure --timeout 300 $(CTEST_ARGS)

# Immutable historical C experiments; production arithmetic and baselines stay put.
precision: python-env
	$(PYTHON_VENV) tests/scaffold/precision.py $(PRECISION_ARGS)

precision-turns: save-cli python-env
	$(PYTHON_VENV) tests/scaffold/precision_turns.py --cli "$(SAVE_CLI)" $(PRECISION_TURN_ARGS)

test-precision: python-env
	$(PYTHON_VENV) -m unittest discover -s tests/scaffold -p test_precision.py

# SCENARIO names one of the games in tests/scenarios/scenarios.c.
SCENARIO_DIR = $(abspath $(DIST_DIR))/scenarios/$(SCENARIO)
scenario: compile
ifeq ($(SCENARIO),)
	cd "$(DIST_DIR)/$(CLIENT_PRESET)/tests-client" && ./stars_scenario$(EXE_SUFFIX)
else
	rm -rf "$(SCENARIO_DIR)"
	mkdir -p "$(SCENARIO_DIR)"
	cd "$(DIST_DIR)/$(CLIENT_PRESET)/tests-client" && ./stars_scenario$(EXE_SUFFIX) "$(SCENARIO)" "$(SCENARIO_DIR)"
endif

run: compile
	"$(DIST_DIR)/$(CLIENT_PRESET)/bin/stars-sdl$(EXE_SUFFIX)"

fmt:
	$(CLANG_FORMAT) --style=file -i $(FORMAT_FILES)

# Direct compiles need the generated version.h, text and data tables that
# CMake builds normally make.
VERSION_DIR := $(abspath $(DIST_DIR))/generated
text-header:
	$(MAKE) python-env
	@$(PYTHON_VENV) text/textgen.py "$(VERSION_DIR)"

data-header:
	$(MAKE) python-env
	@$(PYTHON_VENV) data/datagen.py "$(VERSION_DIR)"

python-env:
	$(CMAKE) --preset $(HOST_PRESET) -B "$(DIST_DIR)/$(HOST_PRESET)"

text-unreferenced:
	@$(PYTHON) text/textgen.py --unreferenced

version-header:
	@mkdir -p "$(VERSION_DIR)"
	@$(CMAKE) -DSOURCE_DIR="$(CURDIR)" -DOUTPUT="$(VERSION_DIR)/version.h" \
		-DVERSION_BASE=$$(sed -n 's/^project(stars VERSION \([0-9.]*\).*/\1/p' CMakeLists.txt) \
		-P cmake/version.cmake

compile-check: compile

res: resources
resources: compile

# Builds the release exe as CI does, runs a fresh work directory with
# stars-sdl -s$(SEED) and compares it with the baseline. A difference exits
# nonzero.
regression: save-cli
	$(CMAKE) --preset $(CLIENT_RELEASE_PRESET) -B "$(REGRESSION_BUILD)"
	$(CMAKE) --build "$(REGRESSION_BUILD)"
	rm -rf "$(REGRESSION_WORK)"
	$(PYTHON) tests/scaffold/regression.py prepare --seed $(SEED) --exe "$(REGRESSION_BUILD)/bin/stars-sdl$(EXE_SUFFIX)" --work "$(REGRESSION_WORK)"
	$(PYTHON) tests/scaffold/regression.py run --cli "$(SAVE_CLI)" --work "$(REGRESSION_WORK)" $(REGRESSION_ARGS)
	$(PYTHON) tests/scaffold/regression.py compare "$(BASELINE_DIR)" "$(REGRESSION_WORK)" $(REGRESSION_ARGS) --report "$(REGRESSION_REPORT)"

regression-quick:
	$(MAKE) regression SCENARIOS=smallai4 THROUGH=10

host:
	$(CMAKE) --preset $(HOST_PRESET)
	$(CMAKE) --build --preset $(HOST_PRESET)

# The same run and baseline as `make regression`, through stars-host and
# without Wine.
regression-host: save-cli host
	rm -rf "$(HOST_WORK)"
	$(PYTHON) tests/scaffold/regression.py prepare --seed $(SEED) --exe "$(DIST_DIR)/$(HOST_PRESET)/bin/stars-host$(EXE_SUFFIX)" --work "$(HOST_WORK)"
	$(PYTHON) tests/scaffold/regression.py run --cli "$(SAVE_CLI)" --work "$(HOST_WORK)" $(REGRESSION_ARGS)
	$(PYTHON) tests/scaffold/regression.py compare "$(BASELINE_DIR)" "$(HOST_WORK)" $(REGRESSION_ARGS) --report "$(DIST_DIR)/scaffold/regression/host-comparison.json"

# For a commit that changes behavior on purpose: after a full `make
# regression`, replace the baseline with that run.
regression-export:
	$(PYTHON) tests/scaffold/regression.py export --work "$(REGRESSION_WORK)" $(foreach s,$(SCENARIOS),--scenario $(s)) --replace

# These checkpoints are bounded; full 80-page SDL coverage is still pending.
tutorial: compile
	cd "$(DIST_DIR)/$(CLIENT_PRESET)" && ctest --output-on-failure -R "win32_native_tutorial_.*dummy$$" $(CTEST_ARGS)

tutorial-reject: tutorial

clean:
	rm -rf "$(DIST_DIR)"
