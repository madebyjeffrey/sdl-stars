# vcpkg ports use the MSVC command-line interface for their Windows builds.
set(CMAKE_C_COMPILER "$ENV{STARS_LLVM_BIN}/clang-cl.exe" CACHE FILEPATH "")
set(CMAKE_CXX_COMPILER "${CMAKE_C_COMPILER}" CACHE FILEPATH "")
set(CMAKE_RC_COMPILER "$ENV{STARS_LLVM_BIN}/llvm-rc.exe" CACHE FILEPATH "")
# Ninja also passes the RC flags to Clang's dependency preprocessor.
set(CMAKE_RC_FLAGS "/DWIN32" CACHE STRING "")
include("$ENV{STARS_VCPKG_ROOT}/scripts/toolchains/windows.cmake")
