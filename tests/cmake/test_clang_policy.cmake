cmake_minimum_required(VERSION 3.23)
include("${CMAKE_CURRENT_LIST_DIR}/../../cmake/clang-policy.cmake")

if(DEFINED language)
    set(CMAKE_SYSTEM_NAME "${system}")
    set(CMAKE_${language}_COMPILER_ID "${compiler_id}")
    stars_require_clang("${language}")
    return()
endif()

function(check_compiler system language compiler_id allowed)
    execute_process(COMMAND "${CMAKE_COMMAND}" "-Dsystem=${system}" "-Dlanguage=${language}"
        "-Dcompiler_id=${compiler_id}" -P "${CMAKE_CURRENT_LIST_FILE}"
        RESULT_VARIABLE result ERROR_VARIABLE errors)
    if(allowed AND NOT result EQUAL 0)
        message(FATAL_ERROR "${system} rejected ${compiler_id} for ${language}: ${errors}")
    elseif(NOT allowed AND (result EQUAL 0 OR NOT errors MATCHES "requires Clang for ${language}"))
        message(FATAL_ERROR "${system} failed to reject ${compiler_id} for ${language}: ${errors}")
    endif()
endfunction()

check_compiler(Linux C Clang ON)
check_compiler(Linux CXX Clang ON)
check_compiler(Linux C GNU OFF)
check_compiler(Linux CXX GNU OFF)
check_compiler(Darwin CXX AppleClang ON)
check_compiler(Darwin OBJCXX Clang ON)
check_compiler(Darwin OBJCXX GNU OFF)
check_compiler(Windows CXX GNU ON)
