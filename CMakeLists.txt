cmake_minimum_required(VERSION 3.21)
project(KRUNKEER VERSION 0.2.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(BUILD_KRUNKEER_GUI "Build the Direct3D 11 GUI application" ON)
option(BUILD_TESTS "Build the synthetic test suite" ON)

if(MSVC)
    add_compile_options(/W4 /permissive- /Zc:__cplusplus /utf-8)
    add_compile_definitions(_CRT_SECURE_NO_WARNINGS NOMINMAX WIN32_LEAN_AND_MEAN)
else()
    add_compile_options(-Wall -Wextra -Wpedantic)
endif()

find_package(nlohmann_json CONFIG REQUIRED)
find_package(spdlog CONFIG REQUIRED)
find_package(imgui CONFIG QUIET)

if(TARGET imgui::imgui)
    set(KRUNKEER_IMGUI_TARGET imgui::imgui)
elseif(TARGET imgui)
    set(KRUNKEER_IMGUI_TARGET imgui)
else()
    if(NOT EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/third_party/imgui/imgui.cpp")
        message(FATAL_ERROR
            "Dear ImGui was not found. Configure with the vcpkg toolchain or run scripts/fetch_deps.py.")
    endif()
    add_library(krunkeer_imgui STATIC
        third_party/imgui/imgui.cpp
        third_party/imgui/imgui_draw.cpp
        third_party/imgui/imgui_tables.cpp
        third_party/imgui/imgui_widgets.cpp)
    target_include_directories(krunkeer_imgui PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/third_party/imgui
        ${CMAKE_CURRENT_SOURCE_DIR}/third_party/imgui/backends)
    set(KRUNKEER_IMGUI_TARGET krunkeer_imgui)
endif()

# ---------------------------------------------------------------------------
# krunkeer_core — no ImGui, no Windows GUI dependencies. Fully unit-testable.
# ---------------------------------------------------------------------------
set(KRUNKEER_CORE_SOURCES
    src/core/Logger.cpp
    src/core/Config.cpp
    src/core/Math.cpp
    src/core/ModuleRegistry.cpp
    src/core/App.cpp
    src/data/MockGameFeed.cpp
    src/data/DataLoader.cpp)

if(WIN32)
    list(APPEND KRUNKEER_CORE_SOURCES src/platform/SystemInfo.cpp)
endif()

add_library(krunkeer_core STATIC ${KRUNKEER_CORE_SOURCES})
target_include_directories(krunkeer_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(krunkeer_core
    PRIVATE nlohmann_json::nlohmann_json
    PUBLIC  spdlog::spdlog)

# ---------------------------------------------------------------------------
# krunkeer_features — pure-logic feature layer, shared by app and tests.
# ---------------------------------------------------------------------------
set(KRUNKEER_FEATURE_SOURCES
    src/ui/Theme.cpp
    src/features/esp/EspRenderer.cpp
    src/features/aim/AimAssist.cpp
    src/features/radar/RadarPanel.cpp)

add_library(krunkeer_features STATIC ${KRUNKEER_FEATURE_SOURCES})
target_link_libraries(krunkeer_features PUBLIC krunkeer_core ${KRUNKEER_IMGUI_TARGET})

# ---------------------------------------------------------------------------
# GUI application
# ---------------------------------------------------------------------------
if(BUILD_KRUNKEER_GUI)
    if(NOT WIN32)
        message(FATAL_ERROR "The KRUNKEER GUI requires Windows and Direct3D 11.")
    endif()
    add_executable(KRUNKEER WIN32
        src/app/main.cpp
        src/app/Application.cpp
        src/platform/Window.cpp
        src/platform/Input.cpp
        src/platform/Hotkeys.cpp
        src/render/D3D11Device.cpp
        src/render/ImGuiLayer.cpp
        src/features/overlay/OverlayHost.cpp
        src/features/overlay/ProfilerPanel.cpp)
    target_link_libraries(KRUNKEER PRIVATE
        krunkeer_core krunkeer_features ${KRUNKEER_IMGUI_TARGET}
        d3d11 dxgi d3dcompiler pdh)
    if(NOT TARGET imgui::imgui AND NOT TARGET imgui)
        target_sources(krunkeer_imgui PRIVATE
            third_party/imgui/backends/imgui_impl_win32.cpp
            third_party/imgui/backends/imgui_impl_dx11.cpp)
    endif()
endif()

# ---------------------------------------------------------------------------
# Tests
# ---------------------------------------------------------------------------
if(BUILD_TESTS)
    add_executable(synthetic_tests
        tests/main.cpp
        tests/test_config.cpp
        tests/test_math.cpp
        tests/test_aim_smoothing.cpp
        tests/test_radar.cpp
        tests/test_esp_layout.cpp
        tests/test_overlay_layout.cpp
        tests/test_data_loader.cpp
        tests/test_lifecycle.cpp)
    target_link_libraries(synthetic_tests PRIVATE krunkeer_core krunkeer_features)
    enable_testing()
    add_test(NAME synthetic_tests COMMAND synthetic_tests)
endif()
