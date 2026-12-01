# Linux already registers these portable contracts in sdl-client.cmake. Keep the
# same image/font cases on Apple and Windows during ownership changes.
foreach(STARS_RESOURCE_KIND images font bitmap dib drawing_state palette menu popup menubar file memory)
    set(STARS_RESOURCE_TARGET stars-resource-${STARS_RESOURCE_KIND})
    add_executable(${STARS_RESOURCE_TARGET} tests/compat/win32_${STARS_RESOURCE_KIND}.cpp)
    target_link_libraries(${STARS_RESOURCE_TARGET} PRIVATE stars_win32 SDL3::SDL3)
    target_include_directories(${STARS_RESOURCE_TARGET} PRIVATE
        "${PROJECT_SOURCE_DIR}/compat/win32/src" "${STARS_BITMAP_GENERATED}")
    target_compile_options(${STARS_RESOURCE_TARGET} PRIVATE -Wall -Wextra -Werror)
    set_target_properties(${STARS_RESOURCE_TARGET} PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
    add_test(NAME win32_sdl_resource_${STARS_RESOURCE_KIND} COMMAND ${STARS_RESOURCE_TARGET})
    set_tests_properties(win32_sdl_resource_${STARS_RESOURCE_KIND} PROPERTIES LABELS "compat;ownership"
        ENVIRONMENT "SDL_VIDEODRIVER=dummy;SDL_AUDIODRIVER=dummy;STARS_SDL_RENDERER=software;STARS_FILE_DIALOG_BACKEND=compat" TIMEOUT 60)
endforeach()
target_sources(stars-resource-dib PRIVATE tests/compat/win32_dib_invalid.cpp)
add_dependencies(stars-resource-dib stars_bitmap_resources)
# Match Linux's resource inventory check; the combo contract is registered in
# desktop-guard-tests.cmake alongside the other control ownership checks.
add_executable(stars-contract-ui_resources tests/compat/win32_ui_resources.cpp)
target_link_libraries(stars-contract-ui_resources PRIVATE stars_win32 SDL3::SDL3)
target_include_directories(stars-contract-ui_resources PRIVATE
    "${PROJECT_SOURCE_DIR}/compat/win32/src" "${STARS_BITMAP_GENERATED}")
target_compile_options(stars-contract-ui_resources PRIVATE -Wall -Wextra -Werror)
add_test(NAME win32_sdl_contract_ui_resources COMMAND stars-contract-ui_resources)
set_tests_properties(win32_sdl_contract_ui_resources PROPERTIES LABELS compat
    ENVIRONMENT "SDL_VIDEODRIVER=dummy;SDL_AUDIODRIVER=dummy;STARS_SDL_RENDERER=software" TIMEOUT 30)
if(APPLE AND NOT STARS_ENABLE_SANITIZERS)
    # leaks inspects the native allocator; ASan uses a separate allocator/check.
    find_program(STARS_LEAKS_EXECUTABLE leaks REQUIRED)
    foreach(STARS_LEAK_KIND images font faults glyphs bitmap dib drawing_state palette menu popup menubar file memory)
        add_test(NAME win32_sdl_leaks_${STARS_LEAK_KIND} COMMAND "${STARS_LEAKS_EXECUTABLE}"
            --quiet --noContent --atExit -- "$<TARGET_FILE:stars-resource-${STARS_LEAK_KIND}>")
        set_tests_properties(win32_sdl_leaks_${STARS_LEAK_KIND} PROPERTIES LABELS "compat;ownership;leaks"
            ENVIRONMENT "SDL_VIDEODRIVER=dummy;SDL_AUDIODRIVER=dummy;STARS_SDL_RENDERER=software;STARS_FILE_DIALOG_BACKEND=compat"
            RUN_SERIAL TRUE TIMEOUT 60)
    endforeach()
endif()
