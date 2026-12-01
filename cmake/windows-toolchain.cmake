file(TO_CMAKE_PATH "$ENV{VCINSTALLDIR}" STARS_VC_DIR)
set(STARS_WINDOWS_LLVM_BIN "${STARS_VC_DIR}/Tools/Llvm/x64/bin")
if(NOT EXISTS "${STARS_WINDOWS_LLVM_BIN}/clang-scan-deps.exe")
    message(FATAL_ERROR
        "Open a Visual Studio x64 Developer PowerShell with the bundled C++ Clang tools installed. "
        "See docs/WINDOWS-SDL3.md.")
endif()
if(NOT DEFINED CMAKE_C_COMPILER AND "$ENV{CC}" STREQUAL "")
    set(CMAKE_C_COMPILER "${STARS_WINDOWS_LLVM_BIN}/clang.exe" CACHE FILEPATH "")
endif()
if(NOT DEFINED CMAKE_CXX_COMPILER AND "$ENV{CXX}" STREQUAL "")
    set(CMAKE_CXX_COMPILER "${STARS_WINDOWS_LLVM_BIN}/clang++.exe" CACHE FILEPATH "")
endif()

# The Windows SDK and C++ standard library come from Visual Studio. Link the
# CRT statically so the portable client and host run on a clean Windows install.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>" CACHE STRING "")
if(NOT "$ENV{VCPKG_ROOT}" STREQUAL "" AND "$ENV{CMAKE_TOOLCHAIN_FILE}" STREQUAL "")
    set(ENV{STARS_LLVM_BIN} "${STARS_WINDOWS_LLVM_BIN}")
    set(ENV{STARS_VCPKG_ROOT} "$ENV{VCPKG_ROOT}")
    set(CMAKE_TOOLCHAIN_FILE "$ENV{VCPKG_ROOT}/scripts/buildsystems/vcpkg.cmake" CACHE FILEPATH "")
    set(VCPKG_TARGET_TRIPLET x64-windows-clang CACHE STRING "")
    set(VCPKG_HOST_TRIPLET x64-windows-clang CACHE STRING "")
    set(VCPKG_APPLOCAL_DEPS OFF CACHE BOOL "Copy vcpkg DLLs beside build executables")
    set(VCPKG_OVERLAY_TRIPLETS "${CMAKE_CURRENT_LIST_DIR}/../toolchains/vcpkg" CACHE PATH "")
    # A product-only host configure needs no archive or desktop dependencies.
    if(DEFINED STARS_BUILD_SDL_CLIENT AND NOT STARS_BUILD_SDL_CLIENT)
        set(VCPKG_MANIFEST_NO_DEFAULT_FEATURES ON)
        if(NOT DEFINED STARS_BUILD_TESTS OR STARS_BUILD_TESTS)
            set(VCPKG_MANIFEST_FEATURES archive)
        endif()
    endif()
endif()
