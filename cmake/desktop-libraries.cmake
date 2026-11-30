# Desktop declarations are unavailable to the core and headless host.
add_library(stars_ui_headers INTERFACE)
target_link_libraries(stars_ui_headers INTERFACE stars_game_headers
    stars_resource_headers stars_win32_headers SDL3::SDL3)
target_compile_options(stars_ui_headers INTERFACE
    "$<$<COMPILE_LANGUAGE:C,CXX>:SHELL:-iquote ${PROJECT_SOURCE_DIR}/src/ui>")


# Production desktop code is compiled once for the application and its tests.
add_library(stars_ui STATIC ${STARS_UI_SOURCES}
    "${STARS_GENERATED_DIR}/text_tutorial.cpp")
target_include_directories(stars_ui PRIVATE "${PROJECT_SOURCE_DIR}/compat/win32/src")
target_link_libraries(stars_ui PUBLIC stars_ui_headers stars_win32
    PRIVATE stars_archive stars_library_storage stars_file_inspection)
add_dependencies(stars_ui stars_version)

# Core interaction calls are supplied by the UI. Forward core objects as well
# as usage requirements so every consumer gets the same complete composition,
# without mutual static archives or platform-specific archive rescanning.
add_library(stars_desktop INTERFACE)
target_link_libraries(stars_desktop INTERFACE stars_core
    "$<TARGET_OBJECTS:stars_core>" stars_ui)
