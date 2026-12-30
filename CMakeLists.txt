cmake_minimum_required(VERSION 3.20)
project(FarsiTypeGuard VERSION 1.0.0 LANGUAGES CXX RC)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Force static MSVC runtime (/MT) for single-executable deployment without VCRUNTIME DLLs
if(MSVC)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

# Unicode definitions across all targets
add_compile_definitions(
    UNICODE
    _UNICODE
    NOMINMAX
    WIN32_LEAN_AND_MEAN
    STRICT
)

# Strict warning flags (zero warnings target)
function(ftg_configure_warnings target)
    if(MSVC)
        target_compile_options(${target} PRIVATE
            /W4
            /WX
            /utf-8
            /permissive-
            /Zc:__cplusplus
            $<$<CONFIG:Release>:/O2 /GL /Gw /Gy>
        )
        target_link_options(${target} PRIVATE
            $<$<CONFIG:Release>:/LTCG /OPT:REF /OPT:ICF>
        )
    else()
        target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic -Werror)
    endif()
endfunction()

# Icon generator utility (produces valid multi-size 32-bit ARGB app.ico cleanly at build time)
add_executable(ftg_gen_icon tools/gen_icon.cpp)
set_target_properties(ftg_gen_icon PROPERTIES
    MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>"
)

set(FTG_ICON_PATH "${CMAKE_CURRENT_SOURCE_DIR}/src/resources/app.ico")
add_custom_command(
    OUTPUT "${FTG_ICON_PATH}"
    COMMAND $<TARGET_FILE:ftg_gen_icon> "${FTG_ICON_PATH}"
    DEPENDS ftg_gen_icon
    COMMENT "Generating FarsiTypeGuard application icon"
)
add_custom_target(ftg_icon_gen ALL DEPENDS "${FTG_ICON_PATH}")

# Core + conversion library (shared cleanly between app and unit tests)
add_library(ftg_core STATIC
    src/core/StringUtils.cpp
    src/core/JsonLite.cpp
    src/core/ConfigManager.cpp
    src/convert/LayoutTables.cpp
    src/convert/LayoutConverter.cpp
)
target_include_directories(ftg_core PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src")
target_link_libraries(ftg_core PUBLIC user32 shell32 advapi32)
ftg_configure_warnings(ftg_core)

# Main Windows GUI executable
add_executable(FarsiTypeGuard WIN32
    src/main.cpp
    src/input/LanguageDetector.cpp
    src/input/EventMonitor.cpp
    src/input/HotkeyManager.cpp
    src/input/TextInjector.cpp
    src/overlay/CaretResolver.cpp
    src/overlay/CaretIndicatorWindow.cpp
    src/overlay/AudioCue.cpp
    src/ui/TrayIcon.cpp
    src/ui/CharacterPaletteWindow.cpp
    src/ui/HelpWindow.cpp
    src/startup/StartupManager.cpp
    src/resources/app.rc
    src/resources/app.manifest
)
add_dependencies(FarsiTypeGuard ftg_icon_gen)
target_include_directories(FarsiTypeGuard PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")
target_link_libraries(FarsiTypeGuard PRIVATE
    ftg_core
    d2d1
    dwrite
    dwmapi
    winmm
    ole32
    oleaut32
    oleacc
    uiautomationcore
    taskschd
    comsuppw
    gdi32
    user32
    shell32
    advapi32
)
ftg_configure_warnings(FarsiTypeGuard)

if(MSVC)
    set_target_properties(FarsiTypeGuard PROPERTIES
        LINK_FLAGS "/MANIFEST:EMBED"
    )
endif()

# Unit test suite
enable_testing()
add_executable(ftg_tests
    tests/test_converter.cpp
)
target_link_libraries(ftg_tests PRIVATE ftg_core)
ftg_configure_warnings(ftg_tests)

add_test(NAME LayoutConverterTests COMMAND ftg_tests)
