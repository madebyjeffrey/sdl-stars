cmake_minimum_required(VERSION 3.28)
# Select the native toolchain before project() enables any languages.
include(cmake/homebrew-llvm.cmake)
include(cmake/clang-policy.cmake)
if(CMAKE_HOST_WIN32)
    include(cmake/windows-toolchain.cmake)
endif()
# The version this line is building toward. Tags (vX.Y.Z) and build numbers
# come from git; see cmake/version.cmake and docs/VERSIONING.md.
project(stars VERSION 2.9.0 LANGUAGES CXX)
stars_require_clang(CXX)
if(WIN32)
    # Keep using the portable CRT interfaces with Clang's strict diagnostics.
    add_compile_definitions(_CRT_SECURE_NO_WARNINGS _CRT_NONSTDC_NO_WARNINGS)
endif()

option(STARS_BUILD_TESTS "Build game and wrapper tests" ON)
option(STARS_BUILD_WIN32_REFERENCE_TESTS "Build independent Windows SDK contract tests" OFF)
option(STARS_BUILD_SDL_CLIENT "Build the SDL3 desktop client and wrapper" ON)
# SDL may build its C sources from a fetched dependency in release builds.
if(STARS_BUILD_SDL_CLIENT OR STARS_BUILD_TESTS OR STARS_BUILD_WIN32_REFERENCE_TESTS)
    enable_language(C)
    stars_require_clang(C)
endif()

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS ON)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_OBJCXX_STANDARD 20)
set(CMAKE_OBJCXX_STANDARD_REQUIRED ON)
set(CMAKE_OBJCXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
if(NOT CMAKE_GENERATOR MATCHES "^Ninja")
    message(FATAL_ERROR "Stars C++ modules require the Ninja generator")
endif()
if(NOT WIN32
   AND NOT (CMAKE_CXX_COMPILER_ID STREQUAL "Clang" AND CMAKE_CXX_COMPILER_VERSION VERSION_GREATER_EQUAL 22)
   AND NOT (CMAKE_CXX_COMPILER_ID STREQUAL "GNU" AND CMAKE_CXX_COMPILER_VERSION VERSION_GREATER_EQUAL 14))
    message(FATAL_ERROR "Stars C++ modules require LLVM Clang 22+ on Linux and macOS, or Clang 22+/GCC 14+ for other host builds")
endif()

if(STARS_BUILD_SDL_CLIENT AND NOT CMAKE_SYSTEM_NAME MATCHES "^(Linux|Darwin|Windows)$")
    message(FATAL_ERROR "The SDL compatibility targets require Linux, macOS or Windows")
endif()

option(STARS_ENABLE_SANITIZERS "Instrument native Linux/macOS code with AddressSanitizer and UndefinedBehaviorSanitizer" OFF)
add_library(stars_sanitizers INTERFACE)
if(STARS_ENABLE_SANITIZERS)
    if(NOT CMAKE_SYSTEM_NAME MATCHES "^(Linux|Darwin)$")
        message(FATAL_ERROR "STARS_ENABLE_SANITIZERS requires a native Linux or macOS build")
    endif()
    target_compile_options(stars_sanitizers INTERFACE
        -fsanitize=address,undefined -fno-sanitize-recover=undefined -fno-omit-frame-pointer)
    target_link_options(stars_sanitizers INTERFACE -fsanitize=address,undefined)
endif()

# The game: rules, turn generation, AI and file I/O. A source file belongs
# here only if the command-line host needs it; dialogs and drawing go
# in STARS_UI_SOURCES and use the SDL wrapper.
set(STARS_CORE_SOURCES
    src/core/ai.cpp src/core/ai2.cpp src/core/ai3.cpp src/core/ai4.cpp src/core/aiutil.cpp src/core/battle.cpp src/core/build.cpp src/core/create.cpp src/core/file.cpp src/core/globals.cpp
    src/core/log.cpp src/core/memory.cpp src/core/mine.cpp src/core/msg.cpp src/platform/native.cpp src/core/parts.cpp src/core/planet.cpp src/core/produce.cpp src/core/race.cpp
    src/core/report.cpp src/core/research.cpp src/core/save.cpp src/core/savedocument.cpp src/core/savefields.cpp src/core/savejson.cpp src/core/savecbor.cpp src/core/saveedit.cpp src/core/ship.cpp src/core/ship2.cpp src/core/strings.cpp
    src/core/thing.cpp src/core/turn.cpp src/core/turn2.cpp src/core/turn3.cpp src/core/util.cpp src/core/utilgen.cpp
)

# The shared desktop UI, implemented through the SDL Win32 wrapper.
set(STARS_UI_SOURCES
    src/ui/battleui.cpp src/ui/buildui.cpp src/ui/createui.cpp src/ui/fileui.cpp src/ui/globalsui.cpp src/ui/init.cpp src/ui/logui.cpp src/ui/libraryui.cpp src/ui/mdi.cpp
    src/ui/mineui.cpp src/ui/msgui.cpp src/ui/nativeui.cpp src/ui/planetui.cpp src/ui/planetpaneui.cpp src/ui/popup.cpp src/ui/produceui.cpp src/ui/raceui.cpp
    src/ui/reportui.cpp src/ui/researchui.cpp src/ui/scan.cpp src/ui/scaninspect.cpp src/ui/ship2ui.cpp src/ui/shipui.cpp src/ui/stars.cpp src/ui/tb.cpp src/ui/thingui.cpp
    src/ui/tutor.cpp src/ui/tutor2.cpp src/ui/utilgenui.cpp src/ui/utilui.cpp src/ui/vcr.cpp
    src/ui/library_publication_io.cpp src/ui/control_io.cpp src/ui/desktop_choice_io.cpp src/ui/preferencesui.cpp src/ui/library_path_io.cpp
)

# These shared reference vectors compile as C through independent SDK entries.
# Their application entries use ordinary C++ source extensions.
# Their C11 zero-initializer spelling is intentional; isolate only its C++
# missing-field/braces diagnostics from ordinary C++ harnesses and production.
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
    "${PROJECT_SOURCE_DIR}/cmake/win32-reference-tests.cmake")
file(READ "${PROJECT_SOURCE_DIR}/cmake/win32-reference-tests.cmake" STARS_CPP_SDK_REFERENCE_CMAKE)
string(REGEX MATCHALL "tests/compat/[A-Za-z0-9_]+\\.inc" STARS_CPP_SDK_REFERENCE_NAMES "${STARS_CPP_SDK_REFERENCE_CMAKE}")
list(REMOVE_DUPLICATES STARS_CPP_SDK_REFERENCE_NAMES)
set(STARS_CPP_SDK_SHARED_HARNESSES)
foreach(STARS_CPP_SDK_REFERENCE_NAME IN LISTS STARS_CPP_SDK_REFERENCE_NAMES)
    string(REGEX REPLACE "\\.inc$" ".cpp" STARS_CPP_SDK_REFERENCE_ENTRY "${STARS_CPP_SDK_REFERENCE_NAME}")
    list(APPEND STARS_CPP_SDK_SHARED_HARNESSES "${PROJECT_SOURCE_DIR}/${STARS_CPP_SDK_REFERENCE_ENTRY}")
endforeach()
set_source_files_properties(${STARS_CPP_SDK_SHARED_HARNESSES} PROPERTIES
    COMPILE_OPTIONS "-Wno-missing-field-initializers;-Wno-missing-braces")

# Error state and pending callback failures are shared by game and SDL runtime.
add_library(stars_errors STATIC src/platform/errors.cpp src/platform/callbackcontext.cpp)
target_include_directories(stars_errors PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src/platform")
target_link_libraries(stars_errors PRIVATE stars_sanitizers)
target_compile_options(stars_errors PRIVATE -Wall -Wextra -Werror)

# Compiler policy shared by application code and independent references.
add_library(stars_options INTERFACE)
target_link_libraries(stars_options INTERFACE stars_sanitizers stars_errors)

# Header consumers opt into the game or desktop declarations explicitly.
add_library(stars_game_headers INTERFACE)
target_link_libraries(stars_game_headers INTERFACE stars_options)

# Encoding boundaries are shared by the native host and SDL UI without game state.
add_library(stars_format STATIC src/platform/nativeformat.cpp)
target_include_directories(stars_format PUBLIC "${PROJECT_SOURCE_DIR}/src/platform")
target_link_libraries(stars_format PRIVATE stars_sanitizers)
target_compile_options(stars_format PRIVATE -Wall -Wextra -Werror)
add_library(stars_encoding STATIC src/platform/encoding.cpp)
target_compile_options(stars_encoding INTERFACE "$<$<COMPILE_LANGUAGE:C,CXX>:-iquote${CMAKE_CURRENT_SOURCE_DIR}/src/platform>")
target_link_libraries(stars_encoding PRIVATE stars_sanitizers)
target_compile_options(stars_encoding PRIVATE -Wall -Wextra -Werror)
target_link_libraries(stars_format PRIVATE stars_encoding)

add_library(stars_filesystem STATIC src/platform/filesystem.cpp src/platform/fileio.cpp src/platform/filefamily.cpp src/platform/native_publish.cpp)
if(WIN32)
    find_package(Threads REQUIRED)
    target_sources(stars_filesystem PRIVATE src/platform/native_windows.cpp)
    target_link_libraries(stars_filesystem PRIVATE shell32 Threads::Threads)
endif()
set_target_properties(stars_filesystem PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
target_include_directories(stars_filesystem PUBLIC "${PROJECT_SOURCE_DIR}/src/platform")
target_link_libraries(stars_filesystem PRIVATE stars_encoding stars_sanitizers)
target_link_libraries(stars_filesystem PUBLIC stars_format)
target_compile_options(stars_filesystem PRIVATE -Wall -Wextra -Wpedantic -Werror)
target_link_libraries(stars_filesystem PRIVATE "$<$<PLATFORM_ID:Windows>:bcrypt>")

# Archive transport also builds and runs without the game core or SDL.
if(STARS_BUILD_SDL_CLIENT OR STARS_BUILD_TESTS)
    find_package(ZLIB REQUIRED)
    add_library(stars_archive STATIC src/platform/libraryzip.cpp)
    target_include_directories(stars_archive PUBLIC "${PROJECT_SOURCE_DIR}/src/platform")
    target_link_libraries(stars_archive PRIVATE stars_filesystem stars_encoding ZLIB::ZLIB stars_options)
    target_compile_options(stars_archive PRIVATE -Wall -Wextra -Werror)
endif()

# Managed-library metadata and copies do not require game state or a desktop.
if(STARS_BUILD_SDL_CLIENT OR STARS_BUILD_TESTS)
    add_library(stars_library_storage STATIC src/platform/library_storage.cpp src/platform/library_file_io.cpp)
    target_link_libraries(stars_library_storage PUBLIC stars_filesystem PRIVATE stars_options)
    target_compile_options(stars_library_storage PRIVATE -Wall -Wextra -Wpedantic -Werror)
endif()

# File-envelope inspection uses game records without linking simulation or UI.
add_library(stars_file_inspection STATIC src/core/libraryinspect.cpp)
target_link_libraries(stars_file_inspection PUBLIC stars_game_headers stars_filesystem)
target_compile_options(stars_file_inspection PRIVATE -Wall -Wextra -Wpedantic -Werror)

# The core is shared by the SDL client, host and unit tests.
add_library(stars_core OBJECT ${STARS_CORE_SOURCES}
    src/core/record_io.cpp
    src/core/random_io.cpp
    src/core/capacity_io.cpp
    src/core/alert_io.cpp
    src/core/player_choice_io.cpp
    src/core/text_io.cpp
    src/core/host_profile.cpp
    src/core/race_query_io.cpp
    src/core/part_query_io.cpp
    src/core/research_io.cpp
    src/core/planet_query_io.cpp
    src/core/heap_io.cpp
    src/core/production_io.cpp
    src/core/turn_io.cpp
    src/core/presentation_io.cpp
    src/core/fleet_query_io.cpp
    src/core/colony_io.cpp
)
target_link_libraries(stars_core PUBLIC stars_game_headers stars_encoding stars_filesystem "$<$<PLATFORM_ID:Windows>:shell32>")

# The command-line host: the game code and src/host/host.cpp, no windows.
add_executable(stars-host src/host/host.cpp src/host/hostui.cpp)
target_link_libraries(stars-host PRIVATE stars_core)
set_target_properties(stars-host PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
)

# Both version headers are regenerated on every build so the build number
# follows HEAD; each is rewritten only when its contents change.
set(STARS_GENERATED_DIR "${CMAKE_CURRENT_BINARY_DIR}/generated")
# The platform label in the version shown (cmake/version.cmake): os-arch.
if(WIN32)
    set(STARS_PLATFORM_OS "windows")
elseif(APPLE)
    set(STARS_PLATFORM_OS "macos")
else()
    string(TOLOWER "${CMAKE_SYSTEM_NAME}" STARS_PLATFORM_OS)
endif()
if(APPLE AND CMAKE_OSX_ARCHITECTURES)
    set(STARS_PLATFORM_ARCH "${CMAKE_OSX_ARCHITECTURES}")
else()
    set(STARS_PLATFORM_ARCH "${CMAKE_SYSTEM_PROCESSOR}")
endif()
string(TOLOWER "${STARS_PLATFORM_ARCH}" STARS_PLATFORM_ARCH)
if(STARS_PLATFORM_ARCH MATCHES "^(x86_64|amd64)$")
    set(STARS_PLATFORM_ARCH "x64")
elseif(STARS_PLATFORM_ARCH MATCHES "^(arm64|aarch64)$")
    set(STARS_PLATFORM_ARCH "arm64")
elseif(STARS_PLATFORM_ARCH MATCHES ";")
    set(STARS_PLATFORM_ARCH "universal")
endif()
set(STARS_PLATFORM "${STARS_PLATFORM_OS}-${STARS_PLATFORM_ARCH}")

set(STARS_VERSION_COMMAND "${CMAKE_COMMAND}"
    -DSOURCE_DIR=${CMAKE_CURRENT_SOURCE_DIR}
    -DPLATFORM=${STARS_PLATFORM}
    -DOUTPUT=${STARS_GENERATED_DIR}/version.h
    -DVERSION_BASE=${PROJECT_VERSION}
    -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/version.cmake")
file(MAKE_DIRECTORY "${STARS_GENERATED_DIR}")
execute_process(COMMAND ${STARS_VERSION_COMMAND})
add_custom_target(stars_version
    COMMAND ${STARS_VERSION_COMMAND}
    BYPRODUCTS "${STARS_GENERATED_DIR}/version.h" "${STARS_GENERATED_DIR}/version_resource.h"
    COMMENT "Checking Stars! version"
    VERBATIM
)
add_dependencies(stars_core stars_version)

# The game's text: text/textgen.py builds the ID enums (textids.h) and the
# compressed string tables from the rows in text/*.txt.
# Python generators and test drivers share a build-local environment. Keep
# system site packages visible for the Linux D-Bus/GLib test drivers, which
# use the OS-provided Python bindings.
find_package(Python3 3.12 REQUIRED COMPONENTS Interpreter)

set(STARS_PYTHON_VENV "${CMAKE_BINARY_DIR}/python-venv")
if(WIN32)
    set(STARS_PYTHON_VENV_SCRIPTS_EXECUTABLE "${STARS_PYTHON_VENV}/Scripts/python.exe")
    set(STARS_PYTHON_VENV_BIN_EXECUTABLE "${STARS_PYTHON_VENV}/bin/python.exe")
else()
    set(STARS_PYTHON_VENV_SCRIPTS_EXECUTABLE "${STARS_PYTHON_VENV}/bin/python")
    set(STARS_PYTHON_VENV_BIN_EXECUTABLE "${STARS_PYTHON_VENV}/bin/python")
endif()
if(NOT EXISTS "${STARS_PYTHON_VENV_SCRIPTS_EXECUTABLE}" AND NOT EXISTS "${STARS_PYTHON_VENV_BIN_EXECUTABLE}")
    execute_process(
        COMMAND "${Python3_EXECUTABLE}" -m venv --system-site-packages --without-pip "${STARS_PYTHON_VENV}"
        RESULT_VARIABLE STARS_VENV_FAILED
        OUTPUT_VARIABLE STARS_VENV_OUTPUT
        ERROR_VARIABLE STARS_VENV_ERROR
    )
    if(STARS_VENV_FAILED)
        message(FATAL_ERROR "Could not create the Python build environment.\n${STARS_VENV_OUTPUT}${STARS_VENV_ERROR}")
    endif()
endif()
if(EXISTS "${STARS_PYTHON_VENV_SCRIPTS_EXECUTABLE}")
    set(STARS_PYTHON_VENV_EXECUTABLE "${STARS_PYTHON_VENV_SCRIPTS_EXECUTABLE}")
elseif(EXISTS "${STARS_PYTHON_VENV_BIN_EXECUTABLE}")
    set(STARS_PYTHON_VENV_EXECUTABLE "${STARS_PYTHON_VENV_BIN_EXECUTABLE}")
else()
    message(FATAL_ERROR "Python created ${STARS_PYTHON_VENV}, but its interpreter was not found in Scripts or bin.")
endif()
execute_process(
    COMMAND "${STARS_PYTHON_VENV_EXECUTABLE}" -m ensurepip --upgrade
    RESULT_VARIABLE STARS_ENSUREPIP_FAILED
    OUTPUT_VARIABLE STARS_ENSUREPIP_OUTPUT
    ERROR_VARIABLE STARS_ENSUREPIP_ERROR
)
if(STARS_ENSUREPIP_FAILED)
    message(FATAL_ERROR "Could not bootstrap pip in ${STARS_PYTHON_VENV}. Check that Python includes venv and ensurepip support.\n${STARS_ENSUREPIP_OUTPUT}${STARS_ENSUREPIP_ERROR}")
endif()
execute_process(
    COMMAND "${STARS_PYTHON_VENV_EXECUTABLE}" -m pip install --disable-pip-version-check
        --requirement "${CMAKE_CURRENT_SOURCE_DIR}/requirements-build.txt"
    RESULT_VARIABLE STARS_PYTHON_PACKAGES_FAILED
    OUTPUT_VARIABLE STARS_PYTHON_PACKAGES_OUTPUT
    ERROR_VARIABLE STARS_PYTHON_PACKAGES_ERROR
)
if(STARS_PYTHON_PACKAGES_FAILED)
    message(FATAL_ERROR "Could not install the Python build requirements into ${STARS_PYTHON_VENV}. Check network access and pip.\n${STARS_PYTHON_PACKAGES_OUTPUT}${STARS_PYTHON_PACKAGES_ERROR}")
endif()
set(Python3_EXECUTABLE "${STARS_PYTHON_VENV_EXECUTABLE}")
set(STARS_TEXT_SOURCES text/strings.txt text/messages.txt text/tutorial.txt text/planets.txt)
list(TRANSFORM STARS_TEXT_SOURCES PREPEND "${CMAKE_CURRENT_SOURCE_DIR}/")
set(STARS_TEXT_OUTPUTS textids.h text_strings.cpp text_messages.cpp text_planets.cpp text_tutorial.cpp)
list(TRANSFORM STARS_TEXT_OUTPUTS PREPEND "${STARS_GENERATED_DIR}/")
add_custom_command(
    OUTPUT ${STARS_TEXT_OUTPUTS}
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/text/textgen.py" "${STARS_GENERATED_DIR}"
    DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/text/textgen.py" ${STARS_TEXT_SOURCES}
    COMMENT "Building the text tables"
    VERBATIM
)
add_custom_target(stars_text DEPENDS ${STARS_TEXT_OUTPUTS})

# The data tables: data/datagen.py builds dataids.h (the hull, part,
# starting design and AI recipe enums) and data_tables.cpp (the parts, races,
# default battle plans and AI recipes) from data/**/*.yaml.
file(GLOB_RECURSE STARS_DATA_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/data/*.yaml")
set(STARS_DATA_OUTPUTS "${STARS_GENERATED_DIR}/dataids.h" "${STARS_GENERATED_DIR}/data_tables.cpp")
add_custom_command(
    OUTPUT ${STARS_DATA_OUTPUTS}
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/data/datagen.py" "${STARS_GENERATED_DIR}"
    DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/data/datagen.py" ${STARS_DATA_SOURCES}
    COMMENT "Building the data tables"
    VERBATIM
)
add_custom_target(stars_data DEPENDS ${STARS_DATA_OUTPUTS})

# Everything that includes enums.h needs textids.h and dataids.h first.
add_dependencies(stars_game_headers stars_text stars_data stars_version)
target_sources(stars_core PRIVATE
    "${STARS_GENERATED_DIR}/text_strings.cpp"
    "${STARS_GENERATED_DIR}/text_messages.cpp"
    "${STARS_GENERATED_DIR}/text_planets.cpp"
    "${STARS_GENERATED_DIR}/data_tables.cpp"
)

# The game's headers are found for #include "..." only (-iquote): strings.h
# is the game's string table, and glibc's <string.h> includes the system
# <strings.h>. The resource compiler takes them as include directories.
foreach(STARS_INCLUDE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/src/core" "${CMAKE_CURRENT_SOURCE_DIR}/src/platform" "${STARS_GENERATED_DIR}")
    target_compile_options(stars_game_headers INTERFACE "$<$<COMPILE_LANGUAGE:C,CXX>:-iquote${STARS_INCLUDE_DIR}>")
    target_include_directories(stars_game_headers INTERFACE "$<$<COMPILE_LANGUAGE:RC>:${STARS_INCLUDE_DIR}>")
endforeach()

# Resource headers are also consumed by native SDK reference tests.
add_library(stars_resource_headers INTERFACE)
add_dependencies(stars_resource_headers stars_version)
foreach(STARS_INCLUDE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/res" "${STARS_GENERATED_DIR}")
    target_compile_options(stars_resource_headers INTERFACE "$<$<COMPILE_LANGUAGE:C,CXX>:-iquote${STARS_INCLUDE_DIR}>")
    target_include_directories(stars_resource_headers INTERFACE "$<$<COMPILE_LANGUAGE:RC>:${STARS_INCLUDE_DIR}>")
endforeach()

# Plain char retains the original MSC signedness. Shared SDK C vectors use
# the same scalar and floating-operation policy as application consumers.
target_compile_options(stars_options INTERFACE
    $<$<COMPILE_LANGUAGE:C,CXX>:-fsigned-char>
    $<$<COMPILE_LANGUAGE:C,CXX>:-fno-fast-math>
    $<$<COMPILE_LANGUAGE:C,CXX>:-ffp-contract=off>
)

# Binary64 operation boundaries are intentional; see docs/DOUBLE-PRECISION.md.
include(CheckCXXSourceCompiles)
check_cxx_source_compiles("
    #include <float.h>
    #if DBL_MANT_DIG != 53 || DBL_MAX_EXP != 1024 || FLT_EVAL_METHOD != 0
    #error unsupported double evaluation
    #endif
    int main(void) { return 0; }" STARS_BINARY64_DOUBLE_CXX20)
if(NOT STARS_BINARY64_DOUBLE_CXX20)
    message(FATAL_ERROR "Stars requires binary64 double without excess evaluation precision")
endif()

# Probe the language/library facilities used by the native interfaces.
check_cxx_source_compiles("
    #include <span>
    #include <bit>
    #include <cstdint>
    struct Probe { int i; };
    constinit Probe probe{.i = 20};
    int main() {
        int values[1] = {probe.i};
        std::span<int> view(values);
        return std::bit_cast<std::uint32_t>(1.0f) == 0 || view.size() != 1;
    }" STARS_CXX20_INTERFACES)
if(NOT STARS_CXX20_INTERFACES)
    message(FATAL_ERROR "Stars requires C++20 designated initializers, constinit, span and bit_cast")
endif()

if(NOT WIN32)
    target_link_libraries(stars_options INTERFACE m)
endif()
if(STARS_BUILD_TESTS OR STARS_BUILD_WIN32_REFERENCE_TESTS)
    enable_testing()
    if(STARS_BUILD_TESTS)
        add_test(NAME test_clang_compiler_policy
            COMMAND "${CMAKE_COMMAND}" -P "${PROJECT_SOURCE_DIR}/tests/cmake/test_clang_policy.cmake")
    endif()
    foreach(scenario workflow definitions score_victory freight_cycle fleet_gift gate_transit rejects batch conditional_batch report_orders report_exact_load report_percent report_fuel_wait)
        add_test(NAME host_cli_${scenario} COMMAND "${Python3_EXECUTABLE}"
            "${PROJECT_SOURCE_DIR}/tests/scaffold/host_workflows.py" "$<TARGET_FILE:stars-host>" ${scenario})
        set_tests_properties(host_cli_${scenario} PROPERTIES LABELS "host-workflow" TIMEOUT 90)
    endforeach()
    set_property(TEST host_cli_workflow host_cli_batch host_cli_conditional_batch
        host_cli_score_victory host_cli_freight_cycle host_cli_fleet_gift host_cli_gate_transit APPEND PROPERTY LABELS player-campaign)
    foreach(scenario minefield_campaign colony_landing salvage_recovery orbital_terraform remote_mining)
        add_test(NAME host_cli_${scenario} COMMAND "${Python3_EXECUTABLE}"
            "${PROJECT_SOURCE_DIR}/tests/scaffold/${scenario}.py" "$<TARGET_FILE:stars-host>")
        set_tests_properties(host_cli_${scenario} PROPERTIES LABELS "host-workflow;player-campaign" TIMEOUT 90)
    endforeach()
    function(add_turn_campaigns script)
        foreach(scenario IN LISTS ARGN)
            add_test(NAME host_cli_turn_${scenario} COMMAND "${Python3_EXECUTABLE}"
                "${PROJECT_SOURCE_DIR}/tests/scaffold/${script}.py" "$<TARGET_FILE:stars-host>" ${scenario})
            set_tests_properties(host_cli_turn_${scenario} PROPERTIES LABELS "host-workflow;player-campaign;${script}" TIMEOUT 90)
        endforeach()
    endfunction()
    add_turn_campaigns(turn_campaigns fuel_policy optimal_pickup cargo_policy freight_relay named_supplier_wait
        orbital_depot wormhole_roundtrip convoy_follow long_convoy_follow pursuit_boundaries removed_mine_waypoint
        fleet_tasks gate_network scanner_theft
        bulk_freight bulk_threshold deep_space_jumpgate engine_hazards fuel_generator)
    add_turn_campaigns(turn_industry packet_launch packet_arrival packet_terraform packet_notices fleet_repair
        colony_rebuild passenger_growth recycling ground_assault orbital_bombing crowded_shipyard starbase_refits shipyard_notices
        terraform_queue standing_production research_limit random_events production_queue_boundaries packet_launch_identity
        research_unlock_notices crowded_shipyard_selection routed_construction elimination_score)
    add_turn_campaigns(turn_specialist colony_templates mine_schedule mine_notices minefield_corridor_limits mine_detonation gift_capacity
        packet_immunity route_handoff contested_settlement settlement_casualties mystery_trader_offers
        minefield_collision_edges mine_sweep_diplomacy mine_sweep_power_limit packet_impact_edges packet_overcrowded_impact)
    add_turn_campaigns(turn_readiness submission_receipts draft_submission foreign_submission elimination_receipt
        eliminated_submission generation_recovery generation_player_limits backup_rotation backup_permissions publication_file_limit)
    set_tests_properties(host_cli_turn_backup_permissions host_cli_turn_publication_file_limit PROPERTIES SKIP_RETURN_CODE 77)
    # Allow the 700-turn fixture setup and the rollback checks that follow.
    set_tests_properties(host_cli_turn_publication_file_limit PROPERTIES TIMEOUT 600)
    add_turn_campaigns(waypoint_resolution depleted_fleets colony_equipment miner_rendezvous merge_targets
        gift_recipients orbital_suppliers mined_cargo_balance freight_constraints field_capacity last_field_slot
        retired_supplier tanker_release tanker_shortfall fuel_and_dunnage delayed_salvage trader_recycling
        battle_orders battle_delay_notice mining_fuel dispatch_ledger dispatch_amount scout_recycling
        merge_after_departure dispatch_after_resupply inhabited_mining scrap_capacity landing_capacity
        dispatch_target_boundaries vanished_waypoint_targets optimal_fuel_boundaries replayed_colonist_landings)
    add_executable(stars-test-nativeformat tests/compat/nativeformat.cpp)
    target_link_libraries(stars-test-nativeformat PRIVATE stars_format)
    target_compile_options(stars-test-nativeformat PRIVATE -Wall -Wextra -Wpedantic -Werror)
    add_test(NAME test_nativeformat COMMAND stars-test-nativeformat)
    set_tests_properties(test_nativeformat PROPERTIES LABELS "build;encoding" TIMEOUT 30)
    add_executable(stars-test-enum-abi tests/compat/enum_abi.cpp)
    target_link_libraries(stars-test-enum-abi PRIVATE stars_game_headers)
    target_compile_options(stars-test-enum-abi PRIVATE -Wall -Wextra -Werror)
    add_test(NAME test_enum_abi COMMAND stars-test-enum-abi)
    set_tests_properties(test_enum_abi PROPERTIES LABELS build TIMEOUT 30)
    add_executable(stars-test-filefamily tests/compat/filefamily.cpp)
    target_link_libraries(stars-test-filefamily PRIVATE stars_filesystem)
    target_compile_options(stars-test-filefamily PRIVATE -Wall -Wextra -Wpedantic -Werror)
    add_test(NAME test_filefamily_contract COMMAND stars-test-filefamily)
    set_tests_properties(test_filefamily_contract PROPERTIES TIMEOUT 30)
    add_executable(stars-test-fileio tests/compat/fileio.cpp)
    target_link_libraries(stars-test-fileio PRIVATE stars_filesystem)
    target_compile_options(stars-test-fileio PRIVATE -Wall -Wextra -Wpedantic -Werror)
    add_test(NAME test_fileio_contract COMMAND stars-test-fileio)
    set_tests_properties(test_fileio_contract PROPERTIES TIMEOUT 30)
endif()
if(STARS_BUILD_TESTS)
    add_executable(stars-test-archive tests/compat/archive.cpp)
    target_link_libraries(stars-test-archive PRIVATE stars_archive)
    target_compile_options(stars-test-archive PRIVATE -Wall -Wextra -Wpedantic -Werror)
    add_test(NAME test_archive_contract COMMAND "${Python3_EXECUTABLE}"
        "${PROJECT_SOURCE_DIR}/tests/compat/test_archive.py" "$<TARGET_FILE:stars-test-archive>")
    set_tests_properties(test_archive_contract PROPERTIES LABELS "archive" TIMEOUT 60)
    add_executable(stars-test-file-inspection tests/compat/file_inspection.cpp)
    target_link_libraries(stars-test-file-inspection PRIVATE stars_file_inspection)
    target_compile_options(stars-test-file-inspection PRIVATE -Wall -Wextra -Wpedantic -Werror)
    add_test(NAME test_file_inspection_contract COMMAND "${Python3_EXECUTABLE}"
        "${PROJECT_SOURCE_DIR}/tests/compat/test_file_inspection.py"
        "$<TARGET_FILE:stars-test-file-inspection>")
    set_tests_properties(test_file_inspection_contract PROPERTIES LABELS "file-inspection" TIMEOUT 60)
    add_executable(stars-witness-library-copy tests/witnesses/library_copy.cpp)
    target_link_libraries(stars-witness-library-copy PRIVATE stars_library_storage)
    target_compile_options(stars-witness-library-copy PRIVATE -Wall -Wextra -Wpedantic -Werror -UNDEBUG)
    add_executable(stars-test-library-storage tests/compat/library_storage.cpp)
    target_link_libraries(stars-test-library-storage PRIVATE stars_library_storage)
    target_compile_options(stars-test-library-storage PRIVATE -Wall -Wextra -Wpedantic -Werror -UNDEBUG)
    add_test(NAME test_library_storage_contract COMMAND "${Python3_EXECUTABLE}"
        "${PROJECT_SOURCE_DIR}/tests/compat/test_library_storage.py"
        "$<TARGET_FILE:stars-test-library-storage>" "$<TARGET_FILE:stars-witness-library-copy>")
    set_tests_properties(test_library_storage_contract PROPERTIES LABELS "library-storage" TIMEOUT 60)
    add_executable(stars-test-native-publication tests/compat/native_publication.cpp)
    target_link_libraries(stars-test-native-publication PRIVATE stars_filesystem)
    target_compile_options(stars-test-native-publication PRIVATE -Wall -Wextra -Wpedantic -Werror -UNDEBUG)
    add_test(NAME test_native_publication COMMAND stars-test-native-publication)
    set_tests_properties(test_native_publication PROPERTIES LABELS "ownership;lifetime" TIMEOUT 30)
    add_executable(stars-test-encoding-views tests/compat/encoding_views.cpp)
    target_link_libraries(stars-test-encoding-views PRIVATE stars_encoding stars_sanitizers)
    target_compile_options(stars-test-encoding-views PRIVATE -Wall -Wextra -Wpedantic -Werror)
    add_test(NAME test_encoding_views COMMAND stars-test-encoding-views)
    set_tests_properties(test_encoding_views PROPERTIES LABELS "build;encoding" TIMEOUT 30)
    add_executable(stars-test-wire-codecs tests/compat/wire_codecs.cpp tests/compat/popup_payload_reference.c)
    target_link_libraries(stars-test-wire-codecs PRIVATE stars_game_headers)
    target_compile_options(stars-test-wire-codecs PRIVATE -Wall -Wextra -Werror)
    add_test(NAME test_wire_codecs COMMAND stars-test-wire-codecs)
    set_tests_properties(test_wire_codecs PROPERTIES LABELS "build;wire" TIMEOUT 30)
    add_executable(stars-test-wire-codecs-natural tests/compat/wire_codecs.cpp tests/compat/popup_payload_reference.c)
    target_link_libraries(stars-test-wire-codecs-natural PRIVATE stars_game_headers)
    target_compile_definitions(stars-test-wire-codecs-natural PRIVATE STARS_TEST_NATURAL_RECORD_LAYOUT=1)
    target_compile_options(stars-test-wire-codecs-natural PRIVATE -Wall -Wextra -Werror)
    add_test(NAME test_wire_codecs_natural COMMAND stars-test-wire-codecs-natural)
    set_tests_properties(test_wire_codecs_natural PROPERTIES LABELS "build;wire" TIMEOUT 30)
    add_test(NAME test_wire_inventory COMMAND "${Python3_EXECUTABLE}"
        "${PROJECT_SOURCE_DIR}/tests/cmake/check_wire_inventory.py"
        "${PROJECT_SOURCE_DIR}" "${CMAKE_BINARY_DIR}/wire-inventory.json")
    set_tests_properties(test_wire_inventory PROPERTIES LABELS "build;wire" TIMEOUT 30)
    add_executable(stars-catalog-dump tests/compat/catalog_dump.cpp)
    target_link_libraries(stars-catalog-dump PRIVATE stars_game_headers)
    add_test(NAME test_catalog_bytes COMMAND "${Python3_EXECUTABLE}"
        "${PROJECT_SOURCE_DIR}/tests/compat/check_catalog.py" "$<TARGET_FILE:stars-catalog-dump>")
    set_tests_properties(test_catalog_bytes PROPERTIES LABELS build TIMEOUT 30)
    add_executable(stars-layout-c tests/compat/record_layout.c)
    add_executable(stars-layout-cxx tests/compat/record_layout.cpp)
    target_link_libraries(stars-layout-c PRIVATE stars_game_headers)
    target_link_libraries(stars-layout-cxx PRIVATE stars_game_headers)
    add_test(NAME test_record_layout COMMAND "${Python3_EXECUTABLE}"
        "${PROJECT_SOURCE_DIR}/tests/compat/check_record_layout.py"
        "$<TARGET_FILE:stars-layout-c>" "$<TARGET_FILE:stars-layout-cxx>")
    set_tests_properties(test_record_layout PROPERTIES LABELS "build" TIMEOUT 30)
endif()

if(STARS_BUILD_SDL_CLIENT)
    if(STARS_BUILD_TESTS)
        add_executable(stars-test-filesystem tests/compat/filesystem.cpp)
        target_link_libraries(stars-test-filesystem PRIVATE stars_filesystem)
        target_compile_options(stars-test-filesystem PRIVATE -Wall -Wextra -Wpedantic -Werror)
        add_test(NAME win32_utf8_filesystem COMMAND stars-test-filesystem)
        set_tests_properties(win32_utf8_filesystem PROPERTIES LABELS compat TIMEOUT 30)
    endif()
    include(cmake/sdl-client.cmake)
    if(TARGET stars-compat-client-startup)
        add_test(NAME win32_client_newgame_create_failure_dummy COMMAND "${Python3_EXECUTABLE}"
            "${PROJECT_SOURCE_DIR}/tests/compat/run_newgame.py" "$<TARGET_FILE:stars-compat-client-startup>" --create-failure)
        set_tests_properties(win32_client_newgame_create_failure_dummy PROPERTIES LABELS "client;library" TIMEOUT 180
            ENVIRONMENT "SDL_VIDEODRIVER=dummy;SDL_AUDIODRIVER=dummy;STARS_SDL_RENDERER=software;STARS_FILE_DIALOG_BACKEND=compat")
    endif()
elseif(STARS_BUILD_TESTS)
    set(STARS_TEST_DIR "${CMAKE_BINARY_DIR}/tests")
    file(MAKE_DIRECTORY "${STARS_TEST_DIR}/data")
    execute_process(COMMAND "${Python3_EXECUTABLE}" "${PROJECT_SOURCE_DIR}/tests/scaffold/utf8_fixtures.py"
        "${PROJECT_SOURCE_DIR}/tests/scaffold/fixtures/newgame/tiny/humanoid.r1"
        "${STARS_TEST_DIR}/data/humanoid.r1" COMMAND_ERROR_IS_FATAL ANY)
    file(GLOB STARS_UNIT_TESTS CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/tests/unit/test_*.cpp")
    # These tests need the desktop UI and its private file adapters.
    list(REMOVE_ITEM STARS_UNIT_TESTS "${CMAKE_CURRENT_SOURCE_DIR}/tests/unit/test_native_ports.cpp"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/unit/test_native_fileui.cpp")
    set(STARS_HOST_TEST_TARGETS)
    foreach(STARS_UNIT_TEST IN LISTS STARS_UNIT_TESTS)
        get_filename_component(STARS_TEST_NAME "${STARS_UNIT_TEST}" NAME_WE)
        add_executable(${STARS_TEST_NAME} "${STARS_UNIT_TEST}" tests/unit/stars_test.cpp src/host/hostui.cpp)
        target_link_libraries(${STARS_TEST_NAME} PRIVATE stars_core)
        target_include_directories(${STARS_TEST_NAME} PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/tests/unit")
        target_compile_definitions(${STARS_TEST_NAME} PRIVATE STARS_TEST_GOLDEN_DIR="${CMAKE_CURRENT_SOURCE_DIR}/tests/unit/golden")
        set_target_properties(${STARS_TEST_NAME} PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${STARS_TEST_DIR}")
        if(WIN32)
            # SDK macros from Acutest collide with the owned C++ declarations.
            target_compile_definitions(${STARS_TEST_NAME} PRIVATE STARS_USE_WIN_STUBS=1)
            add_test(NAME ${STARS_TEST_NAME} COMMAND "${Python3_EXECUTABLE}"
                "${PROJECT_SOURCE_DIR}/tests/unit/run_isolated.py" "$<TARGET_FILE:${STARS_TEST_NAME}>")
        else()
            add_test(NAME ${STARS_TEST_NAME} COMMAND ${STARS_TEST_NAME})
        endif()
        set_tests_properties(${STARS_TEST_NAME} PROPERTIES WORKING_DIRECTORY "${STARS_TEST_DIR}")
        list(APPEND STARS_HOST_TEST_TARGETS ${STARS_TEST_NAME})
    endforeach()
    add_test(NAME test_host_turn_publication COMMAND "${Python3_EXECUTABLE}"
        "${PROJECT_SOURCE_DIR}/tests/compat/run_host_rollback.py" "$<TARGET_FILE:stars-host>")
    add_custom_target(stars-host-unit-tests DEPENDS ${STARS_HOST_TEST_TARGETS})
endif()
if(NOT STARS_BUILD_SDL_CLIENT)
    include(cmake/install.cmake)
endif()
if(STARS_BUILD_WIN32_REFERENCE_TESTS)
    if(NOT WIN32)
        message(FATAL_ERROR "SDK reference tests require a Windows toolchain")
    endif()
    enable_language(RC)
    include(cmake/win32-reference-tests.cmake)
endif()

include(cmake/modules.cmake)
include(cmake/controls.cmake)
include(cmake/battlelab.cmake)
if(STARS_BUILD_SDL_CLIENT AND STARS_BUILD_TESTS)
    set_property(SOURCE compat/win32/src/menu.cpp TARGET_DIRECTORY stars_win32 APPEND PROPERTY COMPILE_DEFINITIONS STARS_TEST_UI_HARNESS=1)
    foreach(target stars-sdl stars-battle-lab)
        target_compile_definitions(${target} PRIVATE STARS_TEST_UI_HARNESS=1)
        target_sources(${target} PRIVATE tests/ui/driver.cpp)
    endforeach()
    if(TEST win32_client_newgame_dummy)
        get_test_property(win32_client_newgame_dummy ENVIRONMENT newgame_environment)
        foreach(scenario first_turn transaction switch_save_orders switch_save_history switch_submit_orders
                         switch_submit_history create_fail_universe create_fail_host uppercase recent_startup library_roots
                         managed_game latest_player file_import open_import external_open startup_import)
            add_test(NAME win32_client_newgame_${scenario}_dummy COMMAND "${Python3_EXECUTABLE}"
                "${PROJECT_SOURCE_DIR}/tests/compat/run_newgame.py" "$<TARGET_FILE:stars-compat-client-startup>" --case ${scenario})
            set_tests_properties(win32_client_newgame_${scenario}_dummy PROPERTIES LABELS client TIMEOUT 200
                ENVIRONMENT "${newgame_environment}")
        endforeach()
    endif()
    if((APPLE OR WIN32) AND TEST win32_native_tutorial_smoke_dummy)
        get_test_property(win32_native_tutorial_smoke_dummy ENVIRONMENT tutorial_environment)
        add_test(NAME win32_native_tutorial_merge_cycle_dummy COMMAND "${Python3_EXECUTABLE}"
            "${PROJECT_SOURCE_DIR}/tests/compat/run_native_tutorial.py" "$<TARGET_FILE:stars-native-tutorial>"
            "${CMAKE_BINARY_DIR}/test-client/tutorial-merge-cycle-dummy" merge-cycle)
        set_tests_properties(win32_native_tutorial_merge_cycle_dummy PROPERTIES LABELS "client;tutorial-partial;player-campaign"
            TIMEOUT 1260 ENVIRONMENT "${tutorial_environment}")
        add_test(NAME win32_native_tutorial_stargate_cycle_dummy COMMAND "${Python3_EXECUTABLE}"
            "${PROJECT_SOURCE_DIR}/tests/compat/run_native_tutorial.py" "$<TARGET_FILE:stars-native-tutorial>"
            "${CMAKE_BINARY_DIR}/test-client/tutorial-stargate-cycle-dummy" stargate-cycle)
        set_tests_properties(win32_native_tutorial_stargate_cycle_dummy PROPERTIES LABELS "client;tutorial-partial;player-campaign"
            TIMEOUT 1500 ENVIRONMENT "${tutorial_environment}")
    endif()
    if(TEST win32_client_continue_dummy)
        get_test_property(win32_client_continue_dummy ENVIRONMENT continue_environment)
        foreach(mode fleet polish)
            if(NOT TEST win32_client_${mode}_dummy)
                add_test(NAME win32_client_${mode}_dummy COMMAND "${Python3_EXECUTABLE}"
                    "${PROJECT_SOURCE_DIR}/tests/compat/run_client_continue.py" "$<TARGET_FILE:stars-compat-client-startup>")
                set_tests_properties(win32_client_${mode}_dummy PROPERTIES LABELS client TIMEOUT 200
                    ENVIRONMENT "${continue_environment};STARS_CLIENT_WORKFLOW=${mode}")
                if(mode STREQUAL "polish")
                    set_property(TEST win32_client_${mode}_dummy APPEND PROPERTY ENVIRONMENT "STARS_CLIENT_CHECKPOINT=010")
                endif()
            endif()
        endforeach()
    endif()
    foreach(scenario campaign_archive turn_recovery race_versions)
        add_test(NAME ui_harness_${scenario} COMMAND "${Python3_EXECUTABLE}"
            "${PROJECT_SOURCE_DIR}/tests/ui/${scenario}.py" "$<TARGET_FILE:stars-sdl>")
        set_tests_properties(ui_harness_${scenario} PROPERTIES LABELS "client;ui-harness;player-campaign" TIMEOUT 120)
    endforeach()
    add_test(NAME desktop_turn_batch COMMAND "${Python3_EXECUTABLE}" "${PROJECT_SOURCE_DIR}/tests/scaffold/turn_batch.py"
        "$<TARGET_FILE:stars-host>" "$<TARGET_FILE:stars-sdl>")
    set_tests_properties(desktop_turn_batch PROPERTIES LABELS "host-workflow;player-campaign" TIMEOUT 120)
    foreach(destination fixed moving)
        add_test(NAME ui_harness_waypoint_${destination} COMMAND "${Python3_EXECUTABLE}"
            "${PROJECT_SOURCE_DIR}/tests/ui/waypoint_target.py" "$<TARGET_FILE:stars-sdl>" "$<TARGET_FILE:stars-host>" ${destination})
        set_tests_properties(ui_harness_waypoint_${destination} PROPERTIES LABELS "client;ui-harness;player-campaign" TIMEOUT 120)
    endforeach()
    foreach(scenario convoy allied_supplies minefield_orders missed_turn battle_plan_orders salvage_pickup)
        add_test(NAME ui_harness_campaign_${scenario} COMMAND "${Python3_EXECUTABLE}"
            "${PROJECT_SOURCE_DIR}/tests/ui/${scenario}.py" "$<TARGET_FILE:stars-sdl>" "$<TARGET_FILE:stars-host>")
        set_tests_properties(ui_harness_campaign_${scenario} PROPERTIES LABELS "client;ui-harness;player-campaign" TIMEOUT 120)
    endforeach()
    add_test(NAME ui_harness_campaign_battle_plan_keyboard COMMAND "${Python3_EXECUTABLE}"
        "${PROJECT_SOURCE_DIR}/tests/ui/battle_plan_orders.py" "$<TARGET_FILE:stars-sdl>" "$<TARGET_FILE:stars-host>" --keyboard)
    set_tests_properties(ui_harness_campaign_battle_plan_keyboard PROPERTIES LABELS "client;ui-harness;player-campaign" TIMEOUT 120)
    add_test(NAME ui_harness_campaign_endurance_player COMMAND "${Python3_EXECUTABLE}"
        "${PROJECT_SOURCE_DIR}/tests/ui/endurance_player.py" "$<TARGET_FILE:stars-sdl>" "$<TARGET_FILE:stars-host>")
    add_test(NAME ui_harness_exchange COMMAND "${Python3_EXECUTABLE}"
        "${PROJECT_SOURCE_DIR}/tests/ui/exchange.py" "$<TARGET_FILE:stars-sdl>" "$<TARGET_FILE:stars-host>")
    add_test(NAME ui_harness_exchange_inbox COMMAND "${Python3_EXECUTABLE}"
        "${PROJECT_SOURCE_DIR}/tests/ui/exchange.py" "$<TARGET_FILE:stars-sdl>" "$<TARGET_FILE:stars-host>" --read-inbox)
    add_test(NAME ui_harness_exchange_second_year COMMAND "${Python3_EXECUTABLE}"
        "${PROJECT_SOURCE_DIR}/tests/ui/exchange.py" "$<TARGET_FILE:stars-sdl>" "$<TARGET_FILE:stars-host>" --second-year)
    add_test(NAME ui_harness_exchange_auto_host COMMAND "${Python3_EXECUTABLE}"
        "${PROJECT_SOURCE_DIR}/tests/ui/exchange.py" "$<TARGET_FILE:stars-sdl>" "$<TARGET_FILE:stars-host>" --auto-host)
    add_test(NAME ui_harness_transport_presets COMMAND "${Python3_EXECUTABLE}"
        "${PROJECT_SOURCE_DIR}/tests/ui/exchange.py" "$<TARGET_FILE:stars-sdl>" "$<TARGET_FILE:stars-host>" --transport)
    add_test(NAME ui_harness_construction COMMAND "${Python3_EXECUTABLE}"
        "${PROJECT_SOURCE_DIR}/tests/ui/exchange.py" "$<TARGET_FILE:stars-sdl>" "$<TARGET_FILE:stars-host>" --construction)
    add_test(NAME ui_harness_retire_design COMMAND "${Python3_EXECUTABLE}"
        "${PROJECT_SOURCE_DIR}/tests/ui/exchange.py" "$<TARGET_FILE:stars-sdl>" "$<TARGET_FILE:stars-host>" --retire-design)
    set_tests_properties(ui_harness_retire_design PROPERTIES LABELS "client;ui-harness;player-campaign" TIMEOUT 120)
    add_test(NAME ui_harness_interrupted_construction COMMAND "${Python3_EXECUTABLE}"
        "${PROJECT_SOURCE_DIR}/tests/ui/exchange.py" "$<TARGET_FILE:stars-sdl>" "$<TARGET_FILE:stars-host>" --interrupted)
    add_test(NAME ui_harness_routed_construction COMMAND "${Python3_EXECUTABLE}"
        "${PROJECT_SOURCE_DIR}/tests/ui/exchange.py" "$<TARGET_FILE:stars-sdl>" "$<TARGET_FILE:stars-host>" --routed)
    add_test(NAME ui_harness_route COMMAND "${Python3_EXECUTABLE}"
        "${PROJECT_SOURCE_DIR}/tests/ui/exchange.py" "$<TARGET_FILE:stars-sdl>" "$<TARGET_FILE:stars-host>" --route)
    add_test(NAME ui_harness_exchange_stale_year COMMAND "${Python3_EXECUTABLE}"
        "${PROJECT_SOURCE_DIR}/tests/ui/exchange.py" "$<TARGET_FILE:stars-sdl>" "$<TARGET_FILE:stars-host>" --stale-year)
    add_test(NAME ui_harness_orders_export_recovery COMMAND "${Python3_EXECUTABLE}"
        "${PROJECT_SOURCE_DIR}/tests/ui/orders_export_recovery.py" "$<TARGET_FILE:stars-sdl>" "$<TARGET_FILE:stars-host>")
    set_tests_properties(ui_harness_orders_export_recovery PROPERTIES LABELS "client;ui-harness;player-campaign" TIMEOUT 120)
    set_tests_properties(ui_harness_campaign_endurance_player ui_harness_exchange ui_harness_exchange_auto_host ui_harness_construction ui_harness_interrupted_construction ui_harness_routed_construction ui_harness_transport_presets ui_harness_route ui_harness_exchange_stale_year ui_harness_exchange_second_year ui_harness_exchange_inbox PROPERTIES LABELS "client;ui-harness;player-campaign" TIMEOUT 120)
    foreach(mode planets fleets contacts battles replay technology scores score_chart colony scanner layout survey reorganize research designer middle_ruler transfer exchange_ships exchange_cargo)
        add_test(NAME ui_harness_campaign_${mode} COMMAND "${Python3_EXECUTABLE}"
            "${PROJECT_SOURCE_DIR}/tests/ui/campaign.py" "$<TARGET_FILE:stars-sdl>" "$<TARGET_FILE:stars-host>" ${mode})
        set_tests_properties(ui_harness_campaign_${mode} PROPERTIES LABELS "client;ui-harness;player-campaign" TIMEOUT 180)
    endforeach()
    foreach(scenario library host game multiplayer battlelab battlelab_pairs map_reports save_formats tutorial_assisted race_design custom_race_campaign)
        if(scenario MATCHES "^battlelab")
            set(client stars-battle-lab)
        else()
            set(client stars-sdl)
        endif()
        add_test(NAME ui_harness_${scenario} COMMAND "${Python3_EXECUTABLE}"
            "${PROJECT_SOURCE_DIR}/tests/ui/scenarios.py" "$<TARGET_FILE:${client}>" ${scenario})
        set_tests_properties(ui_harness_${scenario} PROPERTIES LABELS "client;ui-harness" TIMEOUT 90)
    endforeach()
    set_property(TEST ui_harness_game ui_harness_multiplayer ui_harness_map_reports ui_harness_save_formats
        ui_harness_tutorial_assisted ui_harness_custom_race_campaign APPEND PROPERTY LABELS player-campaign)
endif()
include(cmake/strict-cpp.cmake)
include(cmake/cpp-interface-checks.cmake)
