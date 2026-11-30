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
    if(CMAKE_SYSTEM_NAME MATCHES "^(Linux|Darwin)$"
       AND NOT CMAKE_${language}_COMPILER_ID MATCHES "^(Clang|AppleClang)$")
        message(FATAL_ERROR
            "SDL-Stars requires Clang for ${language} on ${CMAKE_SYSTEM_NAME}. "
            "CMake selected ${CMAKE_${language}_COMPILER_ID} (${CMAKE_${language}_COMPILER}). "
            "Configure a fresh build directory with the Clang toolchain.")
    endif()
endfunction()
