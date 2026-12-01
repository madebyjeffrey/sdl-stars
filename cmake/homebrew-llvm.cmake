# Apple Clang cannot supply CMake's C++ module dependency scanning. Use the
# same Homebrew LLVM installation for C, C++ and the AppKit adapters.
if(NOT CMAKE_HOST_APPLE OR (CMAKE_SYSTEM_NAME AND NOT CMAKE_SYSTEM_NAME STREQUAL "Darwin"))
    return()
endif()

find_program(STARS_HOMEBREW_EXECUTABLE brew HINTS /opt/homebrew/bin /usr/local/bin)
if(NOT STARS_HOMEBREW_EXECUTABLE)
    message(FATAL_ERROR "macOS builds require Homebrew LLVM. Install Homebrew, then run: brew install llvm")
endif()
execute_process(COMMAND "${STARS_HOMEBREW_EXECUTABLE}" --prefix llvm
    RESULT_VARIABLE STARS_HOMEBREW_LLVM_RESULT
    OUTPUT_VARIABLE STARS_HOMEBREW_LLVM_PREFIX
    ERROR_VARIABLE STARS_HOMEBREW_LLVM_ERROR
    OUTPUT_STRIP_TRAILING_WHITESPACE)
if(NOT STARS_HOMEBREW_LLVM_RESULT EQUAL 0 OR NOT STARS_HOMEBREW_LLVM_PREFIX)
    message(FATAL_ERROR "Cannot locate Homebrew LLVM. Run: brew install llvm\n${STARS_HOMEBREW_LLVM_ERROR}")
endif()
foreach(STARS_LLVM_TOOL clang clang++ clang-scan-deps)
    if(NOT EXISTS "${STARS_HOMEBREW_LLVM_PREFIX}/bin/${STARS_LLVM_TOOL}")
        message(FATAL_ERROR "Homebrew LLVM is missing ${STARS_LLVM_TOOL}. Run: brew install llvm")
    endif()
endforeach()

foreach(STARS_LLVM_LANGUAGE C CXX OBJCXX)
    if(STARS_LLVM_LANGUAGE STREQUAL "C")
        set(STARS_LLVM_COMPILER "${STARS_HOMEBREW_LLVM_PREFIX}/bin/clang")
    else()
        set(STARS_LLVM_COMPILER "${STARS_HOMEBREW_LLVM_PREFIX}/bin/clang++")
    endif()
    if(DEFINED CMAKE_${STARS_LLVM_LANGUAGE}_COMPILER)
        file(REAL_PATH "${CMAKE_${STARS_LLVM_LANGUAGE}_COMPILER}" STARS_LLVM_CURRENT_COMPILER)
        file(REAL_PATH "${STARS_LLVM_COMPILER}" STARS_LLVM_REQUIRED_COMPILER)
        if(NOT STARS_LLVM_CURRENT_COMPILER STREQUAL STARS_LLVM_REQUIRED_COMPILER)
            message(FATAL_ERROR
                "macOS builds require ${STARS_LLVM_COMPILER}, but CMAKE_${STARS_LLVM_LANGUAGE}_COMPILER is "
                "${CMAKE_${STARS_LLVM_LANGUAGE}_COMPILER}. Remove conflicting compiler overrides and "
                "configure a fresh build directory (or use cmake --fresh with CMake 3.24+).")
        endif()
    endif()
    set(CMAKE_${STARS_LLVM_LANGUAGE}_COMPILER "${STARS_LLVM_COMPILER}" CACHE FILEPATH "Homebrew LLVM compiler")
endforeach()
set(CMAKE_CXX_COMPILER_CLANG_SCAN_DEPS "${STARS_HOMEBREW_LLVM_PREFIX}/bin/clang-scan-deps"
    CACHE FILEPATH "Homebrew LLVM module dependency scanner" FORCE)

# Homebrew's driver can default to a different SDK from CMake's dependency
# discovery. Select one SDK before compiler detection to keep system headers
# behind libc++ headers, even when dependencies publish SDK include paths.
if(NOT CMAKE_OSX_SYSROOT AND NOT DEFINED ENV{SDKROOT})
    set(CMAKE_OSX_SYSROOT macosx CACHE STRING "macOS SDK" FORCE)
endif()
