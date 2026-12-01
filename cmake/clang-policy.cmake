# Select native defaults before project() detects the compiler. Explicit
# selections and cross toolchains still go through the compiler-ID check.
if(CMAKE_HOST_SYSTEM_NAME MATCHES "^(Linux|Darwin)$"
   AND NOT CMAKE_TOOLCHAIN_FILE AND "$ENV{CMAKE_TOOLCHAIN_FILE}" STREQUAL "")
    if(NOT DEFINED CMAKE_C_COMPILER AND "$ENV{CC}" STREQUAL "")
        set(CMAKE_C_COMPILER clang)
    endif()
    if(NOT DEFINED CMAKE_CXX_COMPILER AND "$ENV{CXX}" STREQUAL "")
        set(CMAKE_CXX_COMPILER clang++)
    endif()
endif()

function(stars_require_clang language)
    if(CMAKE_SYSTEM_NAME STREQUAL "Windows")
        if(NOT CMAKE_${language}_COMPILER_ID STREQUAL "Clang"
           OR NOT CMAKE_${language}_SIMULATE_ID STREQUAL "MSVC"
           OR NOT CMAKE_${language}_COMPILER_FRONTEND_VARIANT STREQUAL "GNU"
           OR CMAKE_${language}_COMPILER_VERSION VERSION_LESS 22)
            message(FATAL_ERROR
                "SDL-Stars requires Clang for ${language} on Windows: use Visual Studio's "
                "bundled LLVM Clang 22+ with the MSVC ABI and the clang/clang++ driver. "
                "CMake selected ${CMAKE_${language}_COMPILER_ID} "
                "${CMAKE_${language}_COMPILER_VERSION} (${CMAKE_${language}_COMPILER}). "
                "See docs/WINDOWS-SDL3.md and configure a fresh build directory.")
        endif()
        file(REAL_PATH "${CMAKE_${language}_COMPILER}" selected)
        get_filename_component(selected "${selected}" DIRECTORY)
        file(REAL_PATH "${STARS_WINDOWS_LLVM_BIN}" bundled)
        string(TOLOWER "${bundled}" bundled)
        string(TOLOWER "${selected}" selected)
        if(NOT selected STREQUAL bundled)
            message(FATAL_ERROR
                "SDL-Stars requires Clang for ${language} from the active Visual Studio installation. "
                "CMake selected ${CMAKE_${language}_COMPILER}. Use a fresh build directory.")
        endif()
    elseif(CMAKE_SYSTEM_NAME MATCHES "^(Linux|Darwin)$"
       AND NOT CMAKE_${language}_COMPILER_ID MATCHES "^(Clang|AppleClang)$")
        message(FATAL_ERROR
            "SDL-Stars requires Clang for ${language} on ${CMAKE_SYSTEM_NAME}. "
            "CMake selected ${CMAKE_${language}_COMPILER_ID} (${CMAKE_${language}_COMPILER}). "
            "Configure a fresh build directory with the Clang toolchain.")
    endif()
endfunction()
