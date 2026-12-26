cmake_minimum_required(VERSION 3.20)

cmake_policy(SET CMP0091 NEW)

project(HorsChamp VERSION 1.0.0 LANGUAGES CXX)

if(NOT WIN32)
    message(FATAL_ERROR "Hors-champ est une application Windows native (Win32/Direct2D).")
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(HC_COMMON_OPTIONS /W4 /permissive- /utf-8 /EHsc /MP /Zc:__cplusplus)
set(HC_COMMON_DEFINITIONS UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX _WIN32_WINNT=0x0A00 WINVER=0x0A00)
set(HC_RUNTIME "MultiThreaded$<$<CONFIG:Debug>:Debug>")

add_executable(HorsChamp WIN32
    src/main.cpp
    src/app.cpp
    src/scanner.cpp
    src/geometry.cpp
    src/theme.cpp
    src/theme_win.cpp
    src/layout.cpp
    res/app.rc
)
target_include_directories(HorsChamp PRIVATE src res)
target_compile_definitions(HorsChamp PRIVATE ${HC_COMMON_DEFINITIONS})
target_compile_options(HorsChamp PRIVATE ${HC_COMMON_OPTIONS})
target_compile_options(HorsChamp PRIVATE $<$<CONFIG:Release>:/GL> /Gy /Gw)
set_property(TARGET HorsChamp PROPERTY MSVC_RUNTIME_LIBRARY "${HC_RUNTIME}")
target_link_options(HorsChamp PRIVATE
    $<$<CONFIG:Release>:/LTCG /OPT:REF /OPT:ICF>
    /MANIFEST:EMBED
    "/MANIFESTINPUT:${CMAKE_CURRENT_SOURCE_DIR}/res/app.manifest"
)
target_link_libraries(HorsChamp PRIVATE
    user32 gdi32 shell32 ole32 advapi32 dwmapi
    d2d1 dwrite windowscodecs version
)

set_property(DIRECTORY "${CMAKE_SOURCE_DIR}" PROPERTY VS_STARTUP_PROJECT HorsChamp)

include(CTest)
if(BUILD_TESTING)
    add_executable(horschamp_unit_tests
        tests/test_core.cpp
        src/geometry.cpp
        src/theme.cpp
        src/layout.cpp
    )
    target_include_directories(horschamp_unit_tests PRIVATE src)
    target_compile_definitions(horschamp_unit_tests PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX)
    target_compile_options(horschamp_unit_tests PRIVATE ${HC_COMMON_OPTIONS})
    set_property(TARGET horschamp_unit_tests PROPERTY MSVC_RUNTIME_LIBRARY "${HC_RUNTIME}")
    add_test(NAME unite COMMAND horschamp_unit_tests)

    add_executable(horschamp_integration_tests
        tests/test_integration.cpp
        src/scanner.cpp
        src/geometry.cpp
    )
    target_include_directories(horschamp_integration_tests PRIVATE src)
    target_compile_definitions(horschamp_integration_tests PRIVATE ${HC_COMMON_DEFINITIONS})
    target_compile_options(horschamp_integration_tests PRIVATE ${HC_COMMON_OPTIONS})
    set_property(TARGET horschamp_integration_tests PROPERTY MSVC_RUNTIME_LIBRARY "${HC_RUNTIME}")
    target_link_libraries(horschamp_integration_tests PRIVATE user32 shell32 ole32 dwmapi advapi32 version)
    add_test(NAME integration COMMAND horschamp_integration_tests)

    add_executable(horschamp_e2e
        tests/test_e2e.cpp
        src/layout.cpp
    )
    target_include_directories(horschamp_e2e PRIVATE src)
    target_compile_definitions(horschamp_e2e PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
    target_compile_options(horschamp_e2e PRIVATE ${HC_COMMON_OPTIONS})
    set_property(TARGET horschamp_e2e PROPERTY MSVC_RUNTIME_LIBRARY "${HC_RUNTIME}")
    target_link_libraries(horschamp_e2e PRIVATE user32)
    add_test(NAME interface COMMAND horschamp_e2e $<TARGET_FILE:HorsChamp>)
    set_tests_properties(interface PROPERTIES TIMEOUT 60)

    # Outil de revue visuelle manuelle, non exécuté par CTest.
    add_executable(horschamp_fixture_host WIN32 tests/fixture_host.cpp)
    target_compile_definitions(horschamp_fixture_host PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
    target_compile_options(horschamp_fixture_host PRIVATE ${HC_COMMON_OPTIONS})
    set_property(TARGET horschamp_fixture_host PROPERTY MSVC_RUNTIME_LIBRARY "${HC_RUNTIME}")
    target_link_libraries(horschamp_fixture_host PRIVATE user32 gdi32 shell32)
endif()
