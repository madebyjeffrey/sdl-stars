# Keep each -iquote argument joined so synthesized module builds retain every search path.
# Interfaces are separate from implementation archives: the game/UI contract
# must be importable without pulling the simulation or SDL into a consumer.
function(stars_add_module name)
    add_library(stars_module_${name} STATIC)
    target_link_libraries(stars_module_${name} PUBLIC stars_sanitizers)
    target_sources(stars_module_${name} PUBLIC FILE_SET CXX_MODULES FILES
        "${PROJECT_SOURCE_DIR}/src/modules/${name}.cppm")
    target_compile_options(stars_module_${name} PUBLIC
        "$<$<COMPILE_LANGUAGE:CXX>:-fsigned-char;-fno-fast-math;-ffp-contract=off>")
    target_compile_options(stars_module_${name} PRIVATE
        -Wall -Wextra -Werror
        "-iquote${PROJECT_SOURCE_DIR}/src/platform")
    foreach(dependency IN LISTS ARGN)
        target_link_libraries(stars_module_${name} PUBLIC stars_module_${dependency})
    endforeach()
endfunction()

stars_add_module(foundation)
stars_add_module(ui_types)
stars_add_module(errors)
stars_add_module(encoding)
stars_add_module(format encoding)
stars_add_module(filesystem foundation encoding format)
stars_add_module(archive filesystem)
stars_add_module(library_storage filesystem)
stars_add_module(native ui_types errors filesystem)
stars_add_module(core foundation native)
target_compile_options(stars_module_core PRIVATE
    "-iquote${PROJECT_SOURCE_DIR}/src/core"
    "-iquote${STARS_GENERATED_DIR}")
add_dependencies(stars_module_core stars_text stars_data stars_version)
stars_add_module(file_inspection core)
target_compile_options(stars_module_file_inspection PRIVATE
    "-iquote${PROJECT_SOURCE_DIR}/src/core"
    "-iquote${STARS_GENERATED_DIR}")
add_dependencies(stars_module_file_inspection stars_text stars_data stars_version)

foreach(name errors encoding format filesystem archive library_storage file_inspection)
    if(TARGET stars_${name})
        target_link_libraries(stars_${name} PUBLIC stars_module_${name})
    endif()
endforeach()
target_link_libraries(stars_game_headers INTERFACE stars_module_core)
target_link_libraries(stars_options INTERFACE stars_module_foundation)
if(TARGET stars-test-native-publication)
    target_link_libraries(stars-test-native-publication PRIVATE stars_module_native)
endif()

if(STARS_BUILD_SDL_CLIENT)
    stars_add_module(win32 foundation ui_types errors filesystem)
    target_include_directories(stars_module_win32 PRIVATE
        "${PROJECT_SOURCE_DIR}/compat/win32/include"
        "${PROJECT_SOURCE_DIR}/compat/win32/src"
        "${PROJECT_SOURCE_DIR}/src/platform")
    target_link_libraries(stars_module_win32 PRIVATE SDL3::SDL3)
    target_compile_definitions(stars_module_win32 PRIVATE STARS_UI_SDL=1)
    target_link_libraries(stars_win32_headers INTERFACE stars_module_win32)
    target_link_libraries(stars_win32 PRIVATE stars_module_native)
    stars_add_module(ui core win32 archive library_storage file_inspection)
    target_include_directories(stars_module_ui PRIVATE
        "${PROJECT_SOURCE_DIR}/compat/win32/include"
        "${PROJECT_SOURCE_DIR}/src/platform")
    foreach(directory src/core src/ui res)
        target_compile_options(stars_module_ui PRIVATE "-iquote${PROJECT_SOURCE_DIR}/${directory}")
    endforeach()
    target_compile_options(stars_module_ui PRIVATE "-iquote${STARS_GENERATED_DIR}")
    target_compile_definitions(stars_module_ui PRIVATE STARS_UI_SDL=1)
    target_link_libraries(stars_module_ui PRIVATE SDL3::SDL3)
    add_dependencies(stars_module_ui stars_text stars_data stars_version)
    target_link_libraries(stars_ui_headers INTERFACE stars_module_ui)
endif()

stars_add_module(battlelab core)
target_compile_options(stars_module_battlelab PRIVATE
    "-iquote${PROJECT_SOURCE_DIR}/src/core"
    "-iquote${STARS_GENERATED_DIR}")
add_dependencies(stars_module_battlelab stars_text stars_data stars_version)
